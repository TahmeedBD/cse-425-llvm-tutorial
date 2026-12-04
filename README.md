# LLVM Kaleidoscope Tutorial

This project develops a reusable language implementation alongside the LLVM Kaleidoscope tutorial. [LLVM tutorial](https://llvm.org/docs/tutorial/MyFirstLanguageFrontend/index.html) · [Language design](docs/LANGUAGE_DESIGN.md)

Implementation notes for [Chapter 1](docs/CHAPTER_01.md), [Chapter 2](docs/CHAPTER_02.md), [Chapter 3](docs/CHAPTER_03.md), [Chapter 4](docs/CHAPTER_04.md), [Chapter 5](docs/CHAPTER_05.md), [Chapter 6](docs/CHAPTER_06.md) and [Chapter 7](docs/CHAPTER_07.md).

## Current milestone — Chapter 7 local variables

The compiler parses source, checks names and types, and emits verified LLVM IR.
It supports typed float and bool functions, explicit returns, arithmetic,
comparisons, short-circuit Boolean operators, conditional expressions, `for`
statements, and forward calls within a source file. Local declarations use
`x: float = 0` for a mutable binding and `let x: float = 0` for a read-only
binding. Assignments such as `x = x + 1` are statements.
Use the optimizer to inspect optimized LLVM IR or run standalone expressions
as native code through LLVM's JIT.

### Build and test

Use a C++17-capable compiler and LLVM 21.1 development libraries with the native
target and ORC JIT. The reference WSL toolchain is Clang/LLVM 21.1.8, GCC 15.2,
CMake, Ninja and clang-format. The CLI regression suite uses a POSIX shell.
LLVM's CMake exports may require development packages for LLVM's transitive
dependencies. On Ubuntu/WSL, install `libzstd-dev` if configuration reports
missing `zstd::libzstd_shared`.

```sh
llvm-config --version
make CXX=clang++
make test CXX=clang++
```

To select a non-default LLVM installation, set `LLVM_CONFIG` for Make or
`LLVM_DIR` for CMake (the latter can be obtained from `llvm-config --cmakedir`).

```sh
cmake -S . -B build/cmake -G Ninja -DCMAKE_CXX_COMPILER=clang++ \
  -DLLVM_DIR="$(llvm-config --cmakedir)"
cmake --build build/cmake
ctest --test-dir build/cmake --output-on-failure
```

### Run

```sh
printf 'function square(x: float) -> float:\n    return x * x\nsquare(3)\n' | ./toy --run
./toy path/to/source
./toy --opt path/to/source
./toy --run path/to/source
./toy --ast path/to/source
./toy --tokens path/to/source
```

With no file argument, the driver reads standard input until EOF. Plain `toy`
prints verified LLVM IR, `--opt` prints verified optimized IR, and `--run`
optimizes and executes top-level expressions in source order. `--run` prints
one value per line, with Boolean results spelled `true` or `false`. Function
definitions are available to expressions throughout the input. The inspection
modes stop after parsing or tokenization. Source-located diagnostics go to
stderr and cause a nonzero exit status.

To independently verify the generated IR:

```sh
./toy --opt path/to/source > build/example.ll
llvm-as build/example.ll -o build/example.bc
opt -passes=verify -disable-output build/example.bc
```

### Formatting

```sh
make format
clang-format --dry-run --Werror toy.cpp src/*.h src/*.cpp tests/*.cpp
```

C++ source follows LLVM style, with two-space indentation and an 80-column
limit. The source language uses four-space block indentation.

## Structure

- toy.cpp — command-line driver
- src/lexer.h and src/lexer.cpp — tokens and lexical analysis
- src/ast.h and src/ast.cpp — backend-independent AST
- src/parser.h and src/parser.cpp — recursive descent and precedence climbing
- src/semantic.h and src/semantic.cpp — static name and type analysis
- src/codegen.h and src/codegen.cpp — typed IR, control-flow lowering and verification
- src/optimizer.h and src/optimizer.cpp — LLVM optimization passes
- src/jit.h and src/jit.cpp — native execution through LLVM ORC
- tests/ — lexer, parser, semantic, code generation and CLI regression tests
- docs/ — project design and milestone notes
