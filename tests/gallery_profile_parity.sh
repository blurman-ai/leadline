#!/usr/bin/env bash
# Parity check: JS section vs C++ golden (106). Run from ctest: generate gallery from fixture chart,
# then node test compares sampleProfile (naive-display-mesh) with section-golden (sampleDepth by TIN).
# Args: <leadline-bin> <profile_parity_test.mjs> <chart> <node>
set -euo pipefail
LEAD="$1"; MJS="$2"; CHART="$3"; NODE="$4"
OUT="$(mktemp -d)"
trap 'rm -rf "$OUT"' EXIT
CELL="$(basename "$CHART")"; CELL="${CELL%.*}"
"$LEAD" gallery-export "$OUT" "$CHART" >/dev/null
"$NODE" "$MJS" "$OUT" "$CELL"
