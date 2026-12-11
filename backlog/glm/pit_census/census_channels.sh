#!/usr/bin/env bash
# Channel / harbour chart census (deliverable 2 extension): US5BALAD/E/F (typed corpus fine
# charts), trench_80 (shared public data via data/enc symlink), enc_us5ny1cm_sub (committed
# fixture). All three surfaces; no truth pairs — strip + minima axes only.
set -uo pipefail
cd "$(dirname "$0")/../../.." || exit 2

CHARTS=(
  data-local/crossband_typed/US5BALAD.chart
  data-local/crossband_typed/US5BALAE.chart
  data-local/crossband_typed/US5BALAF.chart
  data/enc/crossband/trench_80.chart
  tests/fixtures/real/enc_us5ny1cm_sub.chart
)
OUT=backlog/glm/pit_census/census
for chart in "${CHARTS[@]}"; do
  base=$(basename "$chart" .chart)
  for surface in naive canonical tension; do
    name="corpus/${base}.${surface}"
    echo "=== $name ==="
    bash backlog/glm/pit_census/run_capped.sh -m 6144 -t 3600 -n "$name" -- \
      ./build/release/pit_census --chart "$chart" --surface "$surface" \
      --strip-rows "$OUT/pit.${base}.${surface}.strip.csv" \
      > /dev/null 2>&1
    echo "rc=$? $base $surface"
  done
done
echo "ALL CHANNEL RUNS DONE"
