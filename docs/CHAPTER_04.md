# Chapter 4 — LLVM optimization and JIT execution

This chapter applies LLVM's optimizer and native just-in-time compilation to
the language's whole-file model, with typed functions and separate semantic
analysis. [LLVM Kaleidoscope Chapter 4](https://releases.llvm.org/21.1.0/docs/tutorial/MyFirstLanguageFrontend/LangImpl04.html)

## Run a program

```text
square(3)

function square(x: float) -> float:
    return x * x

function positive(x: float) -> bool:
    return x > 0

positive(-2)
```

Save this as `example.toy` and run `./toy --run example.toy`, or pipe the source
into `./toy --run`. Both forms print:

```text
9
false
```

The compiler checks all definitions and expressions before execution. It
evaluates standalone expressions in source order, and each can call any function declared
in the input. Every result occupies one line. Floats use up to 17 significant
digits and retain the sign of zero. Empty input and programs containing only
definitions finish with empty stdout. Source errors produce a diagnostic on
stderr and a nonzero exit status.

## Inspect the optimizer

```text
function repeated(x: float) -> float:
    return (x + 3) * (x + 3)
```

Save this definition as `repeated.toy`. `./toy repeated.toy` emits two `fadd`
instructions. `./toy --opt repeated.toy` emits one `fadd` whose result feeds
both operands of `fmul`. The pipeline uses the new LLVM pass manager with InstCombine,
Reassociate, GVN and SimplifyCFG, and verifies the resulting module. Ordinary
floating-point instructions retain the Chapter 3 rules for NaN, signed zero
and division by zero. The optimizer disables C library recognition so names
like `fabs` can refer to ordinary source functions.

## Native execution

`--run` creates a native LLVM ORC `LLJIT` instance for the input. The module
receives the JIT's target triple and data layout before optimization. Source
symbols receive internal compiler-chosen names in this execution module.
LLJIT takes ownership of the verified module and its context, then resolves
each generated expression entry point for execution. Float entry points return
native `double`. For Boolean entry points, a generated bridge extends LLVM
`i1` to a 32-bit integer before returning across the native calling convention.
Boolean functions continue to use `i1` inside the compiled program.

This batch design uses one module for all declarations and expressions in an
input. The tutorial's interactive prompt and host-function examples are
deferred alongside interactive input and `extern` syntax.

## Validation

Both `make test` and CTest run the four existing compiler suites and CLI
regressions for optimization, ordered execution, forward calls, typed output,
floating-point edge cases, and diagnostics. To verify the optimized IR
independently, assemble it and run LLVM's verifier:

```sh
./toy --opt repeated.toy > build/example.ll
llvm-as build/example.ll -o build/example.bc
opt -passes=verify -disable-output build/example.bc
```
