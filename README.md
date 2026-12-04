# LLVM Kaleidoscope Tutorial

This project follows the [LLVM Kaleidoscope tutorial](https://llvm.org/docs/tutorial/MyFirstLanguageFrontend/index.html) while developing a reusable language implementation. See the [language design specification](docs/LANGUAGE_DESIGN.md), [Chapter 1](docs/CHAPTER_01.md), [Chapter 2](docs/CHAPTER_02.md) and [Chapter 3](docs/CHAPTER_03.md) implementation notes.

## Current milestone: Chapter 3 — LLVM IR generation

The compiler parses source, checks names and types, and emits verified LLVM IR.
It supports typed float and bool functions, explicit returns, arithmetic,
comparisons, function calls and forward references within a source file.
Standalone expressions generate synthetic functions. The compiler does not
execute source programs or run an optimization pipeline yet.

### Build and test

Use a C++17-capable compiler and LLVM 21.1 development libraries. The reference
WSL toolchain is Clang/LLVM 21.1.8, GCC 15.2, CMake, Ninja and clang-format.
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
printf 'function square(x: float) -> float:\n    return x * x\nsquare(3)\n' | ./toy
./toy path/to/source
./toy --ast path/to/source
./toy --tokens path/to/source
```

Without a file argument, the driver reads standard input until EOF.
The default mode prints LLVM IR to stdout; inspection modes stop after parsing
or tokenization respectively. Source-located diagnostics go to stderr and
cause a nonzero exit status.

To independently verify the generated IR:

```sh
./toy path/to/source > build/example.ll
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

### Subsequent chapters

Chapter 4 adds optimization and JIT execution. No execution or external
function declarations are implemented in Chapter 3.

## Structure

- toy.cpp — command-line driver
- src/lexer.h and src/lexer.cpp — tokens and lexical analysis
- src/ast.h and src/ast.cpp — backend-independent AST
- src/parser.h and src/parser.cpp — recursive descent and precedence climbing
- src/semantic.h and src/semantic.cpp — static name and type analysis
- src/codegen.h and src/codegen.cpp — typed LLVM IR generation and verification
- tests/ — lexer, parser, semantic and code generation regression tests
- docs/ — project design and milestone notes
