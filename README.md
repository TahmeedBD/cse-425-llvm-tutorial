# LLVM Kaleidoscope Tutorial

This project develops a reusable language implementation alongside the LLVM 21.1 Kaleidoscope tutorial. [LLVM tutorial](https://releases.llvm.org/21.1.0/docs/tutorial/MyFirstLanguageFrontend/index.html) · [Language design](docs/LANGUAGE_DESIGN.md)

Implementation notes for [Chapter 1](docs/CHAPTER_01.md), [Chapter 2](docs/CHAPTER_02.md), [Chapter 3](docs/CHAPTER_03.md), [Chapter 4](docs/CHAPTER_04.md), [Chapter 5](docs/CHAPTER_05.md), [Chapter 6](docs/CHAPTER_06.md), [Chapter 7](docs/CHAPTER_07.md), [Chapter 8](docs/CHAPTER_08.md), [Chapter 9](docs/CHAPTER_09.md) and [Chapter 10](docs/CHAPTER_10.md).

## Completed tutorial milestone

The compiler parses source, checks names and types, and emits verified LLVM IR.
It supports typed float and bool functions, explicit returns, arithmetic,
comparisons, short-circuit Boolean operators, conditional expressions, `for`
statements, and forward calls within a source file. Local declarations use
`x: float = 0` for a mutable binding and `let x: float = 0` for a read-only
binding. Assignments such as `x = x + 1` are statements.
Use the optimizer to inspect optimized LLVM IR, run standalone expressions
through LLVM's JIT, or emit a host-native object to link with a C or C++ driver.
Use `--emit-obj -g` to debug linked programs at the source level.

### Build and test

Use a C++17-capable compiler and LLVM 21.1 development libraries with the native
target and ORC JIT. The reference WSL toolchain is Clang/LLVM 21.1.8, GCC 15.2,
CMake, Ninja and clang-format. The CLI and object regression suites use a
POSIX shell. The debug suite also uses LLVM's `llvm-dwarfdump`.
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
./toy --emit-obj -o library.o library.toy
```

With no file argument, the driver reads standard input until EOF. Plain `toy`
prints verified LLVM IR, `--opt` prints verified optimized IR, and `--run`
optimizes and executes top-level expressions in source order. `--run` prints
one value per line, with Boolean results spelled `true` or `false`. Function
definitions are available to expressions throughout the input. The inspection
modes stop after parsing or tokenization. Source-located diagnostics go to
stderr and cause a nonzero exit status.

Object mode accepts function definitions and exports them with the `toy_`
prefix. The link interface uses C `double` for `float` and `uint32_t` for
`bool`. See the complete link-and-run example in the [Chapter 8 notes](docs/CHAPTER_08.md).

Add `-g` before `-o` to emit an unoptimized object with DWARF debug information.
Pass a named source file to make its lines available to the debugger. For a
GDB walkthrough, see the [Chapter 9 notes](docs/CHAPTER_09.md).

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
- src/debug_info.h and src/debug_info.cpp — compile units, locations and variable metadata
- src/optimizer.h and src/optimizer.cpp — LLVM optimization passes
- src/jit.h and src/jit.cpp — native execution through LLVM ORC
- src/native.h and src/native.cpp — target initialization and scalar ABI bridge
- src/object.h and src/object.cpp — native object emission
- tests/ — lexer, parser, semantic, code generation, CLI, object and DWARF regression tests
- docs/ — project design and milestone notes
