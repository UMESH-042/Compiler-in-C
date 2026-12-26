#pragma once
#include "lexer.hpp"
#include <memory>
#include <ostream>
#include <vector>

enum class ASTNodeType {
    Program, VarDecl, Assignment, BinaryExpr, UnaryExpr, NumberLiteral,
    Identifier, StringLiteral, CharLiteral, BoolLiteral, Block, Function, If, Return,
    While, For, Break, Continue, Update, Call, ExpressionStatement, Empty
};

struct ASTNode {
    ASTNodeType type;
    Token token;
    bool read_only = false;
    std::unique_ptr<ASTNode> left, right;
    std::vector<std::unique_ptr<ASTNode>> children;

    ASTNode(ASTNodeType type, Token token);
};
using Node = std::unique_ptr<ASTNode>;
Node create_node(ASTNodeType type, Token token);
void print_ast(const ASTNode& node, std::ostream& out, int indent = 0);
