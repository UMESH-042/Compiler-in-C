#pragma once
#include "ast.hpp"

class Parser {
public:
    explicit Parser(Lexer lexer);
    Node parse_program();

private:
    Lexer lexer_;
    Token current_;
    void advance();
    Token take();
    bool match(TokenType type);
    Token expect(TokenType type);
    [[noreturn]] void error(const std::string& message) const;
    Node parse_statement();
    Node parse_block();
    Node parse_expression(int minimum = 1);
    Node parse_primary();
};
