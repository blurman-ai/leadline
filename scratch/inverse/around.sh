#!/bin/bash
set -eu
cd data-local/inverse
ulimit -c 0
ulimit -v 4194304
trial() {
  local tag=$1
  shift
  LL_DIAG=1 timeout 300 ./crossband_bench --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout 0 --tension-pcg 20000 \
    --sched-budget 32768 --no-sched-profile --sched-link 4 --plot-center 30807.4357 36365.4212 \
    --holdout-plot "$tag.plot" "$@" 2>"$tag.log"
  grep 'DIAG pcg' "$tag.log"|tail -1
  ./bend "$tag.plot" |awk '$2==10||$2==50'
}
base=(--sched-spacing-width 0.02 --sched-width 0.025)
case "$1" in
  height)
    trial shift05 "${base[@]}" --no-tension-adaptive-power --tension-power 0.5
    trial shift01 "${base[@]}" --no-tension-adaptive-power --tension-power 0.1
    trial longer "${base[@]}" --tension-scale 5
    trial isotropic "${base[@]}" --tension-aniso 0
    trial normal0 "${base[@]}" --tension-fc-normal 0
    ;;
  placement)
    trial simple
    trial target --sched-width 0.025
    trial space --sched-spacing-width 0.02
    trial repeat4 "${base[@]}"
    cmp repeat4.plot link4.plot
    ;;
  *) exit 2;;
esac
