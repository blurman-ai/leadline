#!/usr/bin/env bash
# «Прогнать всё разом» (зеркалит CI): быстрый pre-commit гейт + тяжёлый pre-push гейт + clang-tidy.
# Источник истины — сами хуки scripts/hooks/*; этот скрипт лишь оркестрирует их и добавляет clang-tidy
# (warning-only). Разделение commit/push/CI и источники — DECISIONS 2026-06-23.
#
# Использование: scripts/check.sh   (из корня репо)
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
FAIL=0
note() { printf '\n=== %s ===\n' "$1"; }

scripts/hooks/pre-commit || FAIL=1
scripts/hooks/pre-push || FAIL=1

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
