#include "ast.hpp"
#include <utility>

ASTNode::ASTNode(ASTNodeType type, Token token) : type(type), token(std::move(token)) {}
Node create_node(ASTNodeType type, Token token) {
    return std::make_unique<ASTNode>(type, std::move(token));
}
void print_ast(const ASTNode& node, std::ostream& out, int indent) {
    const char* name = "";
    switch (node.type) {
    case ASTNodeType::Program: name = "Program"; break;
    case ASTNodeType::VarDecl: name = "VarDecl"; break;
    case ASTNodeType::Assignment: name = "Assign to"; break;
    case ASTNodeType::BinaryExpr: name = "BinaryExpr"; break;
    case ASTNodeType::UnaryExpr: name = "UnaryExpr"; break;
    case ASTNodeType::NumberLiteral: name = "Number"; break;
    case ASTNodeType::Identifier: name = "Identifier"; break;
    case ASTNodeType::StringLiteral: name = "String"; break;
    case ASTNodeType::BoolLiteral: name = "Bool"; break;
    case ASTNodeType::CharLiteral: name = "Char"; break;
    case ASTNodeType::Block: name = "Block"; break;
    case ASTNodeType::Function: name = "Function"; break;
    case ASTNodeType::If: name = "If"; break;
    case ASTNodeType::Return: name = "Return"; break;
    case ASTNodeType::While: name = "While"; break;
    case ASTNodeType::For: name = "For"; break;
    case ASTNodeType::Break: name = "Break"; break;
    case ASTNodeType::Continue: name = "Continue"; break;
    case ASTNodeType::Update: name = "Update"; break;
    case ASTNodeType::Call: name = "Call"; break;
    case ASTNodeType::ExpressionStatement: name = "ExpressionStatement"; break;
    case ASTNodeType::Empty: name = "Empty"; break;
    }
    out << std::string(static_cast<std::size_t>(indent) * 2, ' ') << name;
    if (!node.token.value.empty()) out << ": " << node.token.value;
    out << '\n';
    if (node.left) print_ast(*node.left, out, indent + 1);
    for (const auto& child : node.children) print_ast(*child, out, indent + 1);
    if (node.right) print_ast(*node.right, out, indent + 1);
}
