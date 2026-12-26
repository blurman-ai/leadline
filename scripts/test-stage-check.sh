#!/usr/bin/env bash
# Control cases for scripts/stage_check.sh. Run: scripts/test-stage-check.sh
set -uo pipefail
cd "$(dirname "$0")/.."
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
FAIL=0

# want (0 passes, 1 is refused), file, planted text
expect() {
  rm -rf "$TMP/src"
  cp -r src "$TMP/src"
  printf '%b\n' "$3" >>"$TMP/src/$2"
  scripts/stage_check.sh "$TMP/src" >/dev/null
  if [ "$?" -ne "$1" ]; then
    echo "stage control: FAIL (wanted $1 for: $3 in $2)"
    FAIL=1
  fi
}

expect 1 routing/route.cpp 'auto a = findIsobathPairs(chart);'
expect 1 routing/route.cpp 'auto *f = &detectLandformObjects;'
expect 1 densify.h '#define FORMS detectBankLifts'
expect 1 densify.cpp 'auto a = detectChartChannelAxes\n    (tin, chart);'
expect 1 export/viewer_data.cpp 'auto a = contourSkeleton(tin, dcel);'
expect 1 interpolate/insert_generators.cpp 'auto a = thalwegFromChart(chart);'
expect 1 cli/route.cpp 'auto a = findWaterReaches(s, m, r, q);'
expect 0 routing/route.cpp '// findIsobathPairs(chart) is called by the stage'
[ "$FAIL" -eq 0 ] && echo "stage control: OK"
exit "$FAIL"
