#!/bin/bash
set -eu
cd data-local/inverse
ulimit -c 0
ulimit -v 4194304
for config in "verify32 32768 0.02 0.025" "verify64 65536 0.02 0.025" "test32 32768 0.01 0.0125"; do
  read -r tag budget spacing width <<< "$config"
  LL_DIAG=1 timeout 300 ./crossband_bench --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout 0 --tension-pcg 10000 --tension-scale 2.5 \
    --sched-budget "$budget" --sched-spacing-width "$spacing" --no-sched-profile --sched-width "$width" \
    --plot-center 30807.4357 36365.4212 --holdout-plot "$tag.plot" 2>"$tag.log"
  echo "$tag $(grep 'DIAG pcg' "$tag.log" |tail -1)"
done
