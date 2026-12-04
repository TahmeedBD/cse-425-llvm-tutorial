# Chapter 6 — Boolean operators

This chapter applies the tutorial's unary and binary parsing techniques to
the language's fixed operator set. Precedence climbing places `not`, `and`,
and `or` alongside the arithmetic and comparison operators. The compiler
defines their types, precedence, and evaluation rules. [LLVM Kaleidoscope Chapter 6](https://releases.llvm.org/21.1.0/docs/tutorial/MyFirstLanguageFrontend/LangImpl06.html)

## Types and evaluation

All three operators take `bool` operands and produce a `bool` result.
`not` inverts its operand. `and` and `or` evaluate their left operand first.
`and` returns `false` immediately when its left operand is `false`. `or`
returns `true` immediately when its left operand is `true`. In the other
cases, the right operand determines the result. Both operands are checked
statically in every case.

Precedence from tightest to loosest:

| Operators | Grouping |
| --- | --- |
| Calls and parentheses | Primary expressions |
| Unary `-` | Prefix |
| `*`, `/` | Left-associative |
| `+`, binary `-` | Left-associative |
| `<`, `<=`, `>`, `>=`, `==`, `!=` | Non-associative |
| `not` | Prefix |
| `and` | Left-associative |
| `or` | Left-associative |

`not a < b` means `not (a < b)`. Parenthesize a negation when using it
directly as a comparison operand, as in `a == (not b)`. Each spelling is a
reserved word. Names such as `notice` and `order` are ordinary identifiers.

## Run a program

This version of the tutorial's Mandelbrot escape-count calculation takes a
point and stops after 12 iterations or when the squared magnitude exceeds 4.

```text
function escape_steps(real: float, imag: float, cr: float, ci: float, steps: float) -> float:
    return if steps >= 12 or real * real + imag * imag > 4:
        steps
    else:
        escape_steps(
            real * real - imag * imag + cr,
            2 * real * imag + ci,
            cr, ci, steps + 1
        )

escape_steps(0, 0, 0, 0, 0)
escape_steps(0, 0, 2, 0, 0)
```

Save this as `escape.toy` and run `./toy --run escape.toy`. The two calls
print:

```text
12
2
```

## LLVM lowering and validation

`not` lowers to inversion of an LLVM `i1` value. `and` and `or` branch from
the left operand to either a right-operand block or the merge block. A Boolean
PHI selects the short-circuit constant or the right operand's result. Using
each operand's actual ending block lets this work for nested logical expressions.

`make test` and CTest cover tokenization, precedence, static diagnostics,
guarded right-operand IR, and native execution. To verify the emitted IR
with LLVM's standalone tools:

```sh
./toy escape.toy > build/escape.ll
llvm-as build/escape.ll -o build/escape.bc
opt -passes=verify -disable-output build/escape.bc
```
