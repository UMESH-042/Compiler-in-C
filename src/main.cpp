#include "parser.hpp"
#include "compiler.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>
namespace fs = std::filesystem;

namespace {
constexpr auto usage =
    "Usage: cppcompiler <file.cpp>... [--target windows|linux] [-o output]\n"
    "       cppcompiler <file.cpp> [--tokens|--ast|--ir]\n";

Lexer read_source(const std::string& file) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) throw std::runtime_error("could not open input file");
    std::string source{std::istreambuf_iterator<char>(stream), {}};
    if (stream.bad()) throw std::runtime_error("could not read input file");
    return Lexer(std::move(source));
}

void inspect(const std::string& file, bool tokens) {
    auto lexer = read_source(file);
    if (!tokens) {
        Parser parser{std::move(lexer)};
        print_ast(*parser.parse_program(), std::cout);
        return;
    }
    for (;;) {
        auto tok = lexer.next();
        std::cout << tok.line << ':' << tok.column << " "
                  << token_type_to_string(tok.type) << " " << tok.value << '\n';
        if (tok.type == TokenType::END_OF_FILE) break;
    }
}

int compile(const std::vector<std::string>& files, const std::string& output, bool show_ir, Target target) {
    std::vector<Unit> units;
    for (const auto& file : files) {
        std::error_code ec;
        if (!show_ir && fs::equivalent(file, output, ec))
            throw std::runtime_error("output would overwrite input: " + file);
        try {
            units.push_back({file, Parser(read_source(file)).parse_program()});
        } catch (const std::exception& e) {
            throw std::runtime_error(file + ": " + e.what());
        }
    }
    auto code = lower(units);
    optimize(code);
    if (show_ir) dump(code, std::cout);
    else emit_executable(code, output, target);
    return 0;
}
}

int main(int argc, char** argv) try {
    std::vector<std::string> files;
    std::string mode, output;
#ifdef _WIN32
    Target target = Target::Windows;
#else
    Target target = Target::Linux;
#endif
    bool explicit_target = false;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help") {
            std::cout << usage;
            return 0;
        }
        if (arg == "--tokens" || arg == "--ast" || arg == "--ir") {
            if (!mode.empty()) throw std::invalid_argument("choose one inspection mode");
            mode = arg;
        } else if (arg == "--target") {
            if (explicit_target || ++i == argc)
                throw std::invalid_argument("expected one target: windows or linux");
            explicit_target = true;
            std::string name = argv[i];
            if (name == "windows") target = Target::Windows;
            else if (name == "linux") target = Target::Linux;
            else throw std::invalid_argument("unknown target: " + name);
        } else if (arg == "-o") {
            if (!output.empty() || ++i == argc || !*argv[i])
                throw std::invalid_argument("expected one output path");
            output = argv[i];
        } else {
            const auto ext = fs::path(arg).extension();
            if (arg.empty() || arg.front() == '-' || (ext != ".cpp" && ext != ".cc" && ext != ".cxx"))
                throw std::invalid_argument("expected a C++ source file, got " + arg);
            files.push_back(arg);
        }
    }
    if (files.empty() || (!mode.empty() && ((mode != "--ir" && files.size() != 1) || !output.empty()))) {
        std::cerr << usage;
        return 2;
    }
    if (mode.empty() || mode == "--ir") {
        if (output.empty()) {
            output = fs::path(files.front()).stem().string();
            if (target == Target::Windows) output += ".exe";
        }
        return compile(files, output, mode == "--ir", target);
    }
    try {
        inspect(files.front(), mode == "--tokens");
    } catch (const std::exception& ex) {
        std::cerr << files.front() << ": " << ex.what() << '\n';
        return 1;
    }
    return 0;
} catch (const std::exception& ex) {
    std::cerr << ex.what() << '\n';
    return 2;
}
