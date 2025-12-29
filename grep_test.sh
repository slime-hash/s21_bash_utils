#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

S21_GREP="$SCRIPT_DIR/s21_grep"
SYS_GREP=(grep -E)

OUT_DIR="$SCRIPT_DIR/test_out"
mkdir -p "$OUT_DIR"

PASS=0
FAIL=0
TOTAL=0

run_test() {
  local name="$1"
  shift
  local args=("$@")

  local sys_out="$OUT_DIR/${name}_sys.out"
  local s21_out="$OUT_DIR/${name}_s21.out"

  "${SYS_GREP[@]}" "${args[@]}" >"$sys_out" 2>/dev/null || true
  "$S21_GREP" "${args[@]}" >"$s21_out" 2>/dev/null || true

  TOTAL=$((TOTAL + 1))

  if diff -u "$sys_out" "$s21_out" >/dev/null; then
    PASS=$((PASS + 1))
    printf "[%d] [PASS] %s\n" "$TOTAL" "$name"
  else
    FAIL=$((FAIL + 1))
    printf "[%d] [FAIL] %s\n" "$TOTAL" "$name"
  fi
}

build_flagsets_len_upto_4() {
  FLAGSETS=()

  for a in "${FLAGS[@]}"; do
    FLAGSETS+=("$a")
  done

  for a in "${FLAGS[@]}"; do
    for b in "${FLAGS[@]}"; do
      [[ "$a" == "$b" ]] && continue
      FLAGSETS+=("${a}${b}")
    done
  done

  for a in "${FLAGS[@]}"; do
    for b in "${FLAGS[@]}"; do
      [[ "$b" == "$a" ]] && continue
      for c in "${FLAGS[@]}"; do
        [[ "$c" == "$a" || "$c" == "$b" ]] && continue
        FLAGSETS+=("${a}${b}${c}")
      done
    done
  done

  for a in "${FLAGS[@]}"; do
    for b in "${FLAGS[@]}"; do
      [[ "$b" == "$a" ]] && continue
      for c in "${FLAGS[@]}"; do
        [[ "$c" == "$a" || "$c" == "$b" ]] && continue
        for d in "${FLAGS[@]}"; do
          [[ "$d" == "$a" || "$d" == "$b" || "$d" == "$c" ]] && continue
          FLAGSETS+=("${a}${b}${c}${d}")
        done
      done
    done
  done
}

if [[ ! -x "$S21_GREP" ]]; then
  echo "ERROR: s21_grep not found or not executable: $S21_GREP"
  exit 1
fi

PERM_FILES=(
  "$SCRIPT_DIR/data1.txt"
  "$SCRIPT_DIR/data2.txt"
)

PATTERNS_FILE="$SCRIPT_DIR/patterns.txt"

for f in "${PERM_FILES[@]}"; do
  if [[ ! -f "$f" ]]; then
    echo "ERROR: missing test file: $f"
    exit 1
  fi
done

if [[ ! -f "$PATTERNS_FILE" ]]; then
  echo "ERROR: missing patterns file: $PATTERNS_FILE"
  exit 1
fi

FLAGS=(i v c l n h s o)

FLAGSETS=()
build_flagsets_len_upto_4

echo "=== S21_GREP INTEGRATION TESTS ==="
echo "Binary: $S21_GREP"
echo "SYS   : ${SYS_GREP[*]}"
echo "Alt files: $(basename "${PERM_FILES[0]}"), $(basename "${PERM_FILES[1]}")"
echo "Perm flag sets (len 1..4): ${#FLAGSETS[@]}"
echo

run_test "base_aba_$(basename "${PERM_FILES[0]}")" "aba" "${PERM_FILES[0]}"
run_test "base_aba_$(basename "${PERM_FILES[1]}")" "aba" "${PERM_FILES[1]}"
run_test "base_aba_two_files" "aba" "${PERM_FILES[0]}" "${PERM_FILES[1]}"

run_test "e_Hello_$(basename "${PERM_FILES[0]}")" -e "Hello" "${PERM_FILES[0]}"
run_test "e_foo_$(basename "${PERM_FILES[1]}")" -e "foo[0-9]+bar" "${PERM_FILES[1]}"

run_test "o_aba_$(basename "${PERM_FILES[0]}")" -o "aba" "${PERM_FILES[0]}"
run_test "o_n_aba_two_files" -o -n "aba" "${PERM_FILES[0]}" "${PERM_FILES[1]}"
run_test "h_n_aba_two_files" -h -n "aba" "${PERM_FILES[0]}" "${PERM_FILES[1]}"

total_flags=${#FLAGSETS[@]}
for ((idx = 0; idx < total_flags; idx++)); do
  fs="${FLAGSETS[$idx]}"
  f="${PERM_FILES[$((idx % 2))]}"
  short_name="$(basename "$f")"
  run_test "flags_${fs}_${short_name}" "-$fs" "aba" "$f"
done

echo
echo "=== RESULT ==="
echo "TOTAL=$TOTAL PASS=$PASS FAIL=$FAIL"

if [[ $FAIL -eq 0 ]]; then
  rm -rf "$OUT_DIR"
  exit 0
else
  echo "Diff outputs kept in: $OUT_DIR"
  exit 1
fi
