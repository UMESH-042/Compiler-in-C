# Compiler-in-CPP

A handwritten compiler for a small C++ subset. It generates Windows x64
console applications (PE32+) and Linux x86-64 ELF executables. Both targets
work from either host. No compiler, assembler, shell or linker is invoked
when compiling user programs. A C++17 toolchain builds the compiler itself.

## Windows x64 with VS Code

1. Download the Windows x64 UCRT ZIP from
   [LLVM-MinGW releases](https://github.com/mstorsjo/llvm-mingw/releases/latest).
   Extract it so the compiler is at `D:\Tools\llvm-mingw\bin\clang++.exe`.
   Alternatively set LLVM_MINGW to the extracted directory before starting VS Code.
2. Open the repository folder in VS Code, for example
   `D:\Development\Compiler-in-CPP`. No WSL or global PATH edits are needed.
3. Press Ctrl+Shift+B. The default task builds the compiler and runs hello.
   Expect `Answer: 42`. Use Terminal > Run Task > Compiler: test for checks.
   The tests use PowerShell. Follow local script policy on managed machines.

From the VS Code PowerShell terminal the equivalent commands are

```powershell
.\windows.cmd run
.\windows.cmd test
.\build\cppcompiler.exe tests\hello.cpp -o build\demo.exe
.\build\demo.exe
.\build\cppcompiler.exe --target linux tests\hello.cpp -o build\demo.elf
```

The batch script keeps temporary build files under build and changes PATH
only in its own process. Windows outputs use the console subsystem and
import GetStdHandle, WriteFile and ExitProcess from KERNEL32.dll.
The minimal PE format uses a fixed image base and has no unwind metadata.
Use ordinary ASCII paths for the Windows driver.

## Linux x86-64

Use Make and a C++17 toolchain. To create a Windows binary from Linux use
`./build/cppcompiler --target windows tests/hello.cpp -o build/hello.exe`.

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
the first input's stem in the current directory, with .exe for Windows. The compiler never runs it.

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
   string addresses, and calls src/image.cpp to write PE or ELF headers and machine code.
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
or handle undefined behavior such as division by zero. macOS binaries are outside this target.
