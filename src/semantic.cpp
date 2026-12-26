#include "compiler.hpp"
#include <charconv>
#include <map>
#include <stdexcept>

namespace {
using A = ASTNodeType;
using N = ASTNode;
using std::string;
struct Symbol { string type; int offset; bool read_only; };
struct Signature {
    string result;
    std::vector<string> params;
    bool defined;
};
class Analyzer {
    IR code;
    std::map<string, Signature> functions;
    std::vector<std::map<string, Symbol>> scopes;
    std::vector<std::pair<string,string>> loops;
    string file, result;
    int locals = 0, serial = 0;

    [[noreturn]] void fail(const N& n, string message) {
        throw std::runtime_error(file + ":" + std::to_string(n.token.line) + ":" +
                                 std::to_string(n.token.column) + ": " + message);
    }
    void emit(Op op, int value = 0, string text = {}) {
        code.push_back({op, value, std::move(text)});
    }
    string label() { return "." + std::to_string(++serial); }
    void bind(const N& n, string type, int offset) {
        if (!scopes.back().emplace(n.token.value, Symbol{type, offset, n.read_only}).second)
            fail(n, "redeclaration of " + n.token.value);
    }
    Symbol find(const N& n) {
        for (auto it = scopes.rbegin(); it != scopes.rend(); ++it) {
            auto entry = it->find(n.token.value);
            if (entry != it->end()) return entry->second;
        }
        fail(n, "unknown variable " + n.token.value);
    }
    string scalar(string type, const N& n) {
        if (type != "int" && type != "bool" && type != "char")
            fail(n, "expected int, bool or char, got " + type);
        return type;
    }
    void convert(const string& type) {
        if (type != "int") emit(Op::Unary, 0, type);
    }
    string literal(const N& n) {
        const auto& raw = n.token.value;
        string value;
        for (size_t i = 1; i + 1 < raw.size(); ++i) {
            if (raw[i] != '\\') value += raw[i];
            else {
                switch (raw[++i]) {
                case 'n': value += '\n'; break;
                case 't': value += '\t'; break;
                case 'r': value += '\r'; break;
                case '0': value += '\0'; break;
                case '\\': case '"': case '\'': value += raw[i]; break;
                default: fail(n, "unsupported escape sequence");
                }
            }
        }
        return value;
    }
    string value(const N& n) { return scalar(expr(n), n); }
    string expr(const N& n) {
        const auto& name = n.token.value;
        switch (n.type) {
        case A::NumberLiteral: {
            int x = 0;
            auto end = name.data() + name.size();
            auto parsed = std::from_chars(name.data(), end, x, name[0] == '0' ? 8 : 10);
            if (parsed.ec != std::errc{} || parsed.ptr != end) fail(n, "invalid or unsupported integer");
            emit(Op::Constant, x);
            return "int";
        }
        case A::BoolLiteral: emit(Op::Constant, name == "true"); return "bool";
        case A::CharLiteral: {
            auto s = literal(n);
            if (s.size() != 1) fail(n, "expected a single byte character");
            emit(Op::Constant, static_cast<signed char>(s[0]));
            return "char";
        }
        case A::Identifier: {
            if (name == "std::cout") return "ostream";
            auto var = find(n);
            emit(Op::Load, var.offset);
            return var.type;
        }
        case A::Assignment: {
            auto var = find(n);
            if (var.read_only) fail(n, "assignment to const variable");
            value(*n.right);
            convert(var.type);
            emit(Op::Store, var.offset);
            return var.type;
        }
        case A::Update: {
            auto var = find(n.left ? *n.left : *n.right);
            if (var.read_only) fail(n, "update of const variable");
            if (var.type == "bool") fail(n, "cannot increment or decrement bool");
            if (n.left) emit(Op::Load, var.offset);
            emit(Op::Load, var.offset);
            emit(Op::Constant, 1);
            emit(Op::Binary, 0, name.substr(0, 1));
            convert(var.type);
            emit(Op::Store, var.offset);
            if (n.left) emit(Op::Drop);
            return var.type;
        }
        case A::Call: {
            if (!functions.count(name) || !functions.at(name).defined || name == "main")
                fail(n, "unresolved or invalid call to " + name);
            auto& fn = functions.at(name);
            if (fn.params.size() != n.children.size()) fail(n, "wrong argument count for " + name);
            for (size_t i = 0; i < n.children.size(); ++i) {
                value(*n.children[i]);
                convert(fn.params[i]);
            }
            emit(Op::Call, int(fn.params.size()), name);
            return fn.result;
        }
        case A::UnaryExpr:
            value(*n.right);
            emit(Op::Unary, 0, name);
            return name == "!" ? "bool" : "int";
        case A::BinaryExpr: {
            auto left = expr(*n.left);
            auto& right = *n.right;
            if (left == "ostream" && name == "<<") {
                if (right.type == A::StringLiteral)
                    emit(Op::Text, 0, string(literal(right).c_str()));
                else if (right.type == A::Identifier && right.token.value == "std::endl")
                    emit(Op::Text, 0, "\n");
                else emit(value(right) == "char" ? Op::Character : Op::Integer);
                return left;
            }
            scalar(left, *n.left);
            if (name == "&&" || name == "||") {
                auto skip = label(), done = label();
                emit(name == "&&" ? Op::Zero : Op::Nonzero, 0, skip);
                value(right);
                convert("bool");
                emit(Op::Jump, 0, done);
                emit(Op::Label, 0, skip);
                emit(Op::Constant, name == "||");
                emit(Op::Label, 0, done);
                return "bool";
            }
            value(right);
            emit(Op::Binary, 0, name);
            return name == "==" || name == "!=" || name == "<" || name == ">" ||
                   name == "<=" || name == ">=" ? "bool" : "int";
        }
        default: fail(n, "unsupported expression");
        }
    }
    void discard(const N& n) {
        if (expr(n) != "ostream") emit(Op::Drop);
    }
    bool scoped(const N& n) {
        scopes.emplace_back();
        bool returns = statement(n);
        scopes.pop_back();
        return returns;
    }
    bool block(const N& n) {
        bool returns = false;
        for (auto& child : n.children) returns = statement(*child) || returns;
        return returns;
    }
    bool statement(const N& n) {
        switch (n.type) {
        case A::Block: {
            scopes.emplace_back();
            bool returns = block(n);
            scopes.pop_back();
            return returns;
        }
        case A::VarDecl: {
            auto type = n.left->token.value;
            if (n.read_only && !n.right) fail(n, "const requires an initializer");
            if (type == "auto" && !n.right) fail(n, "auto requires an initializer");
            int offset = -8 * ++locals;
            if (type != "auto") bind(n, scalar(type, n), offset);
            if (n.right) {
                auto actual = value(*n.right);
                if (type == "auto") bind(n, actual, offset);
                else convert(type);
            } else emit(Op::Constant, 0);
            emit(Op::Store, offset);
            emit(Op::Drop);
            break;
        }
        case A::ExpressionStatement: discard(*n.right); break;
        case A::Assignment: discard(n); break;
        case A::Empty: break;
        case A::If: {
            auto otherwise = label(), done = label();
            value(*n.left);
            emit(Op::Zero, 0, otherwise);
            bool yes = scoped(*n.children[0]);
            emit(Op::Jump, 0, done);
            emit(Op::Label, 0, otherwise);
            bool no = n.children.size() == 2 && scoped(*n.children[1]);
            emit(Op::Label, 0, done);
            return yes && no;
        }
        case A::For: case A::While: {
            scopes.emplace_back();
            auto test = label(), next = label(), done = label();
            if (n.type == A::For) statement(*n.children.front());
            emit(Op::Label, 0, test);
            if (n.left) {
                value(*n.left);
                emit(Op::Zero, 0, done);
            }
            loops.emplace_back(next, done);
            scoped(*n.children.back());
            loops.pop_back();
            emit(Op::Label, 0, next);
            if (n.right) discard(*n.right);
            emit(Op::Jump, 0, test);
            emit(Op::Label, 0, done);
            scopes.pop_back();
            break;
        }
        case A::Break: case A::Continue:
            if (loops.empty()) fail(n, "loop control outside loop");
            emit(Op::Jump, 0, n.type == A::Break ? loops.back().second : loops.back().first);
            break;
        case A::Return:
            if (bool(n.right) != (result != "void")) fail(n, "return type mismatch");
            if (n.right) {
                value(*n.right);
                convert(result);
            } else emit(Op::Constant, 0);
            emit(Op::Return);
            return true;
        default: fail(n, "unsupported statement");
        }
        return false;
    }
    void declare(const N& fn) {
        if (fn.type != A::Function) fail(fn, "expected a function");
        Signature sig{fn.left->token.value, {}, bool(fn.right)};
        if (sig.result != "void") scalar(sig.result, fn);
        for (auto& p : fn.children) sig.params.push_back(scalar(p->left->token.value, *p->left));
        auto name = fn.token.value;
        if (name == "main" && (sig.result != "int" || !sig.params.empty()))
            fail(fn, "expected int main()");
        auto [it, fresh] = functions.emplace(name, sig);
        if (!fresh) {
            auto& old = it->second;
            if (old.result != sig.result || old.params != sig.params || (old.defined && sig.defined))
                fail(fn, "conflicting or duplicate function " + name);
            old.defined |= sig.defined;
        }
    }
    void define(const N& fn) {
        if (!fn.right) return;
        locals = 0;
        result = fn.left->token.value;
        scopes.emplace_back();
        int offset = 8 + 8 * int(fn.children.size());
        for (auto& p : fn.children) {
            if (!p->token.value.empty()) bind(*p, p->left->token.value, offset);
            offset -= 8;
        }
        auto entry = code.size();
        emit(Op::Function, 0, fn.token.value);
        if (!block(*fn.right)) {
            if (result != "void" && fn.token.value != "main") fail(fn, "missing return");
            emit(Op::Constant, 0);
            emit(Op::Return);
        }
        code[entry].value = locals * 8;
        scopes.pop_back();
    }
public:
    IR run(const std::vector<Unit>& units) {
        for (auto& u : units) {
            file = u.path;
            for (auto& fn : u.program->children) declare(*fn);
        }
        if (!functions.count("main") || !functions.at("main").defined)
            throw std::runtime_error("missing int main()");
        for (auto& u : units) {
            file = u.path;
            for (auto& fn : u.program->children) define(*fn);
        }
        return std::move(code);
    }
};
}
IR lower(const std::vector<Unit>& units) { return Analyzer{}.run(units); }
