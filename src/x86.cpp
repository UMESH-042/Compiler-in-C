#include "compiler.hpp"
#include <climits>
#include <cstdint>
#include <cstring>
#include <elf.h>
#include <map>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

namespace {
using Byte = std::uint8_t;
using Bytes = std::vector<Byte>;
using std::string;
constexpr size_t header = sizeof(Elf64_Ehdr) + 2 * sizeof(Elf64_Phdr);
constexpr uint64_t base = 0x400000;

// Internal calling convention: push arguments left to right, caller cleans
// them up. Return in eax. Only rbp and rsp survive calls. Each expression
// slot is eight bytes, but scalar arithmetic uses the low 32 bits.
class Encoder {
    Bytes image = Bytes(header);
    std::map<string, size_t> symbols;
    std::vector<std::pair<size_t,string>> references;
    std::vector<std::pair<string,string>> strings;
    void bytes(std::initializer_list<Byte> data) {
        image.insert(image.end(), data);
    }
    void word(uint32_t x) {
        for (int i = 0; i < 4; ++i) image.push_back(Byte(x >> (8*i)));
    }
    void mark(const string& name) {
        if (!symbols.emplace(name, image.size()).second) throw std::logic_error("duplicate label");
    }
    void relative(const string& name) {
        references.emplace_back(image.size(), name);
        word(0);
    }
    void write_stdout() {
        // write(1, rsi, rdx)
        bytes({0xb8,1,0,0,0, 0x89,0xc7, 0x0f,0x05});
    }
    void print_integer() {
        mark("$int");
        // Save the sign in r8d. Negation followed by unsigned division
        // also handles the magnitude of the most negative signed int.
        bytes({0x41,0x89,0xc0, 0x85,0xc0, 0x79,2, 0xf7,0xd8});
        bytes({0x48,0x89,0xe6, 0x48,0x83,0xec,16, 0xb9,10,0,0,0});
        mark("$digit");
        bytes({0x31,0xd2, 0xf7,0xf1, 0x80,0xc2,48}); // edx:eax / 10
        bytes({0x48,0xff,0xce, 0x88,0x16, 0x85,0xc0, 0x0f,0x85});
        relative("$digit");
        bytes({0x45,0x85,0xc0, 0x79,6, 0x48,0xff,0xce, 0xc6,0x06,45});
        bytes({0x48,0x8d,0x54,0x24,16, 0x48,0x29,0xf2}); // len = end - rsi
        write_stdout();
        bytes({0x48,0x83,0xc4,16, 0xc3});
    }
    void unary(const string& op) {
        bytes({0x58});
        if (op == "-") bytes({0xf7,0xd8});
        else if (op == "~") bytes({0xf7,0xd0});
        else if (op == "char") bytes({0x0f,0xbe,0xc0});
        else if (op == "!" || op == "bool")
            bytes({0x85,0xc0, 0x0f,Byte(op == "!" ? 0x94 : 0x95),0xc0, 0x0f,0xb6,0xc0});
        else if (op != "+") throw std::logic_error("unknown unary operator");
        bytes({0x50});
    }
    void binary(const string& op) {
        static const std::map<string, Byte> conditions = {
            {"==",0x94},{"!=",0x95},{"<",0x9c},{"<=",0x9e},{">",0x9f},{">=",0x9d}
        };
        bytes({0x59,0x58}); // rhs -> ecx, lhs -> eax
        if (op == "+") bytes({0x01,0xc8});
        else if (op == "-") bytes({0x29,0xc8});
        else if (op == "*") bytes({0x0f,0xaf,0xc1});
        else if (op == "/" || op == "%") {
            bytes({0x99,0xf7,0xf9}); // cdq, idiv ecx
            if (op == "%") bytes({0x89,0xd0});
        } else if (op == "&") bytes({0x21,0xc8});
        else if (op == "|") bytes({0x09,0xc8});
        else if (op == "^") bytes({0x31,0xc8});
        else if (op == "<<") bytes({0xd3,0xe0});
        else if (op == ">>") bytes({0xd3,0xf8});
        else bytes({0x39,0xc8, 0x0f,conditions.at(op),0xc0, 0x0f,0xb6,0xc0});
        bytes({0x50});
    }
    void encode(const Instruction& i) {
        switch (i.op) {
        case Op::Function:
            mark(i.text);
            bytes({0x55, 0x48,0x89,0xe5, 0x48,0x81,0xec});
            word(i.value);
            break;
        case Op::Label: mark(i.text); break;
        case Op::Jump: bytes({0xe9}); relative(i.text); break;
        case Op::Zero: case Op::Nonzero:
            bytes({0x58,0x85,0xc0,0x0f,Byte(i.op == Op::Zero ? 0x84 : 0x85)});
            relative(i.text);
            break;
        case Op::Constant: bytes({0x68}); word(i.value); break;
        case Op::Load: bytes({0xff,0xb5}); word(i.value); break;
        case Op::Store: bytes({0x58,0x48,0x89,0x85}); word(i.value); bytes({0x50}); break;
        case Op::Drop: bytes({0x58}); break;
        case Op::Unary: unary(i.text); break;
        case Op::Binary: binary(i.text); break;
        case Op::Call:
            bytes({0xe8}); relative(i.text);
            bytes({0x48,0x81,0xc4}); word(8*i.value);
            bytes({0x50});
            break;
        case Op::Return: bytes({0x58,0xc9,0xc3}); break;
        case Op::Integer: bytes({0x58,0xe8}); relative("$int"); break;
        case Op::Character:
            bytes({0x48,0x89,0xe6, 0xba,1,0,0,0});
            write_stdout();
            bytes({0x58});
            break;
        case Op::Text:
            strings.emplace_back("$str" + std::to_string(strings.size()), i.text);
            bytes({0x48,0x8d,0x35}); relative(strings.back().first);
            bytes({0xba}); word(i.text.size());
            write_stdout();
            break;
        }
    }
    void link() {
        for (auto& [name, data] : strings) {
            mark(name);
            image.insert(image.end(), data.begin(), data.end());
        }
        if (image.size() > INT_MAX) throw std::runtime_error("program too large");
        for (auto& [at, name] : references) {
            uint32_t delta = uint32_t(symbols.at(name)) - uint32_t(at + 4);
            for (int i = 0; i < 4; ++i) image[at+i] = Byte(delta >> (8*i));
        }
    }
    void headers() {
        Elf64_Ehdr h{};
        std::memcpy(h.e_ident, ELFMAG, SELFMAG);
        h.e_ident[EI_CLASS] = ELFCLASS64;
        h.e_ident[EI_DATA] = ELFDATA2LSB;
        h.e_ident[EI_VERSION] = h.e_version = EV_CURRENT;
        h.e_type = ET_EXEC;
        h.e_machine = EM_X86_64;
        h.e_entry = base + header;
        h.e_ehsize = h.e_phoff = sizeof h;
        h.e_phentsize = sizeof(Elf64_Phdr);
        h.e_phnum = 2;
        Elf64_Phdr segments[2]{};
        auto& load = segments[0];
        load.p_type = PT_LOAD;
        load.p_flags = PF_R | PF_X;
        load.p_vaddr = load.p_paddr = base;
        load.p_memsz = load.p_filesz = image.size();
        load.p_align = 4096;
        segments[1].p_type = PT_GNU_STACK;
        segments[1].p_flags = PF_R | PF_W;
        std::memcpy(image.data(), &h, sizeof h);
        std::memcpy(image.data()+sizeof h, segments, sizeof segments);
    }
public:
    Bytes build(const IR& ir) {
        bytes({0xe8}); relative("main");
        bytes({0x89,0xc7, 0xb8,60,0,0,0, 0x0f,0x05}); // exit(eax)
        for (auto& ins : ir) encode(ins);
        print_integer();
        link();
        headers();
        return std::move(image);
    }
};
}

void emit_elf(const IR& code, const string& output) {
    auto image = Encoder{}.build(code);
    string temp = output + ".XXXXXX";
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
}
