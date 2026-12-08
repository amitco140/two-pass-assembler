#!/bin/sh

# Build the assembler, run every test case, and refresh tests/output.

set -u

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PROJECT_ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)

cd "$PROJECT_ROOT" || exit 1

VALID_CASES="tests/cases/valid"
INVALID_CASES="tests/cases/invalid"
VALID_OUTPUT="tests/output/valid"
INVALID_OUTPUT="tests/output/invalid"

printf 'Building assembler...\n'
if ! make; then
  printf 'Build failed.\n' >&2
  exit 1
fi

rm -rf "$VALID_OUTPUT" "$INVALID_OUTPUT"
mkdir -p "$VALID_OUTPUT" "$INVALID_OUTPUT"

passed=0
failed=0
valid_count=0
invalid_count=0

printf '\nRunning valid test cases...\n'
for source_file in "$VALID_CASES"/*.as; do
  if [ ! -f "$source_file" ]; then
    continue
  fi

  valid_count=$((valid_count + 1))
  file_name=${source_file##*/}
  output_source="$VALID_OUTPUT/$file_name"

  cp "$source_file" "$output_source"

  if ./assembler "$output_source"; then
    printf '[PASS] %s\n' "$file_name"
    passed=$((passed + 1))
  else
    printf '[FAIL] %s was rejected unexpectedly\n' "$file_name" >&2
    failed=$((failed + 1))
  fi

  rm -f "$output_source"
done

printf '\nRunning invalid test cases...\n'
for source_file in "$INVALID_CASES"/*.as; do
  if [ ! -f "$source_file" ]; then
    continue
  fi

  invalid_count=$((invalid_count + 1))
  file_name=${source_file##*/}
  test_name=${file_name%.as}
  diagnostic_file="$INVALID_OUTPUT/$test_name.txt"
  generated_base=${source_file%.as}

  if ./assembler "$source_file" >"$diagnostic_file" 2>&1; then
    printf '[FAIL] %s was accepted unexpectedly\n' "$file_name" >&2
    failed=$((failed + 1))
  else
    printf '[PASS] %s\n' "$file_name"
    passed=$((passed + 1))
  fi

  rm -f "$generated_base.am" "$generated_base.ob" \
    "$generated_base.ent" "$generated_base.ext"
done

if [ "$valid_count" -eq 0 ] || [ "$invalid_count" -eq 0 ]; then
  printf '\nTest discovery failed: both valid and invalid cases are required.\n' >&2
  exit 1
fi

printf '\nResult: %s passed, %s failed\n' "$passed" "$failed"
printf 'Outputs: %s and %s\n' "$VALID_OUTPUT" "$INVALID_OUTPUT"

if [ "$failed" -ne 0 ]; then
  exit 1
fi

exit 0
