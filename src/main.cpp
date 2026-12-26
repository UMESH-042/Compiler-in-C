#include "parser.hpp"
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <utility>
#include <vector>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {
constexpr auto usage =
    "Usage: cppcompiler <file.cpp>... [-o output]\n"
    "       cppcompiler <file.cpp> [--tokens|--ast]\n";

void inspect(const std::string& file, bool tokens) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) throw std::runtime_error("could not open input file");
    std::string source{std::istreambuf_iterator<char>(stream), {}};
    if (stream.bad()) throw std::runtime_error("could not read input file");
    Lexer lexer(std::move(source));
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

int compile(const std::vector<std::string>& files, const std::string& output) {
    const char* cxx = std::getenv("CXX");
    std::vector<std::string> args{cxx && *cxx ? cxx : "g++", "-std=c++17", "-x", "c++"};
    for (const auto& file : files) {
        std::error_code ec;
        if (fs::equivalent(file, output, ec))
            throw std::runtime_error("output would overwrite input: " + file);
        args.push_back(fs::absolute(file).string());
    }
    args.emplace_back("-o");
    args.push_back(fs::absolute(output).string());

    // Keep user paths as separate arguments, including spaces and shell characters.
    std::vector<char*> argv;
    for (auto& arg : args) argv.push_back(arg.data());
    argv.push_back(nullptr);
#ifdef _WIN32
    // The Windows CRT joins arguments into a command line before spawning.
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i].find_first_of(" \t") != std::string::npos)
            args[i] = "\"" + args[i] + "\"";
        argv[i] = args[i].data();
    }
    const auto status = _spawnvp(_P_WAIT, cxx && *cxx ? cxx : "g++", argv.data());
    if (status != -1) return static_cast<int>(status);
#else
    execvp(argv[0], argv.data());
#endif
    std::cerr << "Cannot start " << args.front() << ": " << std::strerror(errno) << '\n';
    return 127;
}
}

int main(int argc, char** argv) try {
    std::vector<std::string> files;
    std::string mode, output;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help") {
            std::cout << usage;
            return 0;
        }
        if (arg == "--tokens" || arg == "--ast") {
            if (!mode.empty()) throw std::invalid_argument("choose one inspection mode");
            mode = arg;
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
    if (files.empty() || (!mode.empty() && (files.size() != 1 || !output.empty()))) {
        std::cerr << usage;
        return 2;
    }
    if (mode.empty()) {
        if (output.empty()) {
            output = fs::path(files.front()).stem().string();
#ifdef _WIN32
            output += ".exe";
#endif
        }
        return compile(files, output);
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
