#!/usr/bin/env bash
# Control cases for scripts/check_surface_rules.sh. Run: scripts/test-surface-rules-check.sh
set -uo pipefail
cd "$(dirname "$0")/.."
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
FAIL=0

# want (0 passes, 1 is refused), rules text, file, planted text
expect() {
  local d="$TMP/case"
  rm -rf "$d" && mkdir -p "$d/tests"
  : >"$d/CMakeLists.txt" && : >"$d/tests/t.cpp"
  printf '%b\n' "$2" >"$d/RULES.md"
  printf '%b\n' "$4" >"$d/$3"
  ./scripts/check_surface_rules.sh --root "$d" "$d/RULES.md" >/dev/null
  if [ "$?" -ne "$1" ]; then
    echo "surface-rules control: FAIL (wanted $1 for: $4 in $3)"
    FAIL=1
  fi
}

expect 1 '`ghost_test`' tests/t.cpp '// LL_TEST(ghost_test)'
expect 1 '`ghost_test`' CMakeLists.txt '# ghost_test'
expect 1 '`ghost_test`' tests/SCENES.md 'LL_TEST(ghost_test)'
expect 1 '`dangling_interior_ends`' tests/t.cpp '// CHECK(dangling_interior_ends == 0);'
expect 1 '`ghost_test`' tests/t.cpp '/* LL_TEST(ghost_test) */'
expect 0 '`real_test`' tests/t.cpp 'LL_TEST(real_test) {}'
[ "$FAIL" -eq 0 ] && echo "surface-rules control: OK"
exit "$FAIL"
