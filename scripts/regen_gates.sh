#!/usr/bin/env bash
# Regenerate the committed gate trail listed in gates/MANIFEST.md.
# Python is plotting/ingest only here; all pipeline geometry is computed by the C++ binaries.
set -euo pipefail

cd "$(dirname "$0")/.."

BUILD_DIR="${BUILD_DIR:-build/debug}"
BUILD_TYPE="${BUILD_TYPE:-Debug}"
JOBS="${JOBS:-4}"
PYTHON="${PYTHON:-python3}"
WORK="data/gate_trail"
EMODNET_URL='https://ows.emodnet-bathymetry.eu/wcs?service=WCS&version=2.0.1&request=GetCoverage&coverageId=emodnet__mean&subset=Lat(58.0,58.35)&subset=Long(4.0,4.45)&format=image/tiff'
EMODNET_TIF_SHA256='1864b45f5b563ca10125dbb86fd5111a9c53d206ac5947da5072bcd5e6152f09'
ANALYTIC_INPUTS_READY=0
RASTERIO_PYTHON=''

usage() {
  cat <<'USAGE'
Usage: scripts/regen_gates.sh <ticket|all>

Targets:
  010 | stage1           analytic Stage-1 gate
  013 | stage1-real      real EMODnet Stage-1 gate (downloads the public WCS tile)
  018 | stage2           both Stage-2 CDT gates
  018-analytic           analytic Stage-2 CDT gate
  018-enc                real-ENC-fixture Stage-2 CDT gate
  022 | stage3           Stage-3 naive-isobaths gate
  033 | stage4-headline  historical Stage-4 headline artifact
  251 | landform-objects  #251 landform objects: demo scene + one real whole chart (LANDFORM_CHART)
  all                    every row in gates/MANIFEST.md

Environment: BUILD_DIR=build/debug BUILD_TYPE=Debug JOBS=4 PYTHON=python3.
The real EMODnet target uses a local ignored virtualenv at data/gate_trail/venv-rasterio
when the selected Python has no rasterio; nothing is installed globally.
USAGE
}

run() {
  printf '+ '
  printf '%q ' "$@"
  printf '\n'
  "$@"
}

need_build() {
  if [ ! -f "$BUILD_DIR/build.ninja" ] || ! grep -q '^LEADLINE_BUILD_LABS:BOOL=ON$' "$BUILD_DIR/CMakeCache.txt" 2>/dev/null; then
    run cmake -B "$BUILD_DIR" -S . -G Ninja -DCMAKE_BUILD_TYPE="$BUILD_TYPE" -DLEADLINE_BUILD_LABS=ON
  fi
  run cmake --build "$BUILD_DIR" --target leadline headline_gate -- -j"$JOBS"
}

ensure_rasterio_python() {
  if [ -n "$RASTERIO_PYTHON" ]; then
    return
  fi
  if "$PYTHON" -c 'import rasterio' >/dev/null 2>&1; then
    RASTERIO_PYTHON="$PYTHON"
    return
  fi
  local venv_python="$WORK/venv-rasterio/bin/python"
  if [ -x "$venv_python" ] && "$venv_python" -c 'import rasterio' >/dev/null 2>&1; then
    RASTERIO_PYTHON="$venv_python"
    return
  fi

  local bootstrap_python
  if command -v python3.12 >/dev/null 2>&1; then
    bootstrap_python="$(command -v python3.12)"
  else
    bootstrap_python="$(command -v python3)"
  fi
  echo "rasterio is missing; creating local virtualenv $WORK/venv-rasterio (nothing global)" >&2
  mkdir -p "$WORK"
  run "$bootstrap_python" -m venv "$WORK/venv-rasterio"
  run "$venv_python" -m pip install --disable-pip-version-check --no-input rasterio
  RASTERIO_PYTHON="$venv_python"
}

build_analytic_inputs() {
  if [ "$ANALYTIC_INPUTS_READY" -eq 1 ]; then
    return
  fi
  need_build
  mkdir -p "$WORK/stage1"
  run "$BUILD_DIR/leadline" stage1 "$WORK/stage1"
  run "$BUILD_DIR/leadline" cdt "$WORK/stage1/sparse.chart" "$WORK/stage1/analytic.tin"
  ANALYTIC_INPUTS_READY=1
}

sha() {
  sha256sum "$1"
}

gate_010() {
  build_analytic_inputs
  run "$PYTHON" tools/render_stage1.py "$WORK/stage1/truth.grid" "$WORK/stage1/sparse.chart" \
    gates/stage1_sparse_over_truth.png
  sha gates/stage1_sparse_over_truth.png
}

