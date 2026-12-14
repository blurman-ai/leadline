#!/bin/bash
set -eu
cd data-local/inverse
ulimit -c 0
ulimit -v 4194304

runProbe() {
  local tag=$1
  shift
  LL_DIAG=1 timeout 240 ./crossband_bench --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout 0 --tension-pcg 15000 \
    --sched-budget 32768 --no-sched-profile --sched-spacing-width 0.02 --sched-width 0.025 \
    --sched-link 4 --no-tension-navier-contours --plot-center 30807.4357 36365.4212 \
    --holdout-plot "$tag.plot" "$@" 2>"$tag.log"
  echo "$tag $(grep 'DIAG pcg' "$tag.log" | tail -1)"
}

runProbe nh_p05   --tension-scale 2.5 --no-tension-adaptive-power --tension-power 0.5
runProbe nh_fc025 --tension-scale 2.5 --tension-fc-normal 0.25
runProbe nh_fc8   --tension-scale 2.5 --tension-fc-normal 8.0
runProbe nh_t10   --tension-scale 10.0
