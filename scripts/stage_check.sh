#!/usr/bin/env bash
# Rule S7 (docs/SURFACE_RULES.md, #289): only the classification stage calls a landform detector.
#   scripts/stage_check.sh [src-dir]
set -uo pipefail
SRC="${1:-$(git rev-parse --show-toplevel)/src}"
CALL='\b(detectChartChannelAxes|detectChannelAxes|detectChannelAxesTiled|findIsobathPairs|detectLandformObjects|detectBankLifts)[[:space:]]*\('
# The stage and the detectors themselves.
OWN='^geomorph/(chart_forms|channel_axes|channel_axes_chart|isobath_channels|landform_objects|bank_pit)\.(h|cpp)$'
# The viewer of the laboratory scenes works on a mesh that is not the chart's own triangulation; #253 joins it.
LEGACY='^export/viewer_data\.cpp:.*detectBankLifts'

[ -f "$SRC/geomorph/chart_forms.cpp" ] || { echo "stage: FAIL (no classification stage in $SRC)"; exit 1; }
FOUND="$(cd "$SRC" && find . -name '*.h' -o -name '*.cpp' | sed 's#^\./##' | grep -vE "$OWN" | sort |
  xargs grep -HnE "$CALL" | grep -vE '^[^:]+:[0-9]+:[[:space:]]*//' | grep -vE "$LEGACY")"
if [ -n "$FOUND" ]; then
  echo "$FOUND"
  echo "stage: FAIL (take the forms from ChartForms, geomorph/chart_forms.h)"
  exit 1
fi
echo "stage: OK"
