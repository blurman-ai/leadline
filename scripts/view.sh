#!/usr/bin/env bash
# Интерактивный three.js-вьювер «смотреть сразу»: собрать -> экспортировать данные ->
# поднять локальный http-сервер (ES-модули блокируются с file://) -> открыть браузер.
# Чистая визуализация: вьювер только читает уже посчитанное (см. backlog задача 051).
#
# Использование: scripts/view.sh   (из корня репо).  PORT=8888 scripts/view.sh — другой порт.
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

# Уже поднятый сервер на этом порту переиспользуем.
if ! curl -s "http://localhost:$PORT/viewer.html" -o /dev/null 2>/dev/null; then
  ( cd tools/viewer && exec python3 -m http.server "$PORT" >/tmp/leadline_viewer.log 2>&1 ) &
  echo $! > /tmp/leadline_viewer.pid
  sleep 1
fi

URL="http://localhost:$PORT/viewer.html"
echo "leadline viewer -> $URL   (сервер: kill \$(cat /tmp/leadline_viewer.pid))"
xdg-open "$URL" >/dev/null 2>&1 || echo "открой вручную: $URL"
