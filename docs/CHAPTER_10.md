# Chapter 10 — Conclusion

The compiler now covers the agreed tutorial scope from a hand-written lexer and
parser through LLVM IR, batch JIT execution, native object files, and source-level
debugging. Chapter 10 closes the tutorial with guidance on LLVM IR and future
language extensions. [LLVM Kaleidoscope Chapter 10](https://releases.llvm.org/21.1.0/docs/tutorial/MyFirstLanguageFrontend/LangImpl10.html)

## Language choices

Toy uses indentation, explicit function signatures and returns, and separate
`float` and `bool` types. Arithmetic, comparison, and Boolean operators have
fixed precedence. Boolean `and` and `or` short-circuit. Typed local
declarations are mutable by default, and `let` makes a binding immutable.
Standalone expressions run in a batch through ORC. Native object files expose
Toy functions to a C or C++ driver. The design roadmap covers future work such
as imports, aggregates, a standard runtime, and heap management.
[Language design](LANGUAGE_DESIGN.md)

## LLVM IR and target boundaries

- **Portability.** Scalar code generation describes values and control flow in
  LLVM IR. Native execution and object emission supply the host triple and
  data layout. For future aggregate features, LLVM's data layout provides type
  sizes and field offsets, and `getelementptr` computes addresses with that
  layout.
- **Semantic checks.** Toy's frontend checks names, types, scope, and
  mutability. LLVM's verifier checks the structure of the emitted IR.
- **Optimization.** LLVM promotes mutable stack slots to SSA and simplifies
  instructions and branches. Toy resolves its language-specific rules before
  lowering, including lexical scope and short-circuit behavior.
- **Runtime design.** The tutorial discusses managed stack frames as a possible
  direction for a garbage-collected language. Toy's current scalar bindings
  use SSA values or stack slots. Heap lifetime and runtime design are future
  milestones.

## Verify the completed compiler

Run `make test CXX=clang++` or use the CMake and CTest commands in the project
README. The suites cover the lexer, parser, semantic checks, LLVM lowering,
CLI and JIT, native linking, and DWARF. [Build instructions](../README.md#build-and-test)

Save the Fibonacci function and its C driver from the Chapter 9 walkthrough as
`fib.toy` and `driver.c`. The commands below use those inputs to verify the
same function through the JIT, the LLVM tools, and the native linker.
[Fibonacci sources](CHAPTER_09.md#compile-and-debug)

```sh
mkdir -p build
{
    cat fib.toy
    printf '\nfib(10)\n'
} | ./toy --run

./toy fib.toy > build/fib.ll
llvm-as build/fib.ll -o build/fib.bc
opt -passes=verify -disable-output build/fib.bc

./toy --opt fib.toy > build/fib-opt.ll
llvm-as build/fib-opt.ll -o build/fib-opt.bc
opt -passes=verify -disable-output build/fib-opt.bc

./toy --emit-obj -o build/fib.o fib.toy
clang driver.c build/fib.o -o build/fib
./build/fib

./toy --emit-obj -g -o build/fib-debug.o fib.toy
llvm-dwarfdump --verify build/fib-debug.o
clang -g driver.c build/fib-debug.o -o build/fib-debug
./build/fib-debug
```

The JIT and both linked executables print `55`. Open `build/fib-debug` in
GDB and break on `fib` to inspect the argument and the local Boolean binding.
