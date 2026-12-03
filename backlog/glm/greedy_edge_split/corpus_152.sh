#!/usr/bin/env bash
# Binding #152 corpus: fresh naive vs production greedy extraction over all 15 Band 3/4 -> Band 5 pairs.
# Historical reruns require a tree at or before c562fbb; the rejected live greedy path was then removed.
# The greedy budget is explicit and fixed (1024), matching the full-chart lab scale tests.
set -euo pipefail
cd "$(dirname "$0")/../../.."
BIN=./build_rel/crossband_bench
D=data/enc/crossband
OUT=backlog/glm/greedy_edge_split/corpus152
mkdir -p "$OUT"

PAIRS=(
  JP34NC8G__JP54NC8H JP34NC8G__JP54NC8J
  GR3CFQQK__GR5QQK01 GR3CFQQK__GR5QQK08
  GR4APP12__GR5V6K02 GR4APP12__GR5V6K03
  NO3B1208__NO5D1211 NO3B1208__NO5D1311 NO3B1208__NO5E1209
  AU439145__AU5CPT01 AU439145__AU5HAS01 AU439145__AU5HIN01
  US3EC08M__US5BALAD US3EC08M__US5BALAE US3EC08M__US5BALAF
)

run_one() {
  local pair=$1 variant=$2 extra=${3:-}
  local coarse=${pair%__*} truth=${pair#*__}
  local log="$OUT/$pair.$variant.txt"
  echo "RUN $pair $variant"
  if /usr/bin/time -f "TIME wall=%e rss=%M" timeout 900 \
      "$BIN" --coarse "$D/$coarse.chart" --truth "$D/$truth.chart" --variant "$variant" $extra \
      >"$log.out" 2>"$log"; then
    echo "OK $pair $variant"
  else
    echo "FAIL $pair $variant status=$?" | tee "$log.status"
  fi
}

for pair in "${PAIRS[@]}"; do
  run_one "$pair" naive
  run_one "$pair" greedy "--greedy-budget 1024"
done

python3 backlog/glm/greedy_edge_split/summarize_corpus_152.py "$OUT" | tee "$OUT/summary.tsv"
