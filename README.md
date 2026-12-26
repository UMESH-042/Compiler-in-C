# C Compiler in C++ (C++17)

An educational, hand-written compiler frontend for a small subset of C.
Originally written in C in 2025; migrated to C++17 while retaining the
original lexer → parser → abstract syntax tree (AST) structure.

## What works today

- Lexer: identifiers, keywords, decimal numbers, strings, character literals,
  comments, preprocessor directive tokens, include headers and common operators.
- Parser: declarations with optional initializers, assignments, arithmetic,
  comparison, logical and bitwise expressions, parentheses, blocks, if/else,
  return statements, zero-parameter function definitions and named function calls.
- AST: tree output with deterministic operator precedence and associativity;
  automatic ownership through `std::unique_ptr` and `std::vector`.
- Diagnostics: line/column information, invalid syntax and unterminated literals
  or comments; nonzero exit status on errors.

This is a **frontend prototype**, not an implementation of full ISO C.
It does not generate executables, perform type checking, expand macros,
or parse general C constructs such as loops, arrays, pointers, typed function
parameters, structs and declarations with multiple declarators.

## Architecture

```
C source file (.c)
    |
    v
Lexer -> Tokens (type, lexeme, line, column)
    |
    v
Recursive-descent / precedence-climbing parser
    |
    v
Abstract syntax tree -> printed AST
```

## Build and run

Requirements: a C++17 compiler, GNU Make and a POSIX-style shell (Linux,
macOS, or Windows using MSYS2/MinGW).

```sh
make
./build/ccompiler tests/test.c
./build/ccompiler tests/test.c --tokens
./build/ccompiler tests/sample1.c --ast
make test
```

Without Make:

```sh
g++ -std=c++17 -Wall -Wextra -Wpedantic src/main.cpp src/lexer.cpp src/parser.cpp src/ast.cpp -o ccompiler
./ccompiler tests/test.c
```

## Example

Input:

```c
int a;
a = 5 + 2 * 3;
```

AST:

```
Program
  VarDecl: a
    Identifier: int
  Assign to: a
    BinaryExpr: +
      Number: 5
      BinaryExpr: *
        Number: 2
        Number: 3
```

## Project structure

- `src/lexer.*` — lexer, tokens and position tracking
- `src/parser.*` — syntax parser
- `src/ast.*` — AST ownership and display
- `src/main.cpp` — command-line entry point
- `tests/` — original sample, positive/negative samples and frontend tests

## Roadmap

1. Expand the supported C grammar.
2. Add a symbol table, scopes and semantic/type analysis.
3. Define an intermediate representation and implement lowering.
4. Implement code generation and executable output.
5. Add optimization passes and broader conformance tests.

See [Crafting Interpreters](https://craftinginterpreters.com/) for background
reading on hand-written language implementations.
