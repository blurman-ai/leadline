#!/bin/bash
set -eu
cd data-local/inverse
ulimit -c 0
ulimit -v 4194304
for exponent in 0.5 2 1.5 3; do
  tag=power$exponent
  LL_DIAG=1 timeout 240 ./crossband_bench --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout 0 --tension-pcg 15000 --tension-scale 2.5 \
    --sched-budget 32768 --sched-spacing-width 0.02 --no-sched-profile --sched-width 0.025 \
    --no-tension-adaptive-power --tension-power "$exponent" --plot-center 30807.4357 36365.4212 \
    --holdout-plot "$tag.plot" 2>"$tag.log"
  echo "$tag $(grep 'DIAG pcg' "$tag.log" |tail -1)"
  ./bend "$tag.plot" |awk '$2==10||$2==50'
done
