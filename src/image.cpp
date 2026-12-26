#include "image.hpp"
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace {
using U32 = std::uint32_t;
constexpr U32 page = 4096, sector = 512;
U32 align(U32 n, U32 unit) { return (n + unit - 1) & ~(unit - 1); }

// Serialize explicitly so both formats can be built without target SDK headers.
struct Writer {
    Bytes data;
    explicit Writer(size_t size) : data(size) {}
    void put(size_t offset, std::uint64_t value, int width = 4) {
        for (int i = 0; i < width; ++i) data.at(offset+i) = Byte(value >> (8*i));
    }
    void text(size_t at, const std::string& value) {
        for (char c : value) data.at(at++) = Byte(c);
    }
};

Bytes elf(const Bytes& code) {
    constexpr U32 header = 64 + 2 * 56, base = 0x400000;
    Writer w(header);
    w.text(0, "\177ELF\002\001\001");
    w.put(16, 2, 2); w.put(18, 62, 2); w.put(20, 1);
    w.put(24, base + header, 8); w.put(32, 64, 8);
    w.put(52, 64, 2); w.put(54, 56, 2); w.put(56, 2, 2);
    // PT_LOAD (RX), followed by PT_GNU_STACK (RW).
    w.put(64, 1); w.put(68, 5);
    w.put(80, base, 8); w.put(88, base, 8);
    w.put(96, header + code.size(), 8); w.put(104, header + code.size(), 8);
    w.put(112, page, 8);
    w.put(120, 0x6474e551); w.put(124, 6);
    w.data.insert(w.data.end(), code.begin(), code.end());
    return std::move(w.data);
}

Bytes pe(const Bytes& code, const Imports& imports) {
    const U32 raw = align(U32(code.size()), sector);
    const U32 idata = page + align(U32(code.size()), page);
    const U32 data_size = U32(imports.data.size());
    const U32 data_raw = align(data_size, sector);
    Writer w(sector + raw + data_raw);
    w.text(0, "MZ");
    w.put(0x3c, 0x80);
    w.text(0x80, "PE");
    w.put(0x84, 0x8664, 2); w.put(0x86, 2, 2);
    w.put(0x94, 240, 2);
    w.put(0x96, 0x23, 2); // executable, large addresses, fixed base

    constexpr U32 opt = 0x98;
    w.put(opt, 0x20b, 2); // PE32+
    w.put(opt+4, raw); w.put(opt+8, data_raw);
    w.put(opt+16, page); w.put(opt+20, page);
    w.put(opt+24, 0x140000000ULL, 8);
    w.put(opt+32, page); w.put(opt+36, sector);
    w.put(opt+40, 6, 2); w.put(opt+48, 6, 2);
    w.put(opt+56, idata + align(data_size, page)); w.put(opt+60, sector);
    w.put(opt+68, 3, 2); w.put(opt+70, 0x100, 2); // console, NX compatible
    for (auto offset : {72, 88}) {
        w.put(opt+offset, 1<<20, 8);
        w.put(opt+offset+8, page, 8);
    }
    w.put(opt+108, 16);
    w.put(opt+120, idata); w.put(opt+124, 40); // import descriptors
    w.put(opt+208, imports.iat_rva); w.put(opt+212, 32);

    auto section = [&](U32 at, const char* name, U32 size, U32 rva, U32 file, U32 flags) {
        w.text(at, name);
        w.put(at+8, size); w.put(at+12, rva);
        w.put(at+16, align(size, sector)); w.put(at+20, file);
        w.put(at+36, flags);
    };
    section(opt+240, ".text", U32(code.size()), page, sector, 0x60000020);
    section(opt+280, ".idata", data_size, idata, sector+raw, 0xc0000040);
    std::copy(code.begin(), code.end(), w.data.begin()+sector);
    std::copy(imports.data.begin(), imports.data.end(), w.data.begin()+sector+raw);
    return std::move(w.data);
}
}

Imports windows_imports(std::size_t code_size) {
    const U32 rva = page + align(U32(code_size), page);
    // Two descriptors (one null), then two null-terminated 64-bit thunk arrays.
    constexpr U32 lookup = 40, iat = 72, dll = 104;
    Writer w(118);
    w.put(0, rva+lookup); w.put(12, rva+dll); w.put(16, rva+iat);
    w.text(dll, "KERNEL32.dll");
    Imports imports;
    imports.iat_rva = rva + iat;
    U32 index = 0;
    for (std::string api : {"GetStdHandle", "WriteFile", "ExitProcess"}) {
        U32 hint = U32(w.data.size());
        w.data.resize(align(hint + 3 + U32(api.size()), 2));
        w.text(hint+2, api);
        w.put(lookup+index, rva+hint, 8);
        w.put(iat+index, rva+hint, 8);
        imports.slots["$"+api] = rva + iat + index - page;
        index += 8;
    }
    imports.data = std::move(w.data);
    return imports;
}

Bytes package(const Bytes& code, const Imports& imports, Target target) {
    return target == Target::Windows ? pe(code, imports) : elf(code);
}

void save_image(const Bytes& image, const std::string& output) {
#ifdef _WIN32
    auto temp = output + "." + std::to_string(GetCurrentProcessId()) + ".tmp";
    HANDLE file = CreateFileA(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) throw std::runtime_error("cannot create " + temp);
    DWORD written = 0;
    bool ok = WriteFile(file, image.data(), DWORD(image.size()), &written, nullptr)
              && written == image.size();
    if (!CloseHandle(file) || !ok ||
        !MoveFileExA(temp.c_str(), output.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileA(temp.c_str());
        throw std::runtime_error("cannot write executable " + output);
    }
#else
    std::string temp = output + ".XXXXXX";
    int fd = mkstemp(temp.data());
    if (fd < 0) throw std::runtime_error("cannot create output near " + output);
    size_t pos = 0;
    while (pos < image.size()) {
        auto n = write(fd, image.data()+pos, image.size()-pos);
        if (n <= 0) break;
        pos += n;
    }
    bool ok = pos == image.size() && fchmod(fd, 0700) == 0;
    if (close(fd) || !ok || rename(temp.c_str(), output.c_str())) {
        unlink(temp.c_str());
        throw std::runtime_error("cannot write executable " + output);
    }
#endif
}
