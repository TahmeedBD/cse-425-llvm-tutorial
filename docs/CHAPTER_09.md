# Chapter 9 — Source-level debugging

Pass `-g` to object mode before `-o` to emit DWARF 4. A debugger can set
breakpoints in Toy functions, step through source lines, and inspect parameters,
mutable locals, `let` bindings, and loop counters. This chapter uses the
existing native link workflow with a C or C++ driver. [LLVM Kaleidoscope Chapter 9](https://releases.llvm.org/21.1.0/docs/tutorial/MyFirstLanguageFrontend/LangImpl09.html)

## Compile and debug

Save the tutorial's Fibonacci example in Toy syntax as `fib.toy`.

```text
function fib(n: float) -> float:
    let base: bool = n < 3
    return if base:
        1
    else:
        fib(n - 1) + fib(n - 2)
```

Save this entry point as `driver.c`.

```c
#include <stdio.h>

double toy_fib(double n);

int main(void) {
    printf("%.0f\n", toy_fib(10));
    return 0;
}
```

```sh
mkdir -p build
./toy --emit-obj -g -o build/fib.o fib.toy
clang -g driver.c build/fib.o -o build/fib
./build/fib
llvm-dwarfdump --verify build/fib.o
gdb ./build/fib
```

The linked program prints `55`. At the GDB prompt, use the Toy name `fib` to
break inside the typed function body. `info args` shows `n = 10`. Step over the
initializer to inspect `base`, which is `false` on the first call.

```gdb
break fib
run
info args
next
print base
```

## Debug information and scope

The compiler uses LLVM's `DIBuilder` to create a compile unit for the input
and a typed subprogram for each Toy definition. The compile unit uses DWARF's
C language identifier for debugger compatibility. The line table uses the
lexer locations already carried by the AST. The DWARF type descriptions show
`float` as a 64-bit floating-point type and `bool` as a byte-sized Boolean.

Debug builds give inspectable bindings stack slots and describe those locations
with debug declarations. Lexical scopes track when a local comes into scope and
when a loop's counter and body bindings go out of scope. Both LLVM's IR
optimizer and target code generation optimizations are disabled in this mode.
Omit `-g` for the standard optimized object.

Use a named file to let the debugger open the source at its compilation path.
When reading from standard input, the compiler records `<stdin>`. The `-g`
option applies to native object emission. The executable gets its entry point
from the linked driver.
