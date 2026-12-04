#!/bin/sh
set -eu

toy=$1
dwarfdump=$2
shift 2
test_dir=$(mktemp -d)
trap 'rm -rf "$test_dir"' EXIT
mkdir "$test_dir/source files"
source_file="$test_dir/source files/locals.toy"

cat > "$source_file" <<'EOF'
function choose(n: float, enabled: bool) -> float:
    total: float = n
    let keep: bool = not enabled or n > 0
    for i: float = 0, i < 2:
        let n: float = i + total + 10
        total = if keep:
            n + 1
        else:
            n - 1
    return total + n

function accepts(enabled: bool) -> bool:
    let status: bool = enabled and choose(2, enabled) > 0
    return status
EOF

"$toy" --emit-obj -g -o "$test_dir/debug.o" "$source_file"
"$dwarfdump" --verify "$test_dir/debug.o"
"$dwarfdump" --debug-info --debug-line "$test_dir/debug.o" > "$test_dir/dwarf"
grep -Fq "$source_file" "$test_dir/dwarf"
for entry in DW_TAG_compile_unit DW_TAG_subprogram DW_TAG_formal_parameter \
             DW_TAG_variable DW_TAG_lexical_block DW_ATE_float DW_ATE_boolean; do
  grep -Fq "$entry" "$test_dir/dwarf"
done
for name in choose accepts n enabled total keep i status float bool; do
  grep -Fq "(\"$name\")" "$test_dir/dwarf"
done
awk '/^0x[[:xdigit:]]+[[:space:]]/ && ($2 == 7 || $2 == 9) && $3 > 0 {
       covered[$2] = 1
     }
     END { exit !(covered[7] && covered[9]) }' "$test_dir/dwarf"

cat > "$test_dir/driver.cpp" <<'EOF'
#include <cstdint>

extern "C" double toy_choose(double n, std::uint32_t enabled);
extern "C" std::uint32_t toy_accepts(std::uint32_t enabled);

int main() {
  return toy_choose(2, 2) != 27 || toy_choose(-2, 1) != 15 ||
         toy_accepts(2) != 1 || toy_accepts(0) != 0;
}
EOF
"$@" "$test_dir/driver.cpp" "$test_dir/debug.o" -o "$test_dir/driver"
"$test_dir/driver"

"$toy" --emit-obj -o "$test_dir/default.o" "$source_file"
"$dwarfdump" --debug-info "$test_dir/default.o" > "$test_dir/default-dwarf"
if grep -Fq 'DW_TAG_compile_unit' "$test_dir/default-dwarf"; then
  echo 'Expected DWARF only with -g' >&2
  exit 1
fi

"$toy" --emit-obj -g -o "$test_dir/stdin.o" < "$source_file"
"$dwarfdump" --verify "$test_dir/stdin.o"
"$dwarfdump" --debug-info "$test_dir/stdin.o" > "$test_dir/stdin-dwarf"
grep -Fq '("<stdin>")' "$test_dir/stdin-dwarf"

cp "$test_dir/debug.o" "$test_dir/before.o"
if printf 'function f() -> float:\n    return 2\nf()\n' |
  "$toy" --emit-obj -g -o "$test_dir/debug.o" > "$test_dir/output" 2> "$test_dir/error"; then
  echo 'Expected debug object mode to reject a top-level expression' >&2
  exit 1
else
  test "$?" -eq 1
fi
grep -Fq '<stdin>:3:1: error: top-level expressions are unavailable in object mode' "$test_dir/error"
cmp "$test_dir/before.o" "$test_dir/debug.o"

if "$toy" --run -g > "$test_dir/output" 2> "$test_dir/error"; then
  echo 'Expected -g outside object mode to be rejected' >&2
  exit 1
else
  test "$?" -eq 2
fi
grep -Fq 'toy --emit-obj [-g] -o output-file' "$test_dir/error"

echo 'All debug information tests passed.'
