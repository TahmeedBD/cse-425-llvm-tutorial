# Chapter 7 — Local variables and assignment

This chapter uses the tutorial's stack-slot and SSA promotion approach for
mutable scalar locals. Indented statement blocks handle sequencing.
[LLVM Kaleidoscope Chapter 7](https://releases.llvm.org/21.1.0/docs/tutorial/MyFirstLanguageFrontend/LangImpl07.html)

## Run a program

```text
function fibonacci(n: float) -> float:
    previous: float = 0
    current: float = 1
    for i: float = 0, i < n:
        let next: float = previous + current
        previous = current
        current = next
    return previous

fibonacci(0)
fibonacci(1)
fibonacci(10)
```

Save this as `fibonacci.toy` and run `./toy --run fibonacci.toy`. The three
calls print `0`, `1`, and `55` on separate lines.

## Declaration and assignment

| Form | Effect |
| --- | --- |
| `name: type = expression` | Declare a mutable local. |
| `let name: type = expression` | Declare a read-only local. |
| `name = expression` | Update the nearest visible mutable local. |

The declaration requires an explicit `float` or `bool` type and an
initializer of that type. A read-only binding can be initialized with a
runtime expression. An assignment evaluates its right side once and stores a
value of the declared type. It is a statement. A full-line conditional can
supply the value in either form.

Declarations are local to a function or loop body and become visible after
their initializer. A declaration can shadow an outer name in a nested block.
The initializer sees the outer binding when there is one. An assignment
resolves to the innermost binding, and the enclosing binding becomes visible
again when the inner block ends. Duplicate declarations in the same scope
are errors.

Parameters are read-only and share the function body's scope. Each `for`
counter is read-only in its own scope. A local in the loop body can shadow
the counter or another outer binding. The loop condition and step use the
counter and enclosing scope. Body-local declarations are initialized each
time execution reaches them.

## LLVM lowering and verification

Each mutable local gets an `alloca` in the LLVM function's entry block. The
initializer and each later assignment emit a `store` where they execute.
Reads emit typed `load` instructions. Read-only bindings use SSA values
directly. The optimizer runs LLVM's `mem2reg` pass before the existing
scalar passes for both `--opt` and `--run`.

Inspect the plain IR, verify it with LLVM, and run the promotion pass on its
own to see the loop-carried Fibonacci values become PHI nodes.

```sh
./toy fibonacci.toy > build/fibonacci.ll
llvm-as build/fibonacci.ll -o build/fibonacci.bc
opt -passes=verify -disable-output build/fibonacci.bc
opt -passes=mem2reg -S build/fibonacci.bc -o build/fibonacci-ssa.ll
```

The regression suites cover both declaration forms, lexical shadowing,
type and mutability diagnostics, typed loads and stores, LLVM promotion,
and native execution of programs that update `float` and `bool` locals.
