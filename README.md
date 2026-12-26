# C++ compiler driver and handwritten frontend

Build C++17 programs, inspect tokens, or print an abstract syntax tree (AST).
All project sources and tests are written in C++.

## Build and run

Use GNU Make, a POSIX-style shell and a recent GCC installation with g++.
On Windows use the MSYS2 MinGW shell. Run from the repository root.

```sh
make
./build/cppcompiler tests/hello.cpp -o build/hello
./build/hello
# Answer: 42
make test
```

## Compile a program

```sh
./build/cppcompiler main.cpp
./build/cppcompiler main.cpp helpers.cpp -o build/app
./build/cppcompiler tests/containers.cpp -o build/containers
./build/containers
# 42
```

The driver accepts .cpp, .cc and .cxx files. By default it writes an executable
named after the first input in the current directory, with .exe on Windows.
Use -o to choose another path. Create the output directory first.

Compilation runs g++ with -std=c++17 and forwards diagnostics and exit status.
Set CXX to a single compatible compiler executable, such as clang++, to
change the toolchain. The external compiler handles preprocessing, parsing,
type checking, code generation and linking. It must be available at runtime.
The driver never runs the resulting program automatically.

## Explore the handwritten frontend

```sh
./build/cppcompiler tests/hello.cpp --tokens
./build/cppcompiler tests/hello.cpp --ast
```

These modes work on a single file independently of compilation.
The lexer records source locations. The recursive-descent parser uses
precedence climbing to build expressions and owns the tree with smart pointers.

Try changing the arguments of add in tests/hello.cpp to 2 + 3 * 4 and 5.
In the AST the multiplication appears under the addition.

The parser covers simple typed functions, declarations, auto, booleans,
qualified names such as std::cout, calls, operators, blocks, if/else and return.
It skips directives without expanding macros and performs no type checking.
Classes, templates and range-based loops in tests/containers.cpp work in
compile mode and are outside the handwritten parser's subset.
tests/invalid.cpp intentionally contains a syntax error to test diagnostics.
