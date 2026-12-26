#include "image.hpp"
#include <climits>
#include <stdexcept>

namespace {
using std::string;
// Internal calling convention: push arguments left to right, caller cleans
// them up. Return in eax. Only rbp and rsp survive calls. Each expression
// slot is eight bytes, but scalar arithmetic uses the low 32 bits.
class Encoder {
    Target target;
    Bytes image;
    Imports imports;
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
        if (target == Target::Windows) {
            bytes({0xe8}); relative("$write");
            return;
        }
        // write(1, rsi, rdx)
        bytes({0xb8,1,0,0,0, 0x89,0xc7, 0x0f,0x05});
    }
    void api(const string& name) {
        bytes({0xff,0x15}); // call qword ptr [rip + displacement]
        relative("$" + name);
    }
    void windows_writer() {
        mark("$write");
        // Adapt the private stack ABI to Win64. Reserve 32 bytes of shadow
        // space, the fifth argument, a DWORD result and the saved length.
        bytes({0x55, 0x48,0x89,0xe5, 0x48,0x83,0xe4,0xf0, 0x48,0x83,0xec,64});
        bytes({0x89,0x54,0x24,48}); // save edx, rsi is nonvolatile on Win64
        bytes({0xb9}); word(-11); // STD_OUTPUT_HANDLE
        api("GetStdHandle");
        bytes({0x48,0x89,0xc1, 0x48,0x89,0xf2}); // handle, buffer
        bytes({0x44,0x8b,0x44,0x24,48, 0x4c,0x8d,0x4c,0x24,40}); // count, &written
        bytes({0x48,0xc7,0x44,0x24,32,0,0,0,0}); // lpOverlapped = nullptr
        api("WriteFile");
        bytes({0xc9,0xc3});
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
        if (target == Target::Windows) {
            imports = windows_imports(image.size());
            symbols.insert(imports.slots.begin(), imports.slots.end());
        }
        for (auto& [at, name] : references) {
            uint32_t delta = uint32_t(symbols.at(name)) - uint32_t(at + 4);
            for (int i = 0; i < 4; ++i) image[at+i] = Byte(delta >> (8*i));
        }
    }
public:
    explicit Encoder(Target t) : target(t) {}
    Bytes build(const IR& ir) {
        bytes({0xe8}); relative("main");
        if (target == Target::Windows) {
            bytes({0x89,0xc1, 0x48,0x83,0xe4,0xf0, 0x48,0x83,0xec,32});
            api("ExitProcess");
            bytes({0xcc}); // ExitProcess cannot return
            windows_writer();
        } else {
            bytes({0x89,0xc7, 0xb8,60,0,0,0, 0x0f,0x05}); // exit(eax)
        }
        for (auto& ins : ir) encode(ins);
        print_integer();
        link();
        return package(image, imports, target);
    }
};
}

void emit_executable(const IR& code, const string& output, Target target) {
    save_image(Encoder(target).build(code), output);
}
