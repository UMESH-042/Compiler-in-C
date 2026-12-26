#include "lexer.hpp"
#include <cctype>
#include <stdexcept>
#include <unordered_map>
#include <utility>

using T = TokenType;
namespace {
const std::unordered_map<std::string, T> keywords = {
    {"auto", T::AUTO}, {"bool", T::BOOL}, {"double", T::DOUBLE},
    {"true", T::TRUE_LITERAL}, {"false", T::FALSE_LITERAL},
    {"class", T::KEYWORD}, {"namespace", T::KEYWORD}, {"using", T::KEYWORD},
    {"template", T::KEYWORD}, {"typename", T::KEYWORD}, {"const", T::KEYWORD},
    {"constexpr", T::KEYWORD}, {"public", T::KEYWORD}, {"private", T::KEYWORD},
    {"nullptr", T::KEYWORD}, {"new", T::KEYWORD}, {"delete", T::KEYWORD},
    {"if", T::IF},
    {"else", T::ELSE},
    {"for", T::FOR},
    {"while", T::WHILE},
    {"switch", T::SWITCH},
    {"case", T::CASE},
    {"default", T::DEFAULT},
    {"break", T::BREAK},
    {"continue", T::CONTINUE},
    {"return", T::RETURN},
    {"do", T::DO},
    {"goto", T::GOTO},
    {"int", T::INT},
    {"float", T::FLOAT},
    {"char", T::CHAR},
    {"void", T::VOID},
    {"struct", T::STRUCT},
    {"typedef", T::TYPEDEF},
    {"enum", T::ENUM},
    {"union", T::UNION},
    {"sizeof", T::SIZEOF},
};
const std::unordered_map<std::string, T> symbols = {
    {"::", T::SCOPE},
    {"+=", T::ASSIGN},
    {"-=", T::ASSIGN},
    {"*=", T::ASSIGN},
    {"/=", T::ASSIGN},
    {"%=", T::ASSIGN},
    {"&=", T::ASSIGN},
    {"|=", T::ASSIGN},
    {"^=", T::ASSIGN},
    {"++", T::INCREMENT},
    {"--", T::DECREMENT},
    {"==", T::EQUAL},
    {"!=", T::NOT_EQUAL},
    {"<=", T::LESS_EQUAL},
    {">=", T::GREATER_EQUAL},
    {"&&", T::LOGICAL_AND},
    {"||", T::LOGICAL_OR},
    {"<<", T::SHIFT_LEFT},
    {">>", T::SHIFT_RIGHT},
    {"+", T::PLUS},
    {"-", T::MINUS},
    {"*", T::MULTIPLY},
    {"/", T::DIVIDE},
    {"%", T::MODULO},
    {"=", T::ASSIGN},
    {"!", T::LOGICAL_NOT},
    {"<", T::LESS_THAN},
    {">", T::GREATER_THAN},
    {"&", T::BITWISE_AND},
    {"|", T::BITWISE_OR},
    {"^", T::BITWISE_XOR},
    {"~", T::BITWISE_NOT},
    {"(", T::OPEN_PAREN},
    {")", T::CLOSE_PAREN},
    {"{", T::OPEN_BRACE},
    {"}", T::CLOSE_BRACE},
    {"[", T::OPEN_BRACKET},
    {"]", T::CLOSE_BRACKET},
    {";", T::SEMICOLON},
    {",", T::COMMA},
    {":", T::COLON},
    {".", T::DOT},
};
bool alpha(char c) { return std::isalpha(static_cast<unsigned char>(c)) != 0; }
bool digit(char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }
bool space(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }
}

Lexer::Lexer(std::string source) : source_(std::move(source)) {}
bool Lexer::eof() const { return pos_ == source_.size(); }
char Lexer::peek(std::size_t offset) const {
    return offset < source_.size() - pos_ ? source_[pos_ + offset] : '\0';
}
char Lexer::advance() {
    const char c = source_[pos_++];
    if (c == '\n') { ++line_; column_ = 1; expect_header_ = false; }
    else ++column_;
    return c;
}
bool Lexer::consume(char c) {
    if (!eof() && peek() == c) { advance(); return true; }
    return false;
}

