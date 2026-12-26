#!/usr/bin/env bash
# Check that every test name in backticks in docs/SURFACE_RULES.md exists in tests/ or src/.
# Optional argument: path to a rules markdown file (defaults to docs/SURFACE_RULES.md).
set -euo pipefail

ROOT="$(git rev-parse --show-toplevel)"
RULES_FILE="${1:-$ROOT/docs/SURFACE_RULES.md}"

if [ ! -f "$RULES_FILE" ]; then
  echo "surface-rules: FAIL (missing $RULES_FILE)"
  exit 1
fi

mapfile -t NAMES < <(
  grep -oE '`[A-Za-z_][A-Za-z0-9_]*`' "$RULES_FILE" |
    tr -d '`' |
    awk '!seen[$0]++'
)

MISSING=0
for name in "${NAMES[@]}"; do
  if ! grep -rqw -- "$name" "$ROOT/tests" "$ROOT/src"; then
    echo "surface-rules: MISSING $name"
    MISSING=$((MISSING + 1))
  fi
done

if [ "$MISSING" -gt 0 ]; then
  echo "surface-rules: FAIL ($MISSING missing name(s) in $RULES_FILE)"
  exit 1
fi

echo "surface-rules: OK (${#NAMES[@]} names verified)"
