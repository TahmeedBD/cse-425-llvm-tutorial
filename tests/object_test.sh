#!/bin/sh
set -eu

toy=$1
shift
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT

cat > "$test_dir/library.toy" <<'EOF'
function average(a: float, b: float) -> float:
    return (a + b) / 2

function toy_average(a: float, b: float) -> float:
    return average(a, b) + 1

function accepts(value: float, enabled: bool, inverted: bool) -> bool:
    return enabled and value > 0 or inverted

function choose(flag: bool, value: float) -> float:
    return if accepts(value, flag, false):
        value
    else:
        -1

function fibonacci(n: float) -> float:
    previous: float = 0
    current: float = 1
    for i: float = 0, i < n:
        let next: float = previous + current
        previous = current
        current = next
    return previous

function main() -> float:
    return fibonacci(10)

function fabs(x: float) -> float:
    return x - 1
EOF

"$toy" --emit-obj -o "$test_dir/library.o" "$test_dir/library.toy" > "$test_dir/output"
test -s "$test_dir/library.o"
test ! -s "$test_dir/output"

cat > "$test_dir/driver.cpp" <<'EOF'
#include <cstdint>
#include <cstdio>

extern "C" {
double toy_average(double, double);
double toy_toy_average(double, double);
std::uint32_t toy_accepts(double, std::uint32_t, std::uint32_t);
double toy_choose(std::uint32_t, double);
double toy_fibonacci(double);
double toy_main();
double toy_fabs(double);
}

int main() {
  if (toy_average(3, 4) != 3.5 || toy_toy_average(3, 4) != 4.5 ||
      toy_accepts(3, 0, 0) != 0 || toy_accepts(3, 2, 0) != 1 ||
      toy_accepts(-3, 2, 0) != 0 || toy_accepts(-3, 0, UINT32_MAX) != 1 ||
      toy_choose(0, 3) != -1 || toy_choose(2, 3) != 3 ||
      toy_fibonacci(0) != 0 || toy_fibonacci(10) != 55 ||
      toy_main() != 55 || toy_fabs(-2) != -3) {
    std::fputs("unexpected native result from generated object\n", stderr);
    return 1;
  }
}
EOF
"$@" "$test_dir/driver.cpp" "$test_dir/library.o" -o "$test_dir/driver"
"$test_dir/driver"

cat > "$test_dir/extra.toy" <<'EOF'
function extra() -> float:
    return 8
EOF
"$toy" --emit-obj -o "$test_dir/library.o" < "$test_dir/library.toy"
"$toy" --emit-obj -o "$test_dir/extra.o" < "$test_dir/extra.toy"
test -s "$test_dir/extra.o"
"$@" "$test_dir/driver.cpp" "$test_dir/library.o" "$test_dir/extra.o" -o "$test_dir/driver"
"$test_dir/driver"

if "$toy" --emit-obj "$test_dir/library.toy" > "$test_dir/output" 2> "$test_dir/error"; then
  echo 'Expected an output path usage error' >&2
  exit 1
else
  test "$?" -eq 2
fi
grep -Fq 'toy --emit-obj [-g] -o output-file' "$test_dir/error"

cp "$test_dir/library.o" "$test_dir/before.o"
if printf 'function f() -> float:\n    return 2\nf()\n' |
  "$toy" --emit-obj -o "$test_dir/library.o" > "$test_dir/output" 2> "$test_dir/error"; then
  echo 'Expected object mode to reject a top-level expression' >&2
  exit 1
else
  test "$?" -eq 1
fi
grep -Fq '<stdin>:3:1: error: top-level expressions are unavailable in object mode' "$test_dir/error"
cmp "$test_dir/before.o" "$test_dir/library.o"

if printf 'function f() -> float:\n    return true\n' |
  "$toy" --emit-obj -o "$test_dir/invalid.o" > "$test_dir/output" 2> "$test_dir/error"; then
  echo 'Expected a semantic diagnostic' >&2
  exit 1
else
  test "$?" -eq 1
fi
grep -Fq '<stdin>:2:12: error: return type mismatch' "$test_dir/error"
test ! -e "$test_dir/invalid.o"

if "$toy" --emit-obj -o "$test_dir/missing/object.o" "$test_dir/library.toy" 2> "$test_dir/error"; then
  echo 'Expected an object write error' >&2
  exit 1
else
  test "$?" -eq 1
fi
grep -Fq "cannot write object file '$test_dir/missing/object.o'" "$test_dir/error"

cp "$test_dir/library.toy" "$test_dir/before.toy"
if "$toy" --emit-obj -o "$test_dir/library.toy" "$test_dir/library.toy" 2> "$test_dir/error"; then
  echo 'Expected the compiler to reject overwriting its source' >&2
  exit 1
else
  test "$?" -eq 1
fi
grep -Fq 'object output would replace the source file' "$test_dir/error"
cmp "$test_dir/before.toy" "$test_dir/library.toy"

echo 'All object emission tests passed.'
