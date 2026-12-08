#!/usr/bin/env bash
# Rebuild and rerun the #191 blind-pit evidence probe. The probe is C++ because it samples pipeline
# geometry; Python is used only by plot_blind_pit_cross_section.py to render the exported rows.
set -euo pipefail
cd "$(dirname "$0")/../../.."
OUT=backlog/glm/derivative_height_contract
BIN=build/release/blind_pit_probe_191
cmake --build build/release --target leadline_lab -- -j4
c++ -std=c++20 -O2 -I src "$OUT/blind_pit_probe.cpp" build/release/libleadline_lab.a build/release/libleadline_product.a -o "$BIN"
"$BIN" > "$OUT/blind_pit_probe.out"
{
  echo 'method,x,surface,truth'
  awk '$1 == "ROW" { printf "%s,%s,%s,%s\n", $2, $3, $4, $5 }' "$OUT/blind_pit_probe.out"
} > "$OUT/blind_pit_cross_section.csv"
grep '^METRIC ' "$OUT/blind_pit_probe.out" > "$OUT/blind_pit_metrics.txt"
python3 "$OUT/plot_blind_pit_cross_section.py" "$OUT/blind_pit_cross_section.csv" "$OUT/blind_pit_cross_section.png"
