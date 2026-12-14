#!/bin/bash
set -eu
cd data-local/inverse
ulimit -c 0
ulimit -v 4194304
cutTip() {
  local tag=$1 budget=$2 spacing=$3
  shift 3
  LL_DIAG=1 timeout 300 ./crossband_bench --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout 0 --tension-pcg 5000 --tension-scale 2.5 \
    --sched-budget "$budget" --sched-spacing-width "$spacing" "$@" --section 29790 37209 30030 37209 "full$tag.tsv" \
    --holdout-section "tip$tag.tsv" --plot-center 30807.4357 36365.4212 --holdout-plot "tip$tag.plot" 2>"tip$tag.log"
  echo "$tag $(grep 'DIAG pcg' "tip$tag.log" |tail -1)"
}
if [[ ${1-} != extra ]]; then
  cutTip 4096 4096 0.15
  cutTip 16384 16384 0.15
  cutTip narrow 16384 0.05
  cutTip geo 16384 0.05 --no-sched-profile
fi
cutTip local 16384 0.02 --no-sched-profile --sched-width 0.025
cutTip local32 32768 0.02 --no-sched-profile --sched-width 0.025
cutTip local64 65536 0.02 --no-sched-profile --sched-width 0.025
cutTip spacing 16384 0.02 --no-sched-profile
cutTip width 16384 0.05 --no-sched-profile --sched-width 0.025
cutTip same 16384 0.02 --sched-width 0.025
cutTip fine 16384 0.01 --no-sched-profile --sched-width 0.0125
