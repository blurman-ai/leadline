#!/usr/bin/env bash
# Spatial allocation diagnostic for #191. `noprofile` is the resolution-only scheduler allocation
# control; `profile` enables the sounding-calibrated strip-profile candidate benefit/heights.
set -euo pipefail
cd "$(dirname "$0")/../../.."
OUT=backlog/glm/derivative_height_contract
BIN=build/release/gr3_allocation_diagnostic_191
cmake --build build/release --target leadline_product -- -j4
c++ -std=c++20 -O2 -I src "$OUT/gr3_allocation_diagnostic.cpp" build/release/libleadline_product.a -o "$BIN"
"$BIN" data/enc/crossband/GR3CFQQK.chart noprofile | tee "$OUT/gr3_allocation_diagnostic.txt"
"$BIN" data/enc/crossband/GR3CFQQK.chart profile | tee "$OUT/gr3_allocation_diagnostic_profile.txt"
