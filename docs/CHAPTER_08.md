# Chapter 8 — Compiling to object code

Object mode runs the checked LLVM IR through the existing optimizer and emits
position-independent native code. The compiler uses the host triple and a
generic CPU to configure LLVM's `TargetMachine`, which supplies the data layout
and object writer. [LLVM Kaleidoscope Chapter 8](https://releases.llvm.org/21.1.0/docs/tutorial/MyFirstLanguageFrontend/LangImpl08.html)

## Link and run

Save these definitions as `library.toy`.

```text
function average(a: float, b: float) -> float:
    return (a + b) / 2

function accepts(value: float, enabled: bool) -> bool:
    return enabled and value > 0
```

Save the calling program as `driver.c`.

```c
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>

double toy_average(double a, double b);
uint32_t toy_accepts(double value, uint32_t enabled);

int main(void) {
    printf("%.1f\n", toy_average(3, 4));
    printf("%" PRIu32 "\n", toy_accepts(3, 2));
    printf("%" PRIu32 "\n", toy_accepts(3, 0));
    return 0;
}
```

```sh
mkdir -p build
./toy --emit-obj -o build/library.o library.toy
clang driver.c build/library.o -o build/driver
./build/driver
```

The driver prints `3.5`, `1`, and `0` on separate lines.

## Object mode and native calls

- The command requires `-o output-file`. Pass a source file or omit it to
  read definitions from standard input.
- The compiler diagnoses top-level expressions in object mode. Use
  `--run` when evaluating top-level expressions.
- Use the system toolchain to link the emitted object with a driver.
  In a C++ driver, declare the imported symbols with `extern "C"`.
- The compiler publishes the object after successful emission. It rejects
  an output path that identifies the input file. Use a new path or an existing
  regular file for the object.

Every function exports a `toy_`-prefixed C symbol. The bridge leaves
`float` values as `double`. It converts each `uint32_t` Boolean argument to
`bool` by testing for nonzero, and returns Boolean results as `uint32_t`
zero or one. Calls within the compiled source use the original typed
signatures.

Use `llvm-readobj --file-headers build/library.o` to inspect the host object
format and architecture. Use `llvm-nm --defined-only --extern-only
build/library.o` to inspect the public symbols. The automated regression
links generated objects with the configured C++ compiler and exercises
mixed signatures, nested control flow, mutable locals, and output errors.
