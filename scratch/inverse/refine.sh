#!/bin/bash
set -eu
cd data-local/inverse
ulimit -c 0
ulimit -v 4194304
runTest() {
  local tag=$1 link=$2 fc=$3
  LL_DIAG=1 timeout 240 ./crossband_bench --coarse GR4APP12.chart --truth GR5V6K03.chart \
    --variant canonical --densify-max-depth 0 --holdout 0 --tension-pcg 15000 --tension-scale 2.5 \
    --sched-budget 32768 --no-sched-profile --sched-spacing-width 0.02 --sched-width 0.025 \
    --sched-link "$link" --tension-fc-normal "$fc" --plot-center 30807.4357 36365.4212 \
    --holdout-plot "$tag.plot" 2>"$tag.log"
  grep 'DIAG pcg' "$tag.log" |tail -1
  ./bend-v2 "$tag.plot"|awk '$2==10||$2==50'
}
case "$1" in
  link) for l in 3 5 6; do runTest "link$l" "$l" 4; done;;
  fc) for fc in 0.25 1 8; do runTest "fc$fc" 4 "$fc"; done;;
  *) exit 2;;
esac
