# Chapter 5 — Control flow

This chapter adds typed conditional expressions and loops. It uses LLVM's
branch and PHI instructions for the language's indentation-sensitive syntax
and explicit returns. [LLVM Kaleidoscope Chapter 5](https://releases.llvm.org/21.1.0/docs/tutorial/MyFirstLanguageFrontend/LangImpl05.html)

## Run a program

```text
function fib(n: float) -> float:
    return if n < 2:
        n
    else:
        fib(n - 1) + fib(n - 2)

function countdown(start: float) -> float:
    for i: float = start, i > 0, -1:
        fib(i)
    return start

fib(8)
countdown(3)
```

Save this as `control.toy` and run `./toy --run control.toy`. The top-level
calls print:

```text
21
3
```

## Conditional expressions

`if` requires a `bool` condition. Both branches contain one value expression,
and their types must match. The condition is evaluated once and only the
selected branch runs. Either branch can contain another indented `if`.

A block conditional occupies an entire expression line. It can appear as a
standalone expression, a return value, a branch value, or a loop-body
expression. `else` aligns with the line that opens the conditional, including
in `return if`. The parser uses the existing four-space indentation rules.

## Loop statements

A loop header declares its counter, initializer, condition and optional step.
For example, `for i: float = 0, i < n:` uses an implicit step of `1.0`. The
initializer runs once in the surrounding scope. The read-only counter is in
scope for the condition, body and step. A nested counter can shadow an outer
binding, which becomes visible again after the loop.

Before each iteration, the `bool` condition is evaluated using the current
counter. If true, the body executes in order, then the `float` step is evaluated
and added to the counter. An initially false condition skips the body and step.
Loop bodies contain expressions and nested loops. Expression results in a
loop body are discarded, and the enclosing function supplies its result with
its own final `return`.

## LLVM lowering

A conditional branches on an `i1` into two blocks. The selected value flows
through a typed PHI in the merge block. A loop header has a `double` PHI with
incoming values from the initializer and the back edge. The header tests the
condition before transferring control to the body. For nested control flow,
the incoming PHI blocks use the actual block where each path finishes.

The compiler verifies generated functions and modules. `--opt` applies the
Chapter 4 passes and verifies the result, and `--run` uses the same passes
before native execution.

## Validation

`make test` and CTest cover the new keywords, nested layout and AST shape,
type errors, counter scoping, verified branching and PHI nodes, and native
execution with recursive calls and nested loops. To inspect the generated
blocks and verify the IR independently:

```sh
./toy control.toy > build/control.ll
llvm-as build/control.ll -o build/control.bc
opt -passes=verify -disable-output build/control.bc
```
