#!/bin/bash
set -eu
cd data-local/inverse
ulimit -c 0
ulimit -v 4194304

runProbe() {
  local tag=$1
  shift
  LL_DIAG=1 timeout 240 ./crossband_bench --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout 0 --tension-pcg 15000 --tension-scale 2.5 \
    --sched-budget 32768 --no-sched-profile --sched-spacing-width 0.02 --sched-width 0.025 \
    --sched-link 4 --plot-center 30807.4357 36365.4212 --holdout-plot "$tag.plot" "$@" 2>"$tag.log"
  echo "$tag $(grep 'DIAG pcg' "$tag.log" | tail -1)"
}

runProbe nohinge    --no-tension-navier-contours
runProbe kink       --tension-contour-kink-hinges
runProbe curvp1     --tension-curv-gain 1.0
runProbe nohinge_p3 --no-tension-navier-contours --no-tension-adaptive-power --tension-power 3.0
runProbe bank1      --tension-bank 1.0
