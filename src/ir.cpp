#include "compiler.hpp"
#include <climits>
#include <iomanip>
#include <optional>

namespace {
std::optional<int> fold(long long a, long long b, const std::string& op) {
    long long result;
    if (op == "+") result = a + b;
    else if (op == "-") result = a - b;
    else if (op == "*") result = a * b;
    else if (op == "/" && b) result = a / b;
    else if (op == "%" && b && !(a == INT_MIN && b == -1)) result = a % b;
    else return {};
    if (result < INT_MIN || result > INT_MAX) return {};
    return int(result);
}
}

void optimize(IR& code) {
    IR out;
    for (auto& ins : code) {
        auto n = out.size();
        if (ins.op == Op::Binary && n >= 2 && out[n-2].op == Op::Constant &&
            out[n-1].op == Op::Constant) {
            if (auto x = fold(out[n-2].value, out[n-1].value, ins.text)) {
                out.pop_back();
                out.back().value = *x;
                continue;
            }
        }
        out.push_back(std::move(ins));
    }
    code.swap(out);
}
void dump(const IR& code, std::ostream& out) {
    static const char* names[] = {
        "function", "label", "jump", "jz", "jnz", "const", "load", "store",
        "drop", "unary", "binary", "call", "return", "text", "character", "integer"
    };
    for (auto& ins : code) {
        out << names[int(ins.op)];
        if (ins.op == Op::Text) {
            out << " \"";
            for (unsigned char c : ins.text) {
                if (c < 32 || c >= 127 || c == '"' || c == '\\')
                    out << "\\x" << std::hex << std::setfill('0') << std::setw(2) << int(c) << std::dec;
                else out << c;
            }
            out << '"';
        } else if (!ins.text.empty()) out << ' ' << ins.text;
        if (ins.value || ins.op == Op::Constant) out << ' ' << ins.value;
        out << '\n';
    }
}
