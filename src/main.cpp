#include "parser.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

int main(int argc, char** argv) {
    if (argc < 2 || argc > 3) {
        std::cerr << "Usage: ccompiler <source.c> [--tokens|--ast]\n";
        return 2;
    }
    const std::string mode = argc == 3 ? argv[2] : "both";
    if (mode != "both" && mode != "--tokens" && mode != "--ast") {
        std::cerr << "Unknown option: " << mode << '\n';
        return 2;
    }
    try {
        std::ifstream stream(argv[1], std::ios::binary);
        if (!stream) throw std::runtime_error("could not open input file");
        const std::string source{std::istreambuf_iterator<char>(stream), {}};
        if (stream.bad()) throw std::runtime_error("could not read input file");
        if (mode != "--ast") {
            std::cout << "=== Lexer Output ===\n";
            Lexer lexer(source);
            for (;;) {
                auto tok = lexer.next();
                std::cout << tok.line << ':' << tok.column << " "
                          << token_type_to_string(tok.type) << " " << tok.value << '\n';
                if (tok.type == TokenType::END_OF_FILE) break;
            }
        }
        if (mode != "--tokens") {
            std::cout << "=== Parser & AST Output ===\n";
            Parser parser{Lexer(source)};
            print_ast(*parser.parse_program(), std::cout);
        }
    } catch (const std::exception& ex) {
        std::cerr << argv[1] << ": " << ex.what() << '\n';
        return 1;
    }
}
