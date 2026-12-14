#!/bin/bash
set -eu
cd data-local/inverse
ulimit -c 0
ulimit -v 4194304
focus() {
  local tag=$1 link=$2 spacing=$3 width=$4 tension=$5
  LL_DIAG=1 timeout 230 ./crossband_bench --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout 0 --tension-pcg 15000 --tension-scale "$tension" \
    --sched-budget 32768 --sched-spacing-width "$spacing" --no-sched-profile --sched-width "$width" \
    --sched-link "$link" --plot-center 30807.4357 36365.4212 --holdout-plot "$tag.plot" 2>"$tag.log"
  echo "$tag $(grep 'DIAG pcg' "$tag.log" |tail -1)"
  ./bend "$tag.plot" |awk '$2==10||$2==50'
}
focus link4 4 0.02 0.025 2.5
focus link8 8 0.02 0.025 2.5
focus link2 2 0.02 0.025 2.5
focus low 1 0.02 0.025 0.5
focus mid 1 0.02 0.025 1
focus high 1 0.02 0.025 5
