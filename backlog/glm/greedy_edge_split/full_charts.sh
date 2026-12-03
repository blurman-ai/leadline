#!/usr/bin/env bash
# Historical measurement script: the rejected greedy operator was removed from the live tree after the negative corpus verdict; rerun from c562fbb or earlier.
# Full-chart scale test: baseline vs selected greedy config.
# Budget is ~5% of free? No: fixed per chart by size (see BUDGET) to keep wall time sane.
set -e
cd "$(dirname "$0")/../../.."
BIN=./build_rel/patch_lab
D=data/enc/crossband
OUT=backlog/glm/greedy_edge_split/logs
SEL="--gs-sigma 0.05 --gs-mu-rel 0.1"

run() { # name chart budget extra...
  local name=$1 chart=$2 budget=$3; shift 3
  echo "### $name base"
  /usr/bin/time -f "WALL %e s" $BIN --chart "$chart" --holdout 5 --topk 0 --inv "$@" \
    >"$OUT/full_${name}_base.txt" 2>&1
  echo "### $name sel ($budget)"
  /usr/bin/time -f "WALL %e s" $BIN --chart "$chart" --holdout 5 --topk 0 --inv \
    --gs "$budget" $SEL "$@" >"$OUT/full_${name}_sel.txt" 2>&1
}

run JP44MONC "$D/JP44MONC.chart" 1000
run GR4APP12 "$D/GR4APP12.chart" 1000 --truth-chart "$D/GR5V6K02.chart"
run NO5D1211 "$D/NO5D1211.chart" 1000
run US5BALAD "$D/US5BALAD.chart" 500
run trench_80 "$D/trench_80.chart" 100 --truth-grid tests/fixtures/real/trench_80.grid
echo DONE
