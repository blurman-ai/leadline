#!/usr/bin/env bash
# Check that every backticked test/check name in docs/SURFACE_RULES.md is backed by a test.
# - Test names must appear as LL_TEST(name) in tests/ or as a word in CMakeLists.txt.
# - Product checks (dangling_interior_ends, isobath_on_land) must be asserted via CHECK in tests/.
# Usage: scripts/check_surface_rules.sh [--staged] [--root <dir>] [rules-file]
set -euo pipefail

ROOT="$(git rev-parse --show-toplevel)"
STAGED=0
RULES_FILE=""

while [ "$#" -gt 0 ]; do
  case "$1" in
  --staged) STAGED=1 ;;
  --root) ROOT="$2"; shift ;;
  *) RULES_FILE="$1" ;;
  esac
  shift
done

read_rules() {
  if [ -n "$RULES_FILE" ]; then
    [ -f "$RULES_FILE" ] || {
      echo "surface-rules: FAIL (missing $RULES_FILE)" >&2
      return 1
    }
    cat "$RULES_FILE"
  elif [ "$STAGED" -eq 1 ]; then
    git -C "$ROOT" show :docs/SURFACE_RULES.md
  else
    [ -f "$ROOT/docs/SURFACE_RULES.md" ] || {
      echo "surface-rules: FAIL (missing $ROOT/docs/SURFACE_RULES.md)" >&2
      return 1
    }
    cat "$ROOT/docs/SURFACE_RULES.md"
  fi
}

is_product_check() {
  case "$1" in
  dangling_interior_ends | isobath_on_land) return 0 ;;
  *) return 1 ;;
  esac
}

TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT

strip_comments() {
  python3 -c '
import re, sys
pat = r"(\"(?:\\.|[^\"\\])*\")|#[^\n]*" if sys.argv[1] == "cmake" else r"(\"(?:\\.|[^\"\\])*\")|//[^\n]*|/\*[\s\S]*?\*/"
sys.stdout.write(re.sub(pat, lambda m: m.group(1) or " ", sys.stdin.read()))
' "$1"
}

if [ "$STAGED" -eq 1 ]; then
  git -C "$ROOT" ls-files --cached -- 'tests/*.cpp' | while IFS= read -r f; do
    git -C "$ROOT" show ":$f"
    printf '\n'
  done | strip_comments cpp >"$TMP/tests.cpp"
  git -C "$ROOT" show :CMakeLists.txt | strip_comments cmake >"$TMP/CMakeLists.txt"
else
  find "$ROOT/tests" -type f -name '*.cpp' | sort | while IFS= read -r f; do
    cat "$f"
    printf '\n'
  done | strip_comments cpp >"$TMP/tests.cpp"
  strip_comments cmake <"$ROOT/CMakeLists.txt" >"$TMP/CMakeLists.txt"
fi

check_name() {
  local name="$1"
  if is_product_check "$name"; then
    grep -qE "CHECK.*\b${name}\b" "$TMP/tests.cpp"
  else
    grep -qF "LL_TEST(${name})" "$TMP/tests.cpp" ||
      grep -qw -- "$name" "$TMP/CMakeLists.txt"
  fi
}

CONTENT="$(read_rules)"
mapfile -t NAMES < <(
  printf '%s\n' "$CONTENT" |
    grep -oE '`[A-Za-z_][A-Za-z0-9_]*`' |
    tr -d '`' |
    awk '!seen[$0]++'
)

MISSING=0
for name in "${NAMES[@]}"; do
  if ! check_name "$name"; then
    if is_product_check "$name"; then
      echo "surface-rules: MISSING CHECK assertion for product check '$name' in tests/"
    else
      echo "surface-rules: MISSING LL_TEST($name) in tests/ (or test in CMakeLists.txt)"
    fi
    MISSING=$((MISSING + 1))
  fi
done

if [ "$MISSING" -gt 0 ]; then
  echo "surface-rules: FAIL ($MISSING missing name(s))"
  exit 1
fi

MODE="worktree"
[ "$STAGED" -eq 1 ] && MODE="staged"
echo "surface-rules: OK (${#NAMES[@]} names verified, $MODE)"
