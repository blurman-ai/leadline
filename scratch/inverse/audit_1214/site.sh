#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/../../.."
out=scratch/inverse/audit_1214
chart=/home/localadm/projects/leadline/data/enc/crossband/JP44MONC.chart
for variant in clean split pass1 exact; do
  opts=()
  case "$variant" in
    split) opts=(--tension-kink-split 0.4);;
    pass1) opts=(--sched-budget 2458);;
    exact) opts=(--tension-kink-split 0.4 --exact-level-edges);;
  esac
  LL_DIAG=1 build/release/crossband_bench --coarse "$chart" --truth "$chart" --variant canonical --holdout 10 \
    --plot-full --holdout-plot "$out/$variant.plot" --holdout-records "$out/$variant.tsv" \
    --section 9850 11839.2716 11750 11839.2716 "$out/$variant.full" --holdout-section "$out/$variant.section" \
    --sched-max-depth 50 --sched-max-density-ratio 5 --tension-slope-fc --tension-shoal-lift 0.1 \
    --tension-pcg 2500 "${opts[@]}" >"$out/$variant.log" 2>&1
  grep -E 'DIAG pcg|XB holdout level=' "$out/$variant.log" | tail -2
  awk '$1==1&&$3==11239.9&&$4==11741.1{print FILENAME,$0}' "$out/$variant.tsv"
done