Token Lexer::next() {
    while (!eof() && space(peek())) advance();
    const auto start = pos_, line = line_, col = column_;
    auto token = [&](T type) { return Token{type, source_.substr(start, pos_ - start), line, col}; };
    auto error = [&](const std::string& message) {
        return std::runtime_error(std::to_string(line) + ":" + std::to_string(col) + ": " + message);
    };
    if (eof()) return {T::END_OF_FILE, "EOF", line, col};

    if (expect_header_) {
        expect_header_ = false;
        if (peek() == '<' || peek() == '"') {
            const char end = advance() == '<' ? '>' : '"';
            while (!eof() && peek() != end && peek() != '\n') advance();
            if (!consume(end)) throw error("unterminated include header");
            return token(T::HEADER);
        }
    }
    if (peek() == '/' && peek(1) == '/') {
        advance(); advance();
        while (!eof() && peek() != '\n') advance();
        return token(T::COMMENT_SINGLE_LINE);
    }
    if (peek() == '/' && peek(1) == '*') {
        advance(); advance();
        while (!eof() && !(peek() == '*' && peek(1) == '/')) advance();
        if (eof()) throw error("unterminated block comment");
        advance(); advance();
        return token(T::COMMENT_MULTI_LINE);
    }
    if (peek() == '#') {
        advance();
        while (peek() == ' ' || peek() == '\t') advance();
        const auto name = pos_;
        while (alpha(peek()) || peek() == '_') advance();
        expect_header_ = source_.substr(name, pos_ - name) == "include";
        return token(T::PREPROCESSOR);
    }
    if (alpha(peek()) || peek() == '_') {
        do { advance(); } while (alpha(peek()) || digit(peek()) || peek() == '_');
        auto result = token(T::IDENTIFIER);
        const auto it = keywords.find(result.value);
        if (it != keywords.end()) result.type = it->second;
        return result;
    }
    if (digit(peek()) || (peek() == '.' && digit(peek(1)))) {
        while (digit(peek())) advance();
        if (consume('.')) while (digit(peek())) advance();
        return token(T::NUMBER);
    }
    if (peek() == '"' || peek() == '\'') {
        const auto quote = advance();
        while (!eof() && peek() != '\n' && peek() != quote) {
            if (advance() == '\\') {
                if (eof() || peek() == '\n') throw error("unterminated escape");
                advance();
            }
        }
        if (!consume(quote)) throw error("unterminated literal");
        return token(quote == '"' ? T::STRING : T::CHAR_LITERAL);
    }
    if (source_.size() - pos_ >= 2) {
        const auto it = symbols.find(source_.substr(pos_, 2));
        if (it != symbols.end()) { advance(); advance(); return token(it->second); }
    }
    const auto it = symbols.find(std::string(1, advance()));
    return token(it == symbols.end() ? T::UNKNOWN : it->second);
}

std::string_view token_type_to_string(TokenType type) {
    switch (type) {
    case T::IDENTIFIER: return "IDENTIFIER";
    case T::KEYWORD: return "KEYWORD";
    case T::NUMBER: return "NUMBER";
    case T::OPERATOR: return "OPERATOR";
    case T::SEPARATOR: return "SEPARATOR";
    case T::STRING: return "STRING";
    case T::CHAR_LITERAL: return "CHAR_LITERAL";
    case T::PREPROCESSOR: return "PREPROCESSOR";
    case T::HEADER: return "HEADER";
    case T::END_OF_FILE: return "EOF";
    case T::UNKNOWN: return "UNKNOWN";
    case T::IF: return "IF";
    case T::ELSE: return "ELSE";
    case T::FOR: return "FOR";
    case T::WHILE: return "WHILE";
    case T::SWITCH: return "SWITCH";
    case T::CASE: return "CASE";
    case T::DEFAULT: return "DEFAULT";
    case T::BREAK: return "BREAK";
    case T::CONTINUE: return "CONTINUE";
    case T::RETURN: return "RETURN";
    case T::DO: return "DO";
    case T::GOTO: return "GOTO";
    case T::SCOPE: return "SCOPE";
    case T::AUTO: return "AUTO";
    case T::BOOL: return "BOOL";
    case T::TRUE_LITERAL: return "TRUE_LITERAL";
    case T::FALSE_LITERAL: return "FALSE_LITERAL";
    case T::DOUBLE: return "DOUBLE";
    case T::INT: return "INT";
    case T::FLOAT: return "FLOAT";
    case T::CHAR: return "CHAR";
    case T::VOID: return "VOID";
    case T::STRUCT: return "STRUCT";
    case T::TYPEDEF: return "TYPEDEF";
    case T::ENUM: return "ENUM";
    case T::UNION: return "UNION";
    case T::SIZEOF: return "SIZEOF";
    case T::OPEN_BRACE: return "OPEN_BRACE";
    case T::CLOSE_BRACE: return "CLOSE_BRACE";
    case T::OPEN_PAREN: return "OPEN_PAREN";
    case T::CLOSE_PAREN: return "CLOSE_PAREN";
    case T::OPEN_BRACKET: return "OPEN_BRACKET";
    case T::CLOSE_BRACKET: return "CLOSE_BRACKET";
    case T::SEMICOLON: return "SEMICOLON";
    case T::COLON: return "COLON";
    case T::COMMA: return "COMMA";
    case T::ASSIGN: return "ASSIGN";
    case T::PLUS: return "PLUS";
    case T::MINUS: return "MINUS";
    case T::MULTIPLY: return "MULTIPLY";
    case T::DIVIDE: return "DIVIDE";
    case T::MODULO: return "MODULO";
    case T::INCREMENT: return "INCREMENT";
    case T::DECREMENT: return "DECREMENT";
    case T::EQUAL: return "EQUAL";
    case T::NOT_EQUAL: return "NOT_EQUAL";
    case T::LESS_THAN: return "LESS_THAN";
    case T::GREATER_THAN: return "GREATER_THAN";
    case T::LESS_EQUAL: return "LESS_EQUAL";
    case T::GREATER_EQUAL: return "GREATER_EQUAL";
    case T::LOGICAL_AND: return "LOGICAL_AND";
    case T::LOGICAL_OR: return "LOGICAL_OR";
    case T::LOGICAL_NOT: return "LOGICAL_NOT";
    case T::BITWISE_AND: return "BITWISE_AND";
    case T::BITWISE_OR: return "BITWISE_OR";
    case T::BITWISE_XOR: return "BITWISE_XOR";
    case T::BITWISE_NOT: return "BITWISE_NOT";
    case T::SHIFT_LEFT: return "SHIFT_LEFT";
    case T::SHIFT_RIGHT: return "SHIFT_RIGHT";
    case T::COMMENT_SINGLE_LINE: return "COMMENT_SINGLE_LINE";
    case T::COMMENT_MULTI_LINE: return "COMMENT_MULTI_LINE";
    case T::DOT: return "DOT";
    }
    return "INVALID";
}
