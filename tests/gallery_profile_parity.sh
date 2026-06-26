#!/usr/bin/env bash
# Паритет JS-разреза с C++ golden (106). Гоняется из ctest: генерим галерею из fixture-чарта,
# затем node-тест сверяет sampleProfile (наив-дисплей-меш) с section-golden (sampleDepth по TIN).
# Args: <leadline-bin> <profile_parity_test.mjs> <chart> <node>
set -euo pipefail
LEAD="$1"; MJS="$2"; CHART="$3"; NODE="$4"
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
CELL="$(basename "$CHART")"; CELL="${CELL%.*}"
"$LEAD" gallery-export "$OUT" "$CHART" >/dev/null
"$NODE" "$MJS" "$OUT" "$CELL"
