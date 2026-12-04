# LLVM Kaleidoscope Tutorial

This project follows the [LLVM Kaleidoscope tutorial](https://llvm.org/docs/tutorial/MyFirstLanguageFrontend/index.html) while developing a reusable language implementation. See the [language design specification](docs/LANGUAGE_DESIGN.md), [Chapter 1 implementation notes](docs/CHAPTER_01.md) and [Chapter 2 implementation notes](docs/CHAPTER_02.md).

## Current milestone: Chapter 2 — Parser and AST

The executable parses source into an abstract syntax tree (AST) and prints it.
It supports double-precision numeric expressions, typed function signatures,
explicit returns, calls and significant indentation. It does not yet resolve
names, check expression types, evaluate code or generate LLVM IR.

### Build and test

The intended WSL toolchain uses Clang/LLVM 21, CMake, Ninja and clang-format.
Chapters 1 and 2 require only C++17 and a standard library supporting
floating-point std::from_chars.

```sh
make CXX=clang++
make test CXX=clang++
```

Or use CMake in a separate build directory:

```sh
cmake -S . -B build/cmake -G Ninja
cmake --build build/cmake
ctest --test-dir build/cmake --output-on-failure
```

### Run

```sh
printf 'function square(x: float) -> float:\n    return x * x\nsquare(3)\n' | ./toy
./toy path/to/source
./toy --tokens path/to/source
```

Without a file argument, the driver reads standard input until EOF. The
default mode prints the AST; the --tokens option prints token kinds, lexemes
and source positions instead. Diagnostics include source locations and cause
a nonzero exit status. Standalone expressions are accepted for tutorial
experimentation, but the driver is not yet an interactive REPL.

### Formatting

```sh
make format
```

The existing .clang-format defines LLVM style, two-space C++ indentation and
an 80-column limit. The source language uses four-space block indentation.

### Subsequent chapters

The Makefile retains llvm-ch3 and llvm-ch4 targets for later LLVM linking.
CMake can enable LLVM libraries with -DTOY_WITH_LLVM=ON when needed. Those
targets are not needed for the current chapter.

## Structure

- toy.cpp — command-line driver
- src/lexer.h and src/lexer.cpp — token data and lexical analysis
- src/ast.h and src/ast.cpp — backend-independent AST and tree printing
- src/parser.h and src/parser.cpp — recursive descent and precedence climbing
- tests/ — lexer and parser regression tests
- docs/ — project design and milestone notes