gate_013() {
  need_build
  ensure_rasterio_python
  mkdir -p "$WORK/downloads" "$WORK/stage1_real"
  local tif="$WORK/downloads/emodnet_norwegian_trench.tif"
  if [ ! -f "$tif" ]; then
    run curl -L --fail --retry 2 -sS -o "$tif" "$EMODNET_URL"
  fi
  local actual_sha
  actual_sha="$(sha256sum "$tif" | awk '{print $1}')"
  if [ "$actual_sha" != "$EMODNET_TIF_SHA256" ]; then
    echo "warning: EMODnet tile sha256 is $actual_sha, expected $EMODNET_TIF_SHA256;" >&2
    echo "warning: the upstream WCS coverage may have changed, so the real gate can drift" >&2
  fi
  run "$RASTERIO_PYTHON" tools/ingest_dtm.py "$tif" "$WORK/stage1_real/truth.grid"
  run "$BUILD_DIR/leadline" stage1-grid "$WORK/stage1_real/truth.grid" "$WORK/stage1_real/sparse.chart"
  run "$PYTHON" tools/render_stage1.py "$WORK/stage1_real/truth.grid" "$WORK/stage1_real/sparse.chart" \
    gates/stage1_real_sparse_over_truth.png 'Stage 1 — real EMODnet sparse chart over truth hillshade' \
    'EMODnet Bathymetry Consortium data (Norwegian Trench), advisory illustration — not for navigation.'
  sha gates/stage1_real_sparse_over_truth.png
}

gate_018_analytic() {
  build_analytic_inputs
  run "$PYTHON" tools/render_tin.py "$WORK/stage1/analytic.tin" gates/stage2_cdt_analytic.png \
    'Stage 2 — analytic CDT with chart constraints and wall'
  sha gates/stage2_cdt_analytic.png
}

gate_018_enc() {
  need_build
  mkdir -p "$WORK/stage2"
  run "$BUILD_DIR/leadline" cdt tests/fixtures/real/enc_us5ny1cm_sub.chart "$WORK/stage2/enc_us5ny1cm.tin"
  run "$PYTHON" tools/render_tin.py "$WORK/stage2/enc_us5ny1cm.tin" gates/stage2_cdt_enc_us5ny1cm.png \
    'Stage 2 — US5NY1CM CDT with chart constraints'
  sha gates/stage2_cdt_enc_us5ny1cm.png
}

gate_022() {
  build_analytic_inputs
  run "$BUILD_DIR/leadline" densify "$WORK/stage1/sparse.chart" "$WORK/stage1/analytic.iso" 1.0 --surface naive --uniform
  run "$PYTHON" tools/render_stage3.py "$WORK/stage1/sparse.chart" "$WORK/stage1/analytic.iso" \
    "$WORK/stage1/truth.grid" "$WORK/stage1/analytic.tin" gates/stage3_naive_isobaths.png
  sha gates/stage3_naive_isobaths.png
}

gate_033() {
  need_build
  mkdir -p "$WORK/stage4"
  echo "+ $BUILD_DIR/headline_gate > $WORK/stage4/headline_analytic.txt 2> $WORK/stage4/headline_analytic.stderr"
  "$BUILD_DIR/headline_gate" >"$WORK/stage4/headline_analytic.txt" 2>"$WORK/stage4/headline_analytic.stderr"
  cat "$WORK/stage4/headline_analytic.stderr"
  run "$PYTHON" tools/plot_headline.py "$WORK/stage4/headline_analytic.txt" gates/headline_analytic.png
  sha gates/headline_analytic.png
}

gate_251() {
  need_build
  run cmake --build "$BUILD_DIR" --target landform_object_probe -- -j"$JOBS"
  mkdir -p gates/251_landform_objects
  echo "+ $BUILD_DIR/landform_object_probe --gate | $PYTHON tools/plot_landform_objects.py gates/251_landform_objects/demo.png"
  "$BUILD_DIR/landform_object_probe" --gate | "$PYTHON" tools/plot_landform_objects.py gates/251_landform_objects/demo.png
  # One real whole chart: isobaths, soundings and the consolidated objects on chart data.
  local chart="${LANDFORM_CHART:-data/enc/crossband/AU5HIN01.chart}"
  if [ -f "$chart" ]; then
    local name
    name="$(basename "$chart" .chart)"
    echo "+ $BUILD_DIR/landform_object_probe --gate --chart $chart | $PYTHON tools/plot_landform_objects.py gates/251_landform_objects/real_$name.png"
    "$BUILD_DIR/landform_object_probe" --gate --chart "$chart" |
      "$PYTHON" tools/plot_landform_objects.py "gates/251_landform_objects/real_$name.png"
  else
    echo "skip real chart gate: $chart not present (set LANDFORM_CHART to a whole chart)" >&2
  fi
}

target="${1:-all}"
case "$target" in
  -h|--help|help)
    usage
    ;;
  010|stage1|stage1-analytic)
    gate_010
    ;;
  013|stage1-real)
    gate_013
    ;;
  018|stage2)
    gate_018_analytic
    gate_018_enc
    ;;
  018-analytic|stage2-analytic)
    gate_018_analytic
    ;;
  018-enc|stage2-enc)
    gate_018_enc
    ;;
  022|stage3)
    gate_022
    ;;
  033|stage4|stage4-headline|headline)
    gate_033
    ;;
  251|landform-objects)
    gate_251
    ;;
  all)
    gate_010
    gate_013
    gate_018_analytic
    gate_018_enc
    gate_022
    gate_033
    ;;
  *)
    echo "unknown gate target: $target" >&2
    usage >&2
    exit 2
    ;;
esac
