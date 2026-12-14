#!/bin/bash
set -eu
cd data-local/inverse
mkdir -p shallow
ulimit -c 0
ulimit -v 4194304

runGR5() {
  local L=$1 tag=$2
  shift 2
  local pfx="shallow/gr5_h${L}_${tag}"
  LL_DIAG=1 timeout 180 ./crossband_bench --coarse GR5V6K03.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout "$L" --tension-pcg 10000 --tension-scale 2.5 \
    --holdout-plot "${pfx}.plot" --holdout-records "${pfx}.tsv" \
    "$@" 2>"${pfx}.log"
  local meta pcg
  meta=$(head -n 1 "${pfx}.plot" | grep -o 'recon_mean=[^ ]* recon_p95=[^ ]*')
  pcg=$(grep 'DIAG pcg' "${pfx}.log" | tail -1)
  echo "gr5_h${L}_${tag} | ${meta} | ${pcg}"
}

DENSE=(--sched-budget 16384 --no-sched-profile --sched-spacing-width 0.05 --sched-width 0.05 --sched-link 1)

for L in 20 10; do
  runGR5 "$L" base    --sched-budget 4096
  runGR5 "$L" dense   "${DENSE[@]}"
  runGR5 "$L" nohinge "${DENSE[@]}" --no-tension-navier-contours
  runGR5 "$L" p05     "${DENSE[@]}" --no-tension-adaptive-power --tension-power 0.5
  runGR5 "$L" p15     "${DENSE[@]}" --no-tension-adaptive-power --tension-power 1.5
  runGR5 "$L" p25     "${DENSE[@]}" --no-tension-adaptive-power --tension-power 2.5
  runGR5 "$L" fc025   "${DENSE[@]}" --tension-fc-normal 0.25
  runGR5 "$L" fc8     "${DENSE[@]}" --tension-fc-normal 8.0
done
