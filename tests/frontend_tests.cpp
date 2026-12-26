#include "parser.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
using T = TokenType;
using A = ASTNodeType;
void check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}
Node parse(std::string input) { return Parser{Lexer(std::move(input))}.parse_program(); }
template<class F> void rejects(F f) {
    try { f(); } catch (const std::runtime_error&) { return; }
    throw std::runtime_error("expected an error");
}
int main() {
    Lexer lexer("#include <iostream>\nint a; a<10; a<=20; a<<2; // comment\n\"a\\\"b\"");
    check(lexer.next().type == T::PREPROCESSOR, "directive");
    check(lexer.next().value == "<iostream>", "header");
    check(lexer.next().line == 2, "line number");
    check(lexer.next().value == "a", "identifier");
    check(lexer.next().type == T::SEMICOLON, "semicolon");
    lexer.next();
    check(lexer.next().type == T::LESS_THAN, "less than not header");
    check(lexer.next().value == "10", "less-than operand preserved");
    lexer.next(); lexer.next();
    check(lexer.next().type == T::LESS_EQUAL, "less equal");
    lexer.next(); lexer.next(); lexer.next();
    check(lexer.next().type == T::SHIFT_LEFT, "shift left");
    lexer.next(); lexer.next();
    check(lexer.next().type == T::COMMENT_SINGLE_LINE, "comment");
    check(lexer.next().value == "\"a\\\"b\"", "escaped quote");
    check(lexer.next().type == T::END_OF_FILE, "EOF");
    check(Lexer(std::string(300, 'x')).next().value.size() == 300, "long identifier");
    check(Lexer("/* ok */").next().type == T::COMMENT_MULTI_LINE, "block comment");
    rejects([] { Lexer("/* bad").next(); });
    rejects([] { Lexer("\"bad").next(); });
    rejects([] { Lexer("'bad").next(); });
    auto ast = parse("int a; a = 1+2*3; a = 8-3-2; a = (1+2)*3; a = b = 4;");
    check(ast->children.size() == 5, "statement count");
    auto& rhs = ast->children[1]->right;
    check(rhs->token.value == "+" && rhs->right->token.value == "*", "precedence");
    check(ast->children[2]->right->left->token.value == "-", "left associativity");
    check(ast->children[3]->right->left->token.value == "+", "parentheses");
    check(ast->children[4]->right->type == A::Assignment, "right associative assignment");
    auto cpp = parse("bool same(int a, int b) { return a == b; }");
    check(cpp->children.front()->children.size() == 2, "typed parameters");
    auto stream = parse("std::cout << true;");
    check(stream->children.front()->right->right->type == A::BoolLiteral, "boolean output");
    auto fn = parse("#define X 1\nint main(){ if (1<2) foo(1,2); else return 3; }");
    check(fn->children.size() == 1 && fn->children[0]->type == A::Function, "function");
    check(fn->children[0]->right->children[0]->children.size() == 2, "if/else");
    rejects([] { parse("int a; a = 1 + ;"); });
    rejects([] { parse("int a"); });
    rejects([] { parse("int main(){"); });
    rejects([] { parse("1=2;"); });
    rejects([] { parse("while (1) {}"); });
    std::cout << "All frontend checks passed\n";
}
