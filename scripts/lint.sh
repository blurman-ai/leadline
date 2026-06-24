#!/usr/bin/env bash
# Быстрые линтеры: clang-format + cppcheck + lizard. Зеркалит CI (.github/workflows/ci.yml).
#   scripts/lint.sh <файлы...>  — проверить ТОЛЬКО эти файлы (pre-commit hook: scope к staged, чтобы не
#                                 падать на чужом WIP — канон git-hooks, DECISIONS 2026-06-24).
#   scripts/lint.sh             — без аргументов: всё дерево src/+tests (полный прогон для check.sh / вручную).
set -uo pipefail

cd "$(git rev-parse --show-toplevel)"
FAIL=0
note() { printf '\n=== %s ===\n' "$1"; }

if [ "$#" -gt 0 ]; then
  FILES=("$@")
else
  mapfile -t FILES < <(find src tests -type f \( -name '*.h' -o -name '*.cpp' \))
fi

# Подмножества: FMT — все C++ (src+tests) для clang-format; SRC_CXX — только src/ для cppcheck/lizard
# (как в CI: бюджет сложности и статанализ считаются по src/, tests/ исключены).
FMT=()
SRC_CXX=()
for f in "${FILES[@]}"; do
  case "$f" in
  src/*.cpp | src/*.h)
    SRC_CXX+=("$f")
    FMT+=("$f")
    ;;
  tests/*.cpp | tests/*.h) FMT+=("$f") ;;
  esac
done

note "clang-format (--dry-run --Werror)"
if [ "${#FMT[@]}" -gt 0 ]; then
  if clang-format --dry-run --Werror --style=file "${FMT[@]}"; then
    echo "format: OK"
  else
    echo "format: FAIL (scripts/format.sh или clang-format -i)"
    FAIL=1
  fi
else
  echo "format: нет C++ файлов в наборе"
fi

note "cppcheck (warning, performance, portability)"
if [ "${#SRC_CXX[@]}" -gt 0 ]; then
  # --language=c++: при per-file прогоне cppcheck иначе детектит .h как C ("invalid C code" на point.h).
  # CI гоняет по каталогу src/ и язык выводит сам; здесь форсируем явно (поведение то же — C++ анализ).
  # negativeContainerIndex@thalweg.cpp — ложная сработка cppcheck 1.86 (Astra-репо не даёт 2.x): `if (t<0)
  # return` гардит индексацию, на CI cppcheck 2.x её нет. Снять, когда локальный cppcheck дорастёт до CI.
  if cppcheck --enable=warning,performance,portability --inline-suppr --language=c++ \
    --error-exitcode=1 --suppress=missingIncludeSystem \
    --suppress=negativeContainerIndex:src/geomorph/thalweg.cpp --quiet -I src "${SRC_CXX[@]}"; then
    echo "cppcheck: OK"
  else
    echo "cppcheck: FAIL"
    FAIL=1
  fi
else
  echo "cppcheck: нет src/ файлов в наборе"
fi

note "lizard (CCN<=15, nloc<=30, args<=5)"
if [ "${#SRC_CXX[@]}" -gt 0 ]; then
  LIZ="$(lizard --CCN 15 -T nloc=30 --arguments 5 --warnings_only "${SRC_CXX[@]}" 2>&1)"
  echo "$LIZ"
  if echo "$LIZ" | grep -qE "warning:|!!!"; then
    echo "lizard: FAIL (функции выше порогов)"
    FAIL=1
  else
    echo "lizard: OK"
  fi
else
  echo "lizard: нет src/ файлов в наборе"
fi

exit "$FAIL"
