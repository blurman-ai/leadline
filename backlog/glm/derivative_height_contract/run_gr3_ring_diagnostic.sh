#!/usr/bin/env bash
# Exact-mesh GR3CFQQK closed-ring diagnostic for #191. The probe is C++ because ring membership and
# detector evidence are pipeline geometry; no Python logic participates.
set -euo pipefail
cd "$(dirname "$0")/../../.."
OUT=backlog/glm/derivative_height_contract
BIN=build/release/gr3_ring_diagnostic_191
cmake --build build/release --target leadline_product -- -j4
c++ -std=c++20 -O2 -I src "$OUT/gr3_ring_diagnostic.cpp" build/release/libleadline_product.a -o "$BIN"
"$BIN" data/enc/crossband/GR3CFQQK.chart | tee "$OUT/gr3_ring_diagnostic.txt"
