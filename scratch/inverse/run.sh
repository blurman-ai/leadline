#!/bin/bash
# Reproduce canonical hidden-100 m crops on GR4, one solve pair at a time.
set -eu
cd data-local/inverse
ulimit -c 0
ulimit -v 4194304
runCrop() {
  local tag=$1 scale=$2 budget=$3 cap=$4 east=$5 north=$6
  LL_DIAG=1 timeout 180 ./crossband_bench --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout 0 --tension-pcg "$cap" --tension-scale "$scale" \
    --sched-budget "$budget" --plot-center "$east" "$north" --holdout-plot "$tag.plot" \
    --holdout-records "$tag.tsv" 2>"$tag.log"
  echo "$tag $(grep 'DIAG pcg' "$tag.log" | tail -1)"
}
for b in 4096 8192 16384; do
  for t in 1 2.5 5 10 20; do
    tag="b${b}_t${t}"
    if [[ $b == 4096 ]]; then
      tag=ts$t
      if [[ $t == 2.5 ]]; then tag=base; fi
      if [[ ${1-} == extra ]]; then continue; fi
    fi
    runCrop "$tag" "$t" "$b" 2500 30807.4357 36365.4212
  done
done
runCrop repeat 2.5 4096 5000 30807.4357 36365.4212
cmp base.tsv repeat.tsv
