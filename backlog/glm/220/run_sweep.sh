#!/usr/bin/env bash
# #220 deterministic synthetic morphology sweep: build lab tools if needed, extract baseline
# features for all scenes, score all candidates, render gates/profiles, regenerate RESULTS.md.
# Outputs: backlog/glm/220/summary.tsv (deterministic), timing.tsv, RESULTS.md,
#          gates/regions220/<scene>/*.png, gates/regions220/bank_in_channel/profiles/*.{tsv,png}.
set -euo pipefail
cd "$(dirname "$0")/../../.."
ROOT="$(pwd)"
BUILD="${LEADLINE_BUILD_DIR:-build/labs}"
if [ ! -x "$BUILD/regions_bench" ] || [ ! -x "$BUILD/grid_to_chart" ]; then
  cmake -B "$BUILD" -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON >/dev/null
  cmake --build "$BUILD" --target grid_to_chart regions_bench -j"$(nproc)" >/dev/null
fi
mkdir -p data-local/regions220
FIXTURES="tests/fixtures/synthetic/regions"
SCENES=(flat_shelf linear_slope_stripes curved_basin trapezoid_channel bank_in_channel pit_in_shelf bank_on_slope bay_wall_channel)
T0=$(date +%s)
for scene in "${SCENES[@]}"; do
  "$BUILD/regions_bench" --chart "$FIXTURES/$scene.chart" --out "data-local/regions220/$scene.tsv"
done
T1=$(date +%s)
python3 backlog/glm/220/score.py --fixtures "$FIXTURES"
T2=$(date +%s)
if [ "${SKIP_PLOTS:-0}" != "1" ]; then
  python3 backlog/glm/220/plot_gates.py --fixtures "$FIXTURES"
fi
T3=$(date +%s)
if [ "${SKIP_PLOTS:-0}" != "1" ]; then
  python3 backlog/glm/220/profiles.py --fixtures "$FIXTURES"
fi
T4=$(date +%s)
python3 backlog/glm/220/report.py --fixtures "$FIXTURES"
T5=$(date +%s)
printf 'fields_s\t%s\nscoring_s\t%s\ngates_s\t%s\nprofiles_s\t%s\nreport_s\t%s\ntotal_s\t%s\n' \
  "$((T1-T0))" "$((T2-T1))" "$((T3-T2))" "$((T4-T3))" "$((T5-T4))" "$((T5-T0))" > backlog/glm/220/sweep_time.txt
echo "sweep done: summary=$(wc -l < backlog/glm/220/summary.tsv) lines; gates=$(find gates/regions220 -name '*.png' | wc -l) PNGs"
