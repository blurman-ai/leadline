#!/bin/bash
set -eu
cd data-local/inverse
mkdir -p shallow197
ulimit -c 0
ulimit -v 4194304

BIN="../../build/release/crossband_bench"
CAP=(--sched-budget 4096 --sched-max-depth 50 --sched-max-density-ratio 5)

runCase() {
  local L=$1 tag=$2
  shift 2
  local pfx="shallow197/gr4_h${L}_${tag}"
  LL_DIAG=1 timeout 120 "$BIN" --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout "$L" --tension-pcg 8000 \
    --plot-center 34000 50000 --holdout-plot "${pfx}.plot" --holdout-records "${pfx}.tsv" \
    "$@" 2>"${pfx}.log"
  local d1 meta pcg
  d1=$(awk -F'\t' 'NR>1 && $1==1{n++; s+=$5; if($5<=10)c10++; if($5<=25)c25++} END{printf "d1=%.2f <=10=%.1f%% <=25=%.1f%%", s/n, 100.0*c10/n, 100.0*c25/n}' "${pfx}.tsv")
  meta=$(head -n 1 "${pfx}.plot" | grep -o 'recon_mean=[^ ]* recon_p95=[^ ]*')
  pcg=$(grep 'DIAG pcg' "${pfx}.log" | tail -1 | grep -o 'iters=[0-9]*')
  echo "h${L}_${tag} | ${d1} | ${meta} | ${pcg}"
}

for L in 20 10; do
  runCase "$L" base    --sched-budget 4096 --tension-scale 2.5
  runCase "$L" cap     "${CAP[@]}" --tension-scale 2.5
  runCase "$L" nop     "${CAP[@]}" --no-sched-profile --tension-scale 2.5
  runCase "$L" nohinge "${CAP[@]}" --no-tension-navier-contours --tension-scale 2.5
  runCase "$L" p05     "${CAP[@]}" --no-tension-adaptive-power --tension-power 0.5 --tension-scale 2.5
  runCase "$L" p15     "${CAP[@]}" --no-tension-adaptive-power --tension-power 1.5 --tension-scale 2.5
  runCase "$L" p25     "${CAP[@]}" --no-tension-adaptive-power --tension-power 2.5 --tension-scale 2.5
  runCase "$L" fc025   "${CAP[@]}" --tension-fc-normal 0.25 --tension-scale 2.5
  runCase "$L" fc8     "${CAP[@]}" --tension-fc-normal 8.0 --tension-scale 2.5
  runCase "$L" ts1     "${CAP[@]}" --tension-scale 1.0
  runCase "$L" ts6     "${CAP[@]}" --tension-scale 6.0
  runCase "$L" curvp05 "${CAP[@]}" --tension-curv-gain 0.5 --tension-scale 2.5
  runCase "$L" warp    "${CAP[@]}" --sched-profile-warp --tension-profile-warp-weight 1.0 --tension-scale 2.5
done
