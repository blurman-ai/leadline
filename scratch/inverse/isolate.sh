#!/bin/bash
set -eu
cd data-local/inverse
ulimit -c 0
ulimit -v 4194304
trial() {
  local tag=$1
  shift
  LL_SCHED_DIAG="$tag" LL_DIAG=1 timeout 240 ./crossband_bench --coarse GR4APP12.chart \
    --truth GR5V6K03.chart --variant canonical --densify-max-depth 0 --holdout 0 --tension-pcg 10000 \
    --sched-budget 32768 --plot-center 30807.4357 36365.4212 --holdout-plot "$tag.plot" "$@" 2>"$tag.log"
  echo "$tag $(grep 'DIAG pcg' "$tag.log" |tail -1)"
}
trial width32 --no-sched-profile --sched-spacing-width 0.02 --sched-width 0.10
trial profile32 --sched-spacing-width 0.02 --sched-width 0.025
trial spacing32 --no-sched-profile --sched-spacing-width 0.15 --sched-width 0.025
trial audit32 --no-sched-profile --sched-spacing-width 0.02 --sched-width 0.025
cmp audit32.plot verify32.plot
