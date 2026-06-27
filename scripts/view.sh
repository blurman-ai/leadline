#!/usr/bin/env bash
# Interactive three.js viewer "view immediately": build -> export data ->
# start local http-server (ES-modules blocked from file://) -> open browser.
# Pure visualization: viewer only reads already computed (see backlog task 051).
#
# Usage: scripts/view.sh   (from repo root).  PORT=8888 scripts/view.sh — different port.
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
BUILD="$ROOT/build/debug"
PORT="${PORT:-8777}"

if [ ! -f "$BUILD/build.ninja" ]; then
  cmake -B "$BUILD" -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug || exit 1
fi
cmake --build "$BUILD" || exit 1

"$BUILD/leadline" viewer-export tools/viewer || exit 1

# Reuse an already running server on this port.
if ! curl -s "http://localhost:$PORT/viewer.html" -o /dev/null 2>/dev/null; then
  ( cd tools/viewer && exec python3 serve.py "$PORT" >/tmp/leadline_viewer.log 2>&1 ) &
  echo $! > /tmp/leadline_viewer.pid
  sleep 1
fi

URL="http://localhost:$PORT/viewer.html"
echo "leadline viewer -> $URL   (server: kill \$(cat /tmp/leadline_viewer.pid))"
xdg-open "$URL" >/dev/null 2>&1 || echo "open manually: $URL"
