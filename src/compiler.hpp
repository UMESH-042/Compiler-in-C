#pragma once
#include "ast.hpp"
#include <string>
#include <vector>

struct Unit {
    std::string path;
    Node program;
};

// Stack IR. Scalar operands occupy one slot. Branch conditions consume a slot.
enum class Op {
    Function, Label, Jump, Zero, Nonzero, Constant, Load, Store, Drop,
    Unary, Binary, Call, Return, Text, Character, Integer
};
struct Instruction {
    Op op;
    int value;
    std::string text;
};
using IR = std::vector<Instruction>;
IR lower(const std::vector<Unit>& units);
void optimize(IR& code);
void dump(const IR& code, std::ostream& out);
enum class Target { Windows, Linux };
void emit_executable(const IR& code, const std::string& output, Target target);
