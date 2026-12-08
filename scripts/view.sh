#!/usr/bin/env bash
# Interactive three.js viewer "view immediately": build -> export data ->
# start the local gateway (ES-modules blocked from file://) -> open browser.
# Pure visualization: viewer only reads already computed (see backlog task 051).
#
# Usage: scripts/view.sh   (from repo root).  PORT=8888 scripts/view.sh — different port.
#
# VIEW_EXPORT overrides WHICH scene is exported (default: the analytic seabed). The viewer renders
# whatever last wrote tools/viewer/probe_scene.js, so a plain run CLOBBERS any other scene you
# exported by hand — pass the command instead of re-exporting after it. See docs/VIEWER.md §Scenes.
#   VIEW_EXPORT="viewer-export-insert tools/viewer v2 198 200" scripts/view.sh  (runs through leadline-lab)
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
BUILD="${BUILD_DIR:-$ROOT/build/debug}"
case "$BUILD" in
  /*) ;;
  *) BUILD="$ROOT/$BUILD" ;;
esac
PORT="${PORT:-8777}"
HOST="${HOST:-127.0.0.1}"

if [ ! -f "$BUILD/build.ninja" ] || ! grep -q '^LEADLINE_BUILD_LABS:BOOL=ON$' "$BUILD/CMakeCache.txt" 2>/dev/null; then
  cmake -B "$BUILD" -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug -DLEADLINE_BUILD_LABS=ON || exit 1
fi
cmake --build "$BUILD" --target leadline leadline-lab leadline_service_worker -- -j4 || exit 1
if [ ! -x "$BUILD/leadline_service_worker" ]; then
  echo "view.sh: missing service worker $BUILD/leadline_service_worker" >&2
  echo "view.sh: build it with: cmake --build \"$BUILD\" --target leadline_service_worker" >&2
  exit 1
fi

EXPORT_CMD="${VIEW_EXPORT:-viewer-export tools/viewer}"
EXPORT_BIN=leadline
case "$EXPORT_CMD" in
  upscale-audit\ *|insert-demo\ *|steps-demo\ *|viewer-export-insert\ *|viewer-export-verif\ *)
    EXPORT_BIN=leadline-lab
    ;;
esac

# shellcheck disable=SC2086 # VIEW_EXPORT is a command line, word-splitting is the point
"$BUILD/$EXPORT_BIN" $EXPORT_CMD || exit 1

# Reuse an already running gateway on this port.
if ! curl -s "http://localhost:$PORT/viewer.html" -o /dev/null 2>/dev/null; then
  LEADLINE_GATEWAY_PORT="$PORT" LEADLINE_GATEWAY_HOST="$HOST" LEADLINE_BUILD_DIR="$BUILD" \
    node web/gateway/bin/leadline-gateway.js >/tmp/leadline_viewer.log 2>&1 &
  echo $! > /tmp/leadline_viewer.pid
  sleep 1
fi

URL="http://localhost:$PORT/viewer.html"
echo "leadline viewer -> $URL   (server: kill \$(cat /tmp/leadline_viewer.pid))"
xdg-open "$URL" >/dev/null 2>&1 || echo "open manually: $URL"
