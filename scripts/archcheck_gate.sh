#!/usr/bin/env bash
# Strict project physical-design gate over archcheck. archcheck itself intentionally exits 0 for
# advisory findings; leadline policy is stricter for the zero-debt architecture rules: any SF.*,
# Lakos.*, or CASE_MISMATCH_INCLUDE finding outside ci/archcheck-baseline.txt fails here.
# Modes:
#   scripts/archcheck_gate.sh           scan the working tree
#   scripts/archcheck_gate.sh --staged  scan exactly the git index (pre-commit)
#   --verbose                           print the full archcheck report even when green
# Binary resolution: $ARCHCHECK_BIN, then archcheck on PATH, then the local cpparch checkout used by
# this project. Override ARCHCHECK_BIN in other clones.
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
BASELINE="$ROOT/ci/archcheck-baseline.txt"
MODE="worktree"
VERBOSE=0

for arg in "$@"; do
  case "$arg" in
    --staged) MODE="staged" ;;
    --verbose) VERBOSE=1 ;;
    -h|--help)
      sed -n '1,12p' "$0"
      exit 0
      ;;
    *) echo "archcheck_gate: unknown argument: $arg" >&2; exit 2 ;;
  esac
done

if [ ! -f "$BASELINE" ]; then
  echo "archcheck: FAILURE — missing $BASELINE" >&2
  exit 2
fi

BIN="${ARCHCHECK_BIN:-}"
if [ -z "$BIN" ] && command -v archcheck >/dev/null 2>&1; then
  BIN="$(command -v archcheck)"
fi
if [ -z "$BIN" ] && [ -x /home/localadm/projects/cpparch/build/release/src/archcheck ]; then
  BIN=/home/localadm/projects/cpparch/build/release/src/archcheck
fi
if [ -z "$BIN" ] || [ ! -x "$BIN" ]; then
  echo "archcheck: FAILURE — binary not found; set ARCHCHECK_BIN or put archcheck on PATH" >&2
  exit 2
fi

SCANROOT="$ROOT"
TMPROOT=""
if [ "$MODE" = "staged" ]; then
  TMPROOT="$(mktemp -d)"
  trap 'rm -rf "$TMPROOT"' EXIT
  if ! TREE="$(git write-tree 2>/dev/null)"; then
    echo "archcheck: FAILURE — cannot write the staged index as a tree" >&2
    exit 2
  fi
  if ! git archive "$TREE" | tar -x -C "$TMPROOT"; then
    echo "archcheck: FAILURE — cannot materialize the staged tree" >&2
    exit 2
  fi
  SCANROOT="$TMPROOT"
fi

OUT="$(mktemp)"
set +e
( cd "$SCANROOT" && "$BIN" --baseline "$BASELINE" . ) >"$OUT" 2>&1
RC=$?
set -e

# archcheck reports Lakos/SF physical-design findings as advisory, so inspect the report as well as
# the process exit code. Cognitive-complexity and unresolved-local diagnostics remain non-gating
# advisories here; the full report is printed on failure and in CI.
PHYSICAL="$(grep -E '\[(SF\.[0-9]+|Lakos\.[A-Za-z]+|CASE_MISMATCH_INCLUDE)\]' "$OUT" 2>/dev/null || true)"
if [ "$RC" -ne 0 ] || [ -n "$PHYSICAL" ]; then
  cat "$OUT"
  echo "archcheck: FAILURE — physical-design finding outside ci/archcheck-baseline.txt" >&2
  rm -f "$OUT"
  exit 1
fi

if [ "$VERBOSE" -eq 1 ]; then
  cat "$OUT"
else
  SUMMARY="$(grep -E '^[0-9]+ violation\(s\)' "$OUT" | tail -1 || true)"
  if [ -n "$SUMMARY" ]; then
    echo "archcheck: physical-design GREEN ($SUMMARY; non-gating advisories only)"
  else
    echo "archcheck: physical-design GREEN"
  fi
fi
rm -f "$OUT"
