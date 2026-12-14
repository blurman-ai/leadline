#!/bin/bash
set -eu
cd data-local/inverse
mkdir -p shallow
ulimit -c 0
ulimit -v 4194304

runShallow() {
  local L=$1 tag=$2
  shift 2
  local pfx="shallow/h${L}_${tag}"
  LL_DIAG=1 timeout 240 ./crossband_bench --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout "$L" --tension-pcg 10000 --tension-scale 2.5 \
    --plot-center 34000 50000 --holdout-plot "${pfx}.plot" --holdout-records "${pfx}.tsv" \
    "$@" 2>"${pfx}.log"
  local meta pcg
  meta=$(head -n 1 "${pfx}.plot" | grep -o 'recon_mean=[^ ]* recon_p95=[^ ]*')
  pcg=$(grep 'DIAG pcg' "${pfx}.log" | tail -1)
  echo "h${L}_${tag} | ${meta} | ${pcg}"
}

DENSE=(--sched-budget 32768 --no-sched-profile --sched-spacing-width 0.02 --sched-width 0.025 --sched-link 4)

L=${1:-20}
runShallow "$L" base    --sched-budget 4096
runShallow "$L" link4   "${DENSE[@]}"
runShallow "$L" nohinge "${DENSE[@]}" --no-tension-navier-contours
runShallow "$L" p05     "${DENSE[@]}" --no-tension-adaptive-power --tension-power 0.5
runShallow "$L" p2      "${DENSE[@]}" --no-tension-adaptive-power --tension-power 2.0
runShallow "$L" fc025   "${DENSE[@]}" --tension-fc-normal 0.25
runShallow "$L" fc8     "${DENSE[@]}" --tension-fc-normal 8.0
