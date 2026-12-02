#!/usr/bin/env bash
# Elastic-kinks patch suite (cycle discipline: run after EVERY variant change).
# 5 contrasting patches, 50-2000 tris, milliseconds-to-seconds each. Deterministic.
# Extra variant flags pass through: bash suite.sh --strip   /   bash suite.sh --relax-kink
set -e
cd "$(dirname "$0")/../../.."
BIN=./build_rel/patch_lab
D=data/enc/crossband
EXTRA="$*"

echo "##### P1 curvy (analytic headland+embayment, 86 tris, grid truth)"
$BIN curvy --topk 5 $EXTRA

echo "##### P2 JP44MONC island bank (339 tris, holdout 5 m fidelity)"
$BIN --chart $D/JP44MONC.chart --wx 600 1700 --wy 3500 4300 --holdout 5 --topk 5 $EXTRA

echo "##### P3 GR4APP12 narrow strait (1960 tris, Band-5 SOUNDG truth GR5V6K02)"
$BIN --chart $D/GR4APP12.chart --truth-chart $D/GR5V6K02.chart --wx 3900 6900 --wy 10400 12300 --topk 5 $EXTRA

echo "##### P4 NO5D1211 steep fjord wall (931 tris, wall/sliver stress; no charted rung in-window)"
$BIN --chart $D/NO5D1211.chart --wx 1900 2400 --wy 3000 3700 --topk 5 $EXTRA

echo "##### P5 trench_80 real multi-rung slope (1090 tris, EMODnet grid truth)"
$BIN --chart $D/trench_80.chart --truth-grid tests/fixtures/real/trench_80.grid --topk 5 $EXTRA
