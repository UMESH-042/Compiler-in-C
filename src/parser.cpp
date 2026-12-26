#include "parser.hpp"
#include <stdexcept>
#include <utility>

using T = TokenType;
using A = ASTNodeType;
namespace {
Token empty_token() { return {T::UNKNOWN, "", 0, 0}; }
bool is_type(T t) {
    return t == T::AUTO || t == T::BOOL || t == T::DOUBLE ||
           t == T::INT || t == T::FLOAT || t == T::CHAR || t == T::VOID;
}
int precedence(T type) {
    switch (type) {
    case T::ASSIGN: return 1;
    case T::LOGICAL_OR: return 2;
    case T::LOGICAL_AND: return 3;
    case T::BITWISE_OR: return 4;
    case T::BITWISE_XOR: return 5;
    case T::BITWISE_AND: return 6;
    case T::EQUAL: case T::NOT_EQUAL: return 7;
    case T::LESS_THAN: case T::GREATER_THAN: case T::LESS_EQUAL: case T::GREATER_EQUAL: return 8;
    case T::SHIFT_LEFT: case T::SHIFT_RIGHT: return 9;
    case T::PLUS: case T::MINUS: return 10;
    case T::MULTIPLY: case T::DIVIDE: case T::MODULO: return 11;
    default: return 0;
    }
}
}
Parser::Parser(Lexer lexer) : lexer_(std::move(lexer)), current_(empty_token()) { advance(); }
void Parser::advance() {
    current_ = lexer_.next();
    for (;;) {
        if (current_.type == T::COMMENT_SINGLE_LINE || current_.type == T::COMMENT_MULTI_LINE) {
            current_ = lexer_.next();
        } else if (current_.type == T::PREPROCESSOR) {
            // Recognize directives lexically; no macro expansion.
            const auto line = current_.line;
            do { current_ = lexer_.next(); }
            while (current_.type != T::END_OF_FILE && current_.line == line);
        } else break;
    }
}
Token Parser::take() { auto result = current_; advance(); return result; }
bool Parser::match(T type) {
    if (current_.type != type) return false;
    advance(); return true;
}
Token Parser::expect(T type) {
    if (current_.type != type) error("expected " + std::string(token_type_to_string(type)));
    return take();
}
void Parser::error(const std::string& message) const {
    throw std::runtime_error(std::to_string(current_.line) + ":" +
        std::to_string(current_.column) + ": " + message + ", found '" + current_.value + "'");
}
Node Parser::parse_primary() {
    switch (current_.type) {
    case T::TRUE_LITERAL: case T::FALSE_LITERAL: return create_node(A::BoolLiteral, take());
    case T::NUMBER: return create_node(A::NumberLiteral, take());
    case T::STRING: return create_node(A::StringLiteral, take());
    case T::CHAR_LITERAL: return create_node(A::CharLiteral, take());
    case T::IDENTIFIER: {
        auto name = take();
        while (match(T::SCOPE)) name.value += "::" + expect(T::IDENTIFIER).value;
        if (!match(T::OPEN_PAREN)) return create_node(A::Identifier, std::move(name));
        auto call = create_node(A::Call, std::move(name));
        if (current_.type != T::CLOSE_PAREN) {
            do { call->children.push_back(parse_expression()); } while (match(T::COMMA));
        }
        expect(T::CLOSE_PAREN);
        return call;
    }
    case T::OPEN_PAREN: {
        advance(); auto node = parse_expression(); expect(T::CLOSE_PAREN); return node;
    }
    case T::PLUS: case T::MINUS: case T::LOGICAL_NOT: case T::BITWISE_NOT: {
        auto node = create_node(A::UnaryExpr, take()); node->right = parse_primary(); return node;
    }
    default: error("expected expression");
    }
}
Node Parser::parse_expression(int minimum) {
    auto left = parse_primary();
    while (precedence(current_.type) >= minimum) {
        auto op = take();
        const auto p = precedence(op.type);
        const bool assign = op.type == T::ASSIGN;
        if (assign && left->type != A::Identifier) error("assignment requires an identifier");
        auto right = parse_expression(p + (assign ? 0 : 1));
        if (assign) {
            auto node = create_node(A::Assignment, left->token);
            node->right = std::move(right);
            left = std::move(node);
        } else {
            auto node = create_node(A::BinaryExpr, std::move(op));
            node->left = std::move(left); node->right = std::move(right);
            left = std::move(node);
        }
    }
    return left;
}
Node Parser::parse_block() {
    expect(T::OPEN_BRACE);
    auto node = create_node(A::Block, empty_token());
    while (current_.type != T::CLOSE_BRACE) {
        if (current_.type == T::END_OF_FILE) error("expected closing brace");
        node->children.push_back(parse_statement());
    }
    expect(T::CLOSE_BRACE);
    return node;
}
Node Parser::parse_statement() {
    if (current_.type == T::OPEN_BRACE) return parse_block();
    if (is_type(current_.type)) {
        auto type = take();
        auto name = expect(T::IDENTIFIER);
        if (match(T::OPEN_PAREN)) {
            auto fn = create_node(A::Function, name);
            fn->left = create_node(A::Identifier, type);
            if (!match(T::VOID) && current_.type != T::CLOSE_PAREN) {
                do {
                    if (!is_type(current_.type) || current_.type == T::VOID || current_.type == T::AUTO)
                        error("expected parameter type");
                    auto param_type = take();
                    auto param = create_node(A::VarDecl, expect(T::IDENTIFIER));
                    param->left = create_node(A::Identifier, param_type);
                    fn->children.push_back(std::move(param));
                } while (match(T::COMMA));
            }
            expect(T::CLOSE_PAREN);
            fn->right = parse_block();
            return fn;
        }
        auto decl = create_node(A::VarDecl, name);
        decl->left = create_node(A::Identifier, type);
        if (match(T::ASSIGN)) decl->right = parse_expression();
        expect(T::SEMICOLON);
        return decl;
    }
    if (current_.type == T::IF) {
        auto node = create_node(A::If, take());
        expect(T::OPEN_PAREN); node->left = parse_expression(); expect(T::CLOSE_PAREN);
        node->children.push_back(parse_statement());
        if (match(T::ELSE)) node->children.push_back(parse_statement());
        return node;
    }
    if (current_.type == T::RETURN) {
        auto node = create_node(A::Return, take());
        if (current_.type != T::SEMICOLON) node->right = parse_expression();
        expect(T::SEMICOLON);
        return node;
    }
    if (match(T::SEMICOLON)) return create_node(A::Empty, empty_token());
    auto expr = parse_expression();
    expect(T::SEMICOLON);
    if (expr->type == A::Assignment) return expr;
    auto node = create_node(A::ExpressionStatement, empty_token());
    node->right = std::move(expr);
    return node;
}
Node Parser::parse_program() {
    auto program = create_node(A::Program, empty_token());
    while (current_.type != T::END_OF_FILE) program->children.push_back(parse_statement());
    return program;
}
