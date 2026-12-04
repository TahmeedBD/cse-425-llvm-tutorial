# Chapter 3 — Semantic analysis and LLVM IR generation

Reference: [LLVM Kaleidoscope, Chapter 3 (LLVM 21.1)](https://releases.llvm.org/21.1.0/docs/tutorial/MyFirstLanguageFrontend/LangImpl03.html).

## Scope

The compiler implements the Chapter 2 language subset plus Boolean literals
and annotations. It validates the complete source program before generating
LLVM IR, verifies each function and then verifies the complete module. It
does not execute the resulting code.

## Language rules

- The type production now accepts `float` or `bool`; `true` and `false` are
  primary expressions. These four spellings are reserved.
- All numeric literals remain float in this milestone, even `3`. The lexer
  preserves their original spellings. Signed integers are not implemented.
- Each function retains explicit parameter types, a return type, and one
  explicit return statement. Top-level expressions remain a development aid.
- Function and parameter declarations must be unique within their respective
  scopes. Function names are visible throughout the source file. Parameters
  are visible only within their own function body. Calls require the exact
  declared arity and argument types; return expressions must match the
  declared type. No implicit Boolean conversion or truthiness is allowed.

| Operation | Operands | Result |
| --- | --- | --- |
| Unary `-` | float | float |
| `+`, `-`, `*`, `/` | float, float | float |
| `<`, `<=`, `>`, `>=` | float, float | bool |
| `==`, `!=` | float, float or bool, bool | bool |

Unparenthesized comparison chains remain syntax errors.

## Pipeline

```text
Source -> Lexer -> Parser -> AST -> SemanticAnalyzer -> CodeGenerator -> IR
```

The AST is LLVM-independent. Each expression has an explicit kind used for
dispatch. The semantic analyzer first records all function signatures, then
checks bodies and top-level expressions using function and parameter symbol
tables. A SemanticModel records expression types by AST node identity, so it
must be used with the same live AST and not after it is destroyed or modified.
Semantic errors stop compilation with source-located diagnostics.

The code generator owns an LLVMContext, Module and IRBuilder. It declares
all named LLVM functions before emitting their bodies, allowing recursion
and forward calls. Parameters are immutable SSA values in the current subset.
Function bodies contain an entry basic block ending in a typed ret instruction.
Standalone expressions lower to `__toy_expr.0`, `__toy_expr.1`, and so on;
the dot cannot occur in a source identifier, avoiding source-name collisions.
Each wrapper has no arguments and returns its inferred expression type.

The code generator verifies each function and the completed module. IR is
printed only after successful semantic analysis, generation and verification.
IRBuilder can fold constant expressions during construction; this is not
the Chapter 4 optimization pass pipeline.

## LLVM lowering

| Source feature | LLVM representation |
| --- | --- |
| float | double |
| bool | i1 |
| Numeric / Boolean literal | ConstantFP / ConstantInt |
| Unary negation | fneg |
| Arithmetic | fadd, fsub, fmul, fdiv |
| Float comparisons | fcmp olt, ole, ogt, oge, oeq, une |
| Boolean equality / inequality | icmp eq / ne |
| Function invocation | call |
| Explicit return | ret |

Float comparison uses ordered predicates for relational operators and ==
and unordered-or-not-equal for !=. With NaN operands, only != is true;
positive and negative zero compare equal. Arithmetic uses ordinary LLVM
floating-point operations without fast-math flags. Floating division by zero
does not trap in this subset. Full numerical semantics, including integers,
remain to be specified.

## Example

```text
function positive(x: float) -> bool:
    return x > 0

positive(-2)
```

The named function returns i1; the top-level expression is compiled into a
separate i1-returning function:

```llvm
define i1 @positive(double %x) {
entry:
  %cmptmp = fcmp ogt double %x, 0.000000e+00
  ret i1 %cmptmp
}

define i1 @__toy_expr.0() {
entry:
  %calltmp = call i1 @positive(double -2.000000e+00)
  ret i1 %calltmp
}
```

## Tutorial adaptations

Kaleidoscope's comparisons are represented as numeric results in the tutorial.
This language retains a distinct Boolean type. Semantic analysis is separate
from IR lowering rather than embedding LLVM code generation in AST nodes.
Function signatures are collected before body checking and lowering, replacing
the need for source-level forward declarations within a single file. External
declarations and native library calls are deliberately deferred; examples
that require extern will need an explicit adaptation when FFI is designed.

The existing token and AST inspection modes remain available. The default
driver emits the complete verified module; it is not an interactive REPL.
JIT execution and optimization passes are left to Chapter 4.

## Validation and build requirements

The reference toolchain is LLVM 21.1.8 in WSL; the full build requires LLVM
21.1 development headers and libraries. Make uses llvm-config; CMake uses
LLVM's exported package configuration. If LLVM's CMake package reports a
missing zstd::libzstd_shared target on Ubuntu, install libzstd-dev rather than
editing LLVM's installed CMake files. See README for build instructions.

Four regression suites cover lexer, parser, semantic analysis and code
generation. They exercise type rules, name resolution, calls, forward
references, recursion, LLVM instructions and comparison predicates, constant
folding and module verification. The generated textual IR can additionally
be checked with llvm-as and opt -passes=verify -disable-output.

These checks validate syntax, static semantics and LLVM IR structure;
runtime behavior is not established by IR verification alone.
