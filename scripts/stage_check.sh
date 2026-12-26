#!/usr/bin/env bash
# Rule S7 (docs/SURFACE_RULES.md, #289): only the classification stage uses a landform detector.
# The bare name counts, so a pointer, a macro or a line break before "(" does not hide a use. Comments do not count.
#   scripts/stage_check.sh [src-dir]      control cases: scripts/test-stage-check.sh
set -uo pipefail
SRC="${1:-$(git rev-parse --show-toplevel)/src}"
STAGE="geomorph/chart_forms"

# Detector: the modules (without extension) that may name it besides the stage.
declare -A OWN=(
  [detectChartChannelAxes]="geomorph/channel_axes_chart"
  [detectChannelAxes]="geomorph/channel_axes"
  [detectChannelAxesTiled]="geomorph/channel_axes geomorph/channel_axes_chart"
  [findIsobathPairs]="geomorph/isobath_channels"
  [findWaterReaches]="geomorph/water_reach geomorph/isobath_channels geomorph/embayment"
  [detectWaterCompartments]="geomorph/embayment"
  [detectLandformObjects]="geomorph/landform_objects"
  [detectBankLifts]="geomorph/bank_pit"
  # Placement law 6 of #228: research, off by default. It takes points for insertion and names no form.
  [contourSkeleton]="geomorph/skeleton interpolate/insert_generators"
  # Laboratory layer of the static viewer. It triangulates the chart without soundings, so it is no answer about the
  # base triangulation, and on one chart it never returned (tools/dredged_axis_gate.cpp): not for every build. #253.
  [thalwegFromChart]="geomorph/skeleton export/viewer_data"
)

[ -f "$SRC/$STAGE.cpp" ] || { echo "stage: FAIL (no classification stage in $SRC)"; exit 1; }
FAIL=0
for name in $(printf '%s\n' "${!OWN[@]}" | sort); do
  while IFS= read -r file; do
    module="${file#"$SRC"/}"
    module="${module%.*}"
    case " $STAGE ${OWN[$name]} " in *" $module "*) continue ;; esac
    if sed 's#//.*##' "$file" | grep -nw "$name" | sed "s#^#${file#"$SRC"/}:#"; then FAIL=1; fi
  done < <(grep -rlw --include='*.h' --include='*.cpp' "$name" "$SRC" | sort)
done
if [ "$FAIL" -ne 0 ]; then
  echo "stage: FAIL (take the forms from ChartForms, geomorph/chart_forms.h)"
  exit 1
fi
echo "stage: OK"
