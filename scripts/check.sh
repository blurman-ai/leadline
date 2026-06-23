#!/usr/bin/env bash
# «Прогнать всё разом» (зеркалит CI): ПОЛНЫЙ линт всего дерева + тяжёлый build/test + clang-tidy.
# Источник истины линтеров — scripts/lint.sh; этот скрипт лишь гонит его по всему дереву (без аргументов)
# и добавляет build/test (pre-push hook) + clang-tidy. Разделение commit/push/CI и scope-к-staged —
# DECISIONS 2026-06-23/24. CI остаётся авторитетным инвариантом.
#
# Использование: scripts/check.sh   (из корня репо)
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
FAIL=0
note() { printf '\n=== %s ===\n' "$1"; }

scripts/lint.sh || FAIL=1        # format + cppcheck + lizard по ВСЕМУ дереву
scripts/hooks/pre-push || FAIL=1 # build Debug + ctest

note "clang-tidy (warning-only, не гейт)"
BUILD="$ROOT/build/debug"
if [ -f "$BUILD/compile_commands.json" ]; then
  clang-tidy -p "$BUILD" $(find src -name '*.cpp') 2>/dev/null \
    | grep -E "warning:|error:" || echo "clang-tidy: clean"
else
  echo "clang-tidy: пропущено (нет compile_commands.json)"
fi

note "ИТОГ"
if [ "$FAIL" -eq 0 ]; then echo "ВСЕ ГЕЙТЫ ЗЕЛЁНЫЕ"; else echo "ЕСТЬ ПАДЕНИЯ — см. выше"; fi
exit "$FAIL"
