#!/bin/sh
set -eu

toy=$1
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT

cat > "$test_dir/run.toy" <<'EOF'
later(3)
function same(x: bool, y: bool) -> bool:
    return x == y
same(true, false)
function later(x: float) -> float:
    return (x + 3) * (x + 3)
same(true, true)
function divide(x: float, y: float) -> float:
    return x / y
function unequal(x: float, y: float) -> bool:
    return x != y
function less(x: float, y: float) -> bool:
    return x < y
function fabs(x: float) -> float:
    return x - 1
unequal(divide(0, 0), 0)
less(divide(0, 0), 1)
divide(1, 0)
divide(0, -1)
same(unequal(0, -0), false)
fabs(-2)
EOF
cat > "$test_dir/expected" <<'EOF'
36
false
true
true
false
inf
-0
true
-3
EOF

"$toy" --run "$test_dir/run.toy" > "$test_dir/actual"
diff -u "$test_dir/expected" "$test_dir/actual"
"$toy" --run < "$test_dir/run.toy" > "$test_dir/actual"
diff -u "$test_dir/expected" "$test_dir/actual"

cat > "$test_dir/opt.toy" <<'EOF'
function repeated(x: float) -> float:
    return (x + 3) * (x + 3)
EOF
"$toy" "$test_dir/opt.toy" > "$test_dir/plain.ll"
"$toy" --opt "$test_dir/opt.toy" > "$test_dir/optimized.ll"
test "$(grep -c 'fadd double' "$test_dir/plain.ll")" -eq 2
test "$(grep -c 'fadd double' "$test_dir/optimized.ll")" -eq 1
"$toy" --run "$test_dir/opt.toy" > "$test_dir/actual"
test ! -s "$test_dir/actual"
"$toy" --run </dev/null > "$test_dir/actual"
test ! -s "$test_dir/actual"

if printf '1\nmissing(2)\n' | "$toy" --run > "$test_dir/actual" 2> "$test_dir/error"; then
  echo 'Expected a semantic error before executing any expressions' >&2
  exit 1
else
  test "$?" -eq 1
fi
test ! -s "$test_dir/actual"
grep -Fq "<stdin>:2:1: error: unknown function 'missing'" "$test_dir/error"

if "$toy" --run --opt > "$test_dir/actual" 2> "$test_dir/error"; then
  echo 'Expected conflicting output modes to fail' >&2
  exit 1
else
  test "$?" -eq 2
fi
test ! -s "$test_dir/actual"
grep -Fq 'usage: toy' "$test_dir/error"

"$toy" --ast "$test_dir/run.toy" > "$test_dir/actual"
grep -Fxq 'Function later' "$test_dir/actual"
"$toy" --tokens "$test_dir/run.toy" > "$test_dir/actual"
grep -Fq 'FUNCTION "function"' "$test_dir/actual"

cat > "$test_dir/control.toy" <<'EOF'
fib(8)
function fib(n: float) -> float:
    return if n < 2:
        n
    else:
        fib(n - 1) + fib(n - 2)
function repeat(n: float) -> float:
    for n: float = n, n > 0, -1:
        for i: float = 0, i < n:
            if i == 0:
                fib(i)
            else:
                n
    return n
repeat(4)
repeat(0)
if repeat(-1) < 0:
    if fib(2) == 1:
        true
    else:
        false
else:
    false
EOF
printf '21\n4\n0\ntrue\n' > "$test_dir/expected"
"$toy" --run "$test_dir/control.toy" > "$test_dir/actual"
diff -u "$test_dir/expected" "$test_dir/actual"
"$toy" --run < "$test_dir/control.toy" > "$test_dir/actual"
diff -u "$test_dir/expected" "$test_dir/actual"

if printf '1\nif 0:\n    2\nelse:\n    3\n' |
  "$toy" --run > "$test_dir/actual" 2> "$test_dir/error"; then
  echo 'Expected a Boolean condition error before execution' >&2
  exit 1
else
  test "$?" -eq 1
fi
test ! -s "$test_dir/actual"
grep -Fq '<stdin>:2:4: error: if condition must be bool' "$test_dir/error"

cat > "$test_dir/logical.toy" <<'EOF'
function eligible(age: float, score: float, waived: bool) -> bool:
    return age >= 18 and score >= 75 or waived
eligible(20, 80, false)
eligible(16, 80, false)
eligible(16, 30, true)
not 2 < 3
not 3 < 2 and true
true or false and false
if eligible(20, 70, false) or not false:
    true
else:
    false
EOF
printf 'true\nfalse\ntrue\nfalse\ntrue\ntrue\ntrue\n' > "$test_dir/expected"
"$toy" --run "$test_dir/logical.toy" > "$test_dir/actual"
diff -u "$test_dir/expected" "$test_dir/actual"

if printf 'true\nfalse and 1\n' |
  "$toy" --run > "$test_dir/actual" 2> "$test_dir/error"; then
  echo 'Expected both operands to be type-checked before execution' >&2
  exit 1
else
  test "$?" -eq 1
fi
test ! -s "$test_dir/actual"
grep -Fq "<stdin>:2:7: error: operator 'and' requires two bool operands" "$test_dir/error"

echo 'All CLI tests passed.'
