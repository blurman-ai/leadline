#!/usr/bin/env bash
# Локальный гейт перед коммитом: format-check + cppcheck + lizard + build + test.
# Зеркалит CI (.github/workflows/ci.yml). clang-tidy здесь warning-only (как в CI).
#
# Использование: scripts/check.sh   (из корня репо)
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
BUILD="$ROOT/build/debug"
FAIL=0

note() { printf '\n=== %s ===\n' "$1"; }

note "clang-format (--dry-run --Werror)"
if find src tests -type f \( -name '*.h' -o -name '*.cpp' \) -print0 \
     | xargs -0 clang-format --dry-run --Werror --style=file; then
  echo "format: OK"
else
  echo "format: FAIL (запусти: scripts/format.sh или clang-format -i)"; FAIL=1
fi

note "cppcheck (warning, performance, portability)"
if cppcheck --enable=warning,performance,portability --inline-suppr \
     --error-exitcode=1 --suppress=missingIncludeSystem --quiet -I src src/; then
  echo "cppcheck: OK"
else
  echo "cppcheck: FAIL"; FAIL=1
fi

note "lizard (CCN<=15, nloc<=30, args<=5) on src/"
LIZ="$(lizard --CCN 15 -T nloc=30 --arguments 5 --warnings_only src/ 2>&1)"
echo "$LIZ"
if echo "$LIZ" | grep -qE "warning:|!!!"; then
  echo "lizard: FAIL (функции выше порогов)"; FAIL=1
else
  echo "lizard: OK"
fi

note "build (Debug) + ctest"
if cmake -B "$BUILD" -S "$ROOT" -G Ninja -DCMAKE_BUILD_TYPE=Debug >/dev/null \
     && cmake --build "$BUILD" >/dev/null; then
  echo "build: OK"
  # ctest --test-dir требует CMake 3.20+; на Astra (3.18) запускаем из каталога сборки.
  if ( cd "$BUILD" && ctest --output-on-failure ); then
    echo "ctest: OK"
  else
    echo "ctest: FAIL"; FAIL=1
  fi
else
  echo "build: FAIL"; FAIL=1
fi

note "clang-tidy (warning-only, не гейт)"
if [ -f "$BUILD/compile_commands.json" ]; then
  clang-tidy -p "$BUILD" $(find src -name '*.cpp') 2>/dev/null \
    | grep -E "warning:|error:" || echo "clang-tidy: clean"
else
  echo "clang-tidy: пропущено (нет compile_commands.json)"
fi

note "ИТОГ"
if [ "$FAIL" -eq 0 ]; then echo "ВСЕ ГЕЙТЫ ЗЕЛЁНЫЕ"; else echo "ЕСТЬ ПАДЕНИЯ — см. выше"; fi
exit "$FAIL"
