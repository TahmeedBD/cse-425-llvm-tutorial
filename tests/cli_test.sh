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

echo 'All CLI tests passed.'
