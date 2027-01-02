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
# The hook reads the pushed refs on stdin. Give it the line git would send for a push to master:
# without it the signature check waits for input forever when stdin stays open.
ZERO=0000000000000000000000000000000000000000
printf 'HEAD %s refs/heads/master %s\n' "$(git rev-parse HEAD)" \
  "$(git rev-parse --verify --quiet origin/master || echo "$ZERO")" \
  | scripts/hooks/pre-push || FAIL=1 # signatures + build (-O1, asserts) + ctest

note "clang-tidy (warnings do not fail; a file it cannot check does)"
BUILD="$ROOT/build/check"
if [ -f "$BUILD/compile_commands.json" ]; then
  scripts/tidy.sh "$BUILD" || FAIL=1   # every file; an unchanged file reuses its last report
else
  echo "clang-tidy: skipped (no compile_commands.json)"
fi

note "SUMMARY"
if [ "$FAIL" -eq 0 ]; then echo "ALL GATES GREEN"; else echo "FAILURES DETECTED — see above"; fi
exit "$FAIL"
