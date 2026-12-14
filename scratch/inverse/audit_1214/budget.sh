#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/../../.."
out=scratch/inverse/audit_1214
chart=/home/localadm/projects/leadline/data/enc/crossband/JP44MONC.chart
for budget in 4093 4094 4095 4097; do
  LL_DIAG=1 build/release/crossband_bench --coarse "$chart" --truth "$chart" --variant canonical --holdout 10 \
    --plot-full --holdout-plot "$out/$budget.plot" --holdout-records "$out/$budget.tsv" \
    --sched-max-depth 50 --sched-max-density-ratio 5 --tension-slope-fc --tension-shoal-lift 0.1 \
    --tension-pcg 2500 --sched-budget "$budget" >"$out/$budget.log" 2>&1
  grep -E 'DIAG pcg|XB holdout level=' "$out/$budget.log" | tail -2
  awk '$1==1&&$3==11239.9&&$4==11741.1{print FILENAME,$0}' "$out/$budget.tsv"
done
