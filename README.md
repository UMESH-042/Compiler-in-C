# Compiler-in-CPP

A handwritten compiler for a small C++ subset on x86-64 Linux. It turns
source files directly into a static ELF executable. Compilation runs in one
process without invoking a host compiler, assembler, linker or shell.
Generated programs use Linux system calls for output and process exit.

## Try it

Use Linux x86-64 or an x86-64 Linux distribution in WSL on Windows.
Building the compiler itself requires Make, a C++17 toolchain and Linux
development headers. The compiler is not self-hosting.

```sh
make
./build/cppcompiler tests/hello.cpp -o build/hello
./build/hello
# Answer: 42
make test
```

To check independence from external tools after building, try

```sh
PATH=/nonexistent CXX=/nonexistent ./build/cppcompiler tests/hello.cpp -o build/hello
./build/hello
```

Use one or more .cpp, .cc or .cxx files. Without -o the executable takes
the first input's stem in the current directory. The compiler never runs it.

## Follow a program through the compiler

```sh
./build/cppcompiler tests/hello.cpp --tokens
./build/cppcompiler tests/hello.cpp --ast
./build/cppcompiler tests/hello.cpp --ir
```

1. src/lexer.cpp produces tokens with line and column numbers. --tokens
   displays these before preprocessing.
2. src/preprocess.cpp handles object-like #define and #undef directives
   and recognizes the built-in <iostream> header.
3. src/parser.cpp builds the syntax tree with recursive descent and
   precedence climbing. --ast prints it.
4. src/semantic.cpp gathers signatures across files, resolves scoped names,
   checks calls and returns, and lowers expressions and control flow to a
   stack-based intermediate representation (IR).
5. src/ir.cpp folds constant arithmetic. For example, 2 + 5 * 8 becomes
   a single const 42 instruction in --ir.
6. src/x86.cpp encodes instructions, patches relative branches, calls and
   string addresses, and writes ELF headers and machine code in one file.
   It uses a private stack calling convention. Arguments are pushed left
   to right. The callee returns a scalar in eax.

## Language coverage

- int main(), functions, prototypes, recursion, local variables, const,
  int (signed 32-bit), char (signed byte), bool, local auto and void results
- Arithmetic, comparisons, bitwise operations, short-circuit logic,
  assignment, compound arithmetic assignments and increment/decrement
- Blocks, if/else, for, while, break, continue and return
- Built-in std::cout with integer, boolean, character and literal string
  output, plus std::endl. Output is unbuffered.

This is an educational subset. It does not implement general headers,
conditional preprocessing, the standard library, classes, templates,
overloading, pointers, references, arrays, floating point, global variables,
exceptions or external object linking. tests/containers.cpp records a future
language target and is expected to fail. There is no fallback compiler.

The compiler resolves functions across all input files regardless of
declaration order. Plain uninitialized locals are zero-filled. Return
checking is conservative for loops. It does not diagnose all invalid C++
or handle undefined behavior such as division by zero. Native Windows PE
and macOS binaries are outside this target.
