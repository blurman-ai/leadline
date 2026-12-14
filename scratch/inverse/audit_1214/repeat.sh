#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/../../.."
out=scratch/inverse/audit_1214
p=data-local/inverse
for pair in NO5D1211:20 JP44MONC:10 GR4APP12:20 GR4APP12:10; do
  chart=/home/localadm/projects/leadline/data/enc/crossband/${pair%:*}.chart
  name=${pair%:*}_h${pair#*:}
  for cap in 250 2500 5000; do
    prefix=$out/${name}_$cap
    LL_DIAG=1 build/release/crossband_bench --coarse "$chart" --truth "$chart" --variant canonical --holdout "${pair#*:}" \
      --plot-full --holdout-plot "$prefix.plot" --sched-max-depth 50 --sched-max-density-ratio 5 \
      --tension-slope-fc --tension-shoal-lift 0.1 --tension-kink-split 0.4 --tension-pcg "$cap" >"$prefix.log" 2>&1
    if [ "$cap" = 250 ]; then
      cmp "$prefix.plot" "$p/wave2_baseline/${name}_w2_ksplit4.plot"
    fi
    echo "$prefix" "$(grep 'DIAG pcg' "$prefix.log" | tail -1)"
    grep 'XB holdout level=' "$prefix.log"
    "$p/iso_quality" --ref-bbox "$prefix.plot" | grep ' RECON '
  done
  cmp "$out/${name}_2500.plot" "$out/${name}_5000.plot" && echo "stable exports"
done
