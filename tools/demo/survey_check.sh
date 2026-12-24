#!/usr/bin/env bash
# The three surfaces of a chart against a survey, in one command: build -> export by the engine -> tables and pictures.
# usage: tools/demo/survey_check.sh CHART SURVEY.bag OUTDIR [NAME:x0,y0,x1,y1 ...]
#   needs: build/release configured with LEADLINE_BUILD_LABS=ON, uv
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
chart=$1 bag=$2 out=$3
shift 3
[ $# -gt 0 ] || set -- ${SECTIONS:-}
mkdir -p "$out"
cmake --build "$root/build/release" --target demo_export -j4 >"$out/build.log" || { tail -20 "$out/build.log"; exit 1; }
{
  echo "engine $(git -C "$root" log -1 --format='%h %cs' -- src CMakeLists.txt), changed files in src: $(git -C "$root" status --short -- src | wc -l)"
  sha256sum "$chart" "$bag" | sed 's|  .*/|  |'
  "$root/build/release/demo_export" "$chart" "$out/export.txt"
  OMP_NUM_THREADS=4 uv run -q --with numpy==2.4.1 --with scipy==1.18.1 --with shapely==2.2.0 --with h5py==3.16.0 \
    --with pyproj==3.8.0 --with matplotlib==3.11.2 \
    python "$here/survey_check.py" "$chart" "$out/export.txt" "$bag" "$out" "$@"
} | tee "$out/report.txt"
