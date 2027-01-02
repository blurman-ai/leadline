#!/usr/bin/env bash
# Fast linters: clang-format + cppcheck + lizard. Mirrors CI (.github/workflows/ci.yml).
#   scripts/lint.sh <files...>  — check ONLY these files (pre-commit hook: scope to staged to avoid
#                                 failing on someone else's WIP — git-hooks canon, DECISIONS 2026-06-24).
#   scripts/lint.sh             — no arguments: entire src/+tests tree (full run for check.sh / manual).
set -uo pipefail

cd "$(git rev-parse --show-toplevel)"
FAIL=0
RULES_ARGS=()
if [ "${1:-}" = "--staged" ]; then
  RULES_ARGS=(--staged)
  shift
fi
note() { printf '\n=== %s ===\n' "$1"; }

if [ "$#" -gt 0 ]; then
  FILES=("$@")
else
  mapfile -t FILES < <(find src tests -type f \( -name '*.h' -o -name '*.cpp' \))
fi

# Subsets: FMT — all C++ (src+tests) for clang-format; SRC_CXX — src/ only for cppcheck/lizard
# (as in CI: complexity budget and static analysis counted over src/, tests/ excluded).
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
if [ "${#FMT[@]}" -gt 0 ] && ! command -v clang-format >/dev/null 2>&1; then
  echo "format: FAIL (clang-format not found; install clang-format, e.g. apt install clang-format)"
  FAIL=1
elif [ "${#FMT[@]}" -gt 0 ]; then
  if clang-format --dry-run --Werror --style=file "${FMT[@]}"; then
    echo "format: OK"
  else
    echo "format: FAIL (scripts/format.sh or clang-format -i)"
    FAIL=1
  fi
else
  echo "format: no C++ files in set"
fi

note "cppcheck (warning, performance, portability)"
if [ "${#SRC_CXX[@]}" -gt 0 ] && ! command -v cppcheck >/dev/null 2>&1; then
  echo "cppcheck: FAIL (cppcheck not found; install cppcheck, e.g. apt install cppcheck)"
  FAIL=1
elif [ "${#SRC_CXX[@]}" -gt 0 ]; then
  # --language=c++: in per-file runs cppcheck otherwise detects .h as C ("invalid C code" on point.h).
  # CI runs over src/ directory and infers language itself; here force it explicitly (behavior same — C++ analysis).
  # negativeContainerIndex@thalweg.cpp — false positive in cppcheck 1.86 (Astra repo doesn't have 2.x): `if (t<0)
  # return` guards indexing, on CI cppcheck 2.x it's not triggered. Remove when local cppcheck reaches CI level.
  if cppcheck -j "$(( ($(nproc) + 1) / 2 ))" --enable=warning,performance,portability --inline-suppr --language=c++ \
    --error-exitcode=1 --suppress=missingIncludeSystem \
    --suppress=negativeContainerIndex:src/geomorph/thalweg.cpp --quiet -I src "${SRC_CXX[@]}"; then
    echo "cppcheck: OK"
  else
    echo "cppcheck: FAIL"
    FAIL=1
  fi
else
  echo "cppcheck: no src/ files in set"
fi

note "lizard (CCN<=15, nloc<=30, args<=5)"
if [ "${#SRC_CXX[@]}" -gt 0 ] && ! command -v lizard >/dev/null 2>&1; then
  echo "lizard: FAIL (lizard not found; install it, e.g. pipx install lizard)"
  FAIL=1
elif [ "${#SRC_CXX[@]}" -gt 0 ]; then
  LIZ="$(lizard --CCN 15 -T nloc=30 --arguments 5 --warnings_only "${SRC_CXX[@]}" 2>&1)"
  echo "$LIZ"
  if echo "$LIZ" | grep -qE "warning:|!!!"; then
    echo "lizard: FAIL (functions exceed thresholds)"
    FAIL=1
  else
    echo "lizard: OK"
  fi
else
  echo "lizard: no src/ files in set"
fi

note "classification stage (#289)"
scripts/stage_check.sh || FAIL=1
scripts/test-stage-check.sh || FAIL=1

note "surface-rules (docs/SURFACE_RULES.md test names)"
if ./scripts/check_surface_rules.sh "${RULES_ARGS[@]}"; then
  ./scripts/test-surface-rules-check.sh || FAIL=1
else
  FAIL=1
fi

exit "$FAIL"
