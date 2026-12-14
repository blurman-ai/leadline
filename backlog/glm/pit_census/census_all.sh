#!/usr/bin/env bash
# Corpus-wide pit/overdeep census (deliverable 2): 7 typed coarse charts x naive/canonical/tension,
# every heavy run through run_capped.sh, one .out per chart+surface under runs/corpus/.
# Per-chart holdout truth charts = the crossband pairs of backlog/glm/tension_gate/corpus_full.txt.
# NO3B1208 (25.8M lattice samples) and US3EC08M (11.1M) get proportionally larger timeouts.
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 2

DATA=data-local/crossband_typed
OUT=backlog/glm/pit_census/census
declare -A TRUTHS=(
  [JP34NC8G]="JP54NC8H JP54NC8J"
  [GR3CFQQK]="GR5QQK01 GR5QQK08"
  [GR4APP12]="GR5V6K02 GR5V6K03"
  [AU439145]="AU5CPT01 AU5HAS01 AU5HIN01"
  [US3EC08M]="US5BALAD US5BALAE US5BALAF"
  [NO3B1208]="NO5D1211 NO5D1311 NO5E1209"
  [JP44MONC]="JP54MONC JP54MOND"
)
# charts in corpus_full.txt order
CHARTS=(JP34NC8G GR3CFQQK GR4APP12 AU439145 US3EC08M NO3B1208 JP44MONC)

for chart in "${CHARTS[@]}"; do
  truths=(${TRUTHS[$chart]})
  truthArgs=()
  for t in "${truths[@]}"; do
    truthArgs+=(--truth "$DATA/$t.chart")
  done
  timeout=3600
  [ "$chart" = "US3EC08M" ] && timeout=10800
  [ "$chart" = "NO3B1208" ] && timeout=14400
  for surface in naive canonical tension; do
    name="corpus/${chart}.${surface}"
    echo "=== $name ==="
    bash backlog/glm/pit_census/run_capped.sh -m 6144 -t "$timeout" -n "$name" -- \
      ./build/release/pit_census --chart "$DATA/$chart.chart" \
      "${truthArgs[@]}" --surface "$surface" \
      --records "$OUT/pit.${chart}.${surface}" \
      --strip-rows "$OUT/pit.${chart}.${surface}.strip.csv" \
      > /dev/null 2>&1
    echo "rc=$? $chart $surface"
  done
done
echo "ALL CORPUS RUNS DONE"
