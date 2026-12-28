#!/usr/bin/env bash
# "Run everything at once" (mirrors CI): FULL tree linting + physical design + heavy build/test + clang-tidy.
# Linters' source of truth — scripts/lint.sh; this script runs it over the entire tree (no args)
# and adds build/test (pre-push hook) + clang-tidy. Separation of commit/push/CI and scope-to-staged —
# DECISIONS 2026-06-23/24. CI remains the authoritative invariant.
#
# Usage: scripts/check.sh   (from repo root)
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
FAIL=0
note() { printf '\n=== %s ===\n' "$1"; }

scripts/lint.sh || FAIL=1        # format + cppcheck + lizard over entire tree
scripts/archcheck_gate.sh || FAIL=1  # physical design: SF.*, Lakos.*, include case (#206)
scripts/hooks/pre-push || FAIL=1 # build (-O1, asserts) + ctest

note "clang-tidy (warning-only, not a gate)"
BUILD="$ROOT/build/check"
if [ -f "$BUILD/compile_commands.json" ]; then
  clang-tidy -p "$BUILD" $(find src -name '*.cpp') 2>/dev/null \
    | grep -E "warning:|error:" || echo "clang-tidy: clean"
else
  echo "clang-tidy: skipped (no compile_commands.json)"
fi

note "SUMMARY"
if [ "$FAIL" -eq 0 ]; then echo "ALL GATES GREEN"; else echo "FAILURES DETECTED — see above"; fi
exit "$FAIL"
