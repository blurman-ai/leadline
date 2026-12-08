#!/usr/bin/env bash
# 3D viewer gallery (106) "view immediately": build -> gallery-export on chart list ->
# start the gateway -> open gallery.html. Separate from scripts/view.sh, leaves old viewer untouched.
# Pure visualization: viewer only reads already computed in C++ (probe-scene + section-golden).
#
# Usage (from repo root):
#   scripts/gallery.sh                 # data/enc/*.chart, first CAP items (empty ones filter out)
#   scripts/gallery.sh a.chart b.chart # explicit chart list
#   CAP=120 scripts/gallery.sh         # different cap; PORT=8778 scripts/gallery.sh — different port
#
# PERFORMANCE: classifier (classifyFace per face) is heavy — large ENC cell in DEBUG
# takes 10–60 sec. For large batch/all 581 charts, build Release (BUILD=build/release) — much faster.
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
BUILD="${BUILD:-$ROOT/build/debug}"
PORT="${PORT:-8778}"
CAP="${CAP:-12}"

if [ ! -f "$BUILD/build.ninja" ]; then
  cmake -B "$BUILD" -S . -G Ninja -DCMAKE_BUILD_TYPE="${BUILD_TYPE:-Debug}" || exit 1
fi
cmake --build "$BUILD" || exit 1

# Chart list: arguments or first CAP from data/enc (deterministically — sorted).
if [ "$#" -gt 0 ]; then
  CHARTS=("$@")
else
  mapfile -t CHARTS < <(ls -1 "$ROOT"/data/enc/*.chart 2>/dev/null | sort | head -n "$CAP")
fi
if [ "${#CHARTS[@]}" -eq 0 ]; then
  echo "no charts: place .chart in data/enc or pass explicitly. See docs/DATA_SOURCES.md" >&2
  exit 1
fi

echo "gallery-export: ${#CHARTS[@]} charts -> tools/viewer/gallery/ ..."
"$BUILD/leadline" gallery-export tools/viewer "${CHARTS[@]}" || exit 1

if ! curl -s "http://localhost:$PORT/gallery.html" -o /dev/null 2>/dev/null; then
  LEADLINE_GATEWAY_PORT="$PORT" LEADLINE_BUILD_DIR="$BUILD" \
    node web/gateway/bin/leadline-gateway.js >/tmp/leadline_gallery.log 2>&1 &
  echo $! > /tmp/leadline_gallery.pid
  sleep 1
fi

URL="http://localhost:$PORT/gallery.html"
echo "leadline gallery -> $URL   (server: kill \$(cat /tmp/leadline_gallery.pid))"
xdg-open "$URL" >/dev/null 2>&1 || echo "open manually: $URL"
