#include "parser.hpp"
#include <map>
#include <stdexcept>

using T = TokenType;
namespace {
[[noreturn]] void error(const Token& t, std::string message) {
    throw std::runtime_error(std::to_string(t.line) + ":" + std::to_string(t.column) +
                             ": " + message);
}
using Macros = std::map<std::string, std::vector<Token>>;
void expand(Token t, const Macros& macros, std::vector<Token>& tokens, size_t& budget, unsigned depth = 0) {
    if (depth >= 64 || !budget--) error(t, "macro or token limit exceeded");
    auto it = macros.find(t.value);
    if (t.type != T::IDENTIFIER || it == macros.end()) {
        tokens.push_back(std::move(t));
        return;
    }
    for (auto part : it->second) {
        part.line = t.line;
        part.column = t.column;
        expand(part, macros, tokens, budget, depth + 1);
    }
}
}

std::vector<Token> preprocess(Lexer lexer) {
    Macros macros;
    std::vector<Token> out;
    auto next = [&] {
        auto t = lexer.next();
        while (t.type == T::COMMENT_SINGLE_LINE || t.type == T::COMMENT_MULTI_LINE)
            t = lexer.next();
        return t;
    };
    auto t = next();
    size_t last = 0, budget = 1000000;
    while (t.type != T::END_OF_FILE) {
        if (t.type != T::PREPROCESSOR) {
            last = t.line;
            expand(t, macros, out, budget);
            t = next();
            continue;
        }
        if (last == t.line) error(t, "directive must start a line");
        auto directive = t;
        auto name = t.value.substr(1);
        name.erase(0, name.find_first_not_of(" \t"));
        std::vector<Token> args;
        t = next();
        while (t.line == directive.line && t.type != T::END_OF_FILE) {
            args.push_back(t);
            t = next();
        }
        if (name == "include") {
            if (args.size() != 1 || args[0].value != "<iostream>")
                error(directive, "only built-in <iostream> is supported");
        } else if (name == "define" || name == "undef") {
            if (args.empty() || args[0].type != T::IDENTIFIER) error(directive, "expected macro name");
            auto key = args.front();
            if (name == "undef") {
                if (args.size() != 1) error(directive, "expected one macro name");
                macros.erase(key.value);
            } else {
                if (args.size() > 1 && args[1].value == "(" &&
                    args[1].column == key.column + key.value.size())
                    error(key, "function-like macros unsupported");
                macros[key.value] = std::vector<Token>(args.begin()+1, args.end());
            }
        } else error(directive, "unsupported directive " + directive.value);
    }
    out.push_back(t);
    return out;
}
