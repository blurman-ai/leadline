#!/usr/bin/env bash
# Smoke the documented product/gate CLI commands in one deterministic run. This is a command-level
# contract check, not a replacement for scripts/regen_gates.sh image comparison.
set -euo pipefail

cd "$(dirname "$0")/.."
BUILD_DIR="${BUILD_DIR:-build/debug}"
JOBS="${JOBS:-4}"

if [ ! -f "$BUILD_DIR/build.ninja" ] || ! grep -q '^LEADLINE_BUILD_LABS:BOOL=ON$' "$BUILD_DIR/CMakeCache.txt" 2>/dev/null; then
  cmake -B "$BUILD_DIR" -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug -DLEADLINE_BUILD_LABS=ON
fi
cmake --build "$BUILD_DIR" --target leadline leadline-lab headline_gate -- -j"$JOBS"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/leadline-gate-smoke.XXXXXX")"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK"/{stage1,stage4,vtk,viewer,viewer_chart,gallery,upscale,insert_view,verif_view,insert_demo,steps_demo,headline}

run() {
  printf '+ ' >&2
  printf '%q ' "$@" >&2
  printf '\n' >&2
  "$@"
}

run "$BUILD_DIR/leadline" --version
run "$BUILD_DIR/leadline" params --json >"$WORK/params.json"
python3 -m json.tool "$WORK/params.json" >/dev/null
run "$BUILD_DIR/leadline" gen-seabed "$WORK/truth.grid"
run "$BUILD_DIR/leadline" stage1 "$WORK/stage1"
run "$BUILD_DIR/leadline" stage1-grid "$WORK/stage1/truth.grid" "$WORK/stage1.grid.chart"
run "$BUILD_DIR/leadline" triangulate "$WORK/stage1/sparse.chart" "$WORK/a.tin"
run "$BUILD_DIR/leadline" cdt "$WORK/stage1/sparse.chart" "$WORK/a.cdt.tin"
run "$BUILD_DIR/leadline" densify "$WORK/stage1/sparse.chart" "$WORK/a.iso" 1.0 --surface naive --uniform
run "$BUILD_DIR/leadline" stage4 "$WORK/stage4"
run "$BUILD_DIR/leadline" vtk-export "$WORK/vtk"
run "$BUILD_DIR/leadline" viewer-export "$WORK/viewer"
run "$BUILD_DIR/leadline" viewer-export-chart tests/fixtures/real/enc_us5ny1cm_sub.chart "$WORK/viewer_chart"
run "$BUILD_DIR/leadline" gallery-export "$WORK/gallery" tests/fixtures/real/enc_us5ny1cm_sub.chart

run "$BUILD_DIR/leadline-lab" upscale-audit "$WORK/upscale"
run "$BUILD_DIR/leadline-lab" viewer-export-insert "$WORK/insert_view" v2 198 200
run "$BUILD_DIR/leadline-lab" viewer-export-verif "$WORK/verif_view" v2
run "$BUILD_DIR/leadline-lab" insert-demo tests/fixtures/real/enc_us5ny1cm_sub.chart "$WORK/insert_demo" 1
run "$BUILD_DIR/leadline-lab" steps-demo tests/fixtures/real/enc_us5ny1cm_sub.chart "$WORK/steps_demo"
run "$BUILD_DIR/headline_gate" >"$WORK/headline/headline.txt" 2>"$WORK/headline/headline.stderr"

for f in \
  "$WORK/params.json" \
  "$WORK/truth.grid" \
  "$WORK/stage1/sparse.chart" \
  "$WORK/stage1.grid.chart" \
  "$WORK/a.tin" \
  "$WORK/a.cdt.tin" \
  "$WORK/a.iso" \
  "$WORK/stage4/metrics.txt" \
  "$WORK/viewer/probe_scene.js" \
  "$WORK/viewer/section_golden.txt" \
  "$WORK/viewer_chart/probe_scene.js" \
  "$WORK/gallery/manifest.js" \
  "$WORK/upscale/summary.txt" \
  "$WORK/insert_view/probe_scene.js" \
  "$WORK/verif_view/probe_scene.js" \
  "$WORK/insert_demo/insert_data.js" \
  "$WORK/steps_demo/steps_data.js" \
  "$WORK/headline/headline.txt"; do
  test -s "$f" || { echo "missing smoke output: $f" >&2; exit 1; }
done

echo "gate command smoke: OK"
