#pragma once
#include <cstddef>
#include <string>
#include <string_view>

enum class TokenType {
    IDENTIFIER,
    KEYWORD,
    NUMBER,
    OPERATOR,
    SEPARATOR,
    STRING,
    CHAR_LITERAL,
    PREPROCESSOR,
    HEADER,
    END_OF_FILE,
    UNKNOWN,
    IF,
    ELSE,
    FOR,
    WHILE,
    SWITCH,
    CASE,
    DEFAULT,
    BREAK,
    CONTINUE,
    RETURN,
    DO,
    GOTO,
    SCOPE, AUTO, BOOL, TRUE_LITERAL, FALSE_LITERAL, DOUBLE,
    INT,
    FLOAT,
    CHAR,
    VOID,
    STRUCT,
    TYPEDEF,
    ENUM,
    UNION,
    SIZEOF,
    OPEN_BRACE,
    CLOSE_BRACE,
    OPEN_PAREN,
    CLOSE_PAREN,
    OPEN_BRACKET,
    CLOSE_BRACKET,
    SEMICOLON,
    COLON,
    COMMA,
    ASSIGN,
    PLUS,
    MINUS,
    MULTIPLY,
    DIVIDE,
    MODULO,
    INCREMENT,
    DECREMENT,
    EQUAL,
    NOT_EQUAL,
    LESS_THAN,
    GREATER_THAN,
    LESS_EQUAL,
    GREATER_EQUAL,
    LOGICAL_AND,
    LOGICAL_OR,
    LOGICAL_NOT,
    BITWISE_AND,
    BITWISE_OR,
    BITWISE_XOR,
    BITWISE_NOT,
    SHIFT_LEFT,
    SHIFT_RIGHT,
    COMMENT_SINGLE_LINE,
    COMMENT_MULTI_LINE,
    DOT,
};

struct Token {
    TokenType type;
    std::string value;
    std::size_t line;
    std::size_t column;
};

std::string_view token_type_to_string(TokenType type);

class Lexer {
public:
    explicit Lexer(std::string source);
    Token next();

private:
    std::string source_;
    std::size_t pos_ = 0, line_ = 1, column_ = 1;
    bool expect_header_ = false;
    char peek(std::size_t offset = 0) const;
    bool eof() const;
    char advance();
    bool consume(char c);
};
