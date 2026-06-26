#!/usr/bin/env bash
# Галерея 3D-вьювера (106) «смотреть сразу»: собрать -> gallery-export по списку карт ->
# поднять http-сервер -> открыть gallery.html. Отдельно от scripts/view.sh, старый вьювер не трогает.
# Чистая визуализация: вьювер только читает уже посчитанное в C++ (probe-сцена + section-golden).
#
# Использование (из корня репо):
#   scripts/gallery.sh                 # data/enc/*.chart, первые CAP штук (пустые отсеются сами)
#   scripts/gallery.sh a.chart b.chart # явный список карт
#   CAP=120 scripts/gallery.sh         # другой кап;  PORT=8778 scripts/gallery.sh — другой порт
#
# ПРОИЗВОДИТЕЛЬНОСТЬ: классификатор (classifyFace по граням) тяжёлый — крупная ENC-ячейка в DEBUG
# это 10–60 с. Для большого батча/всех 581 карт собери Release (BUILD=build/release) — в разы быстрее.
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

# Список карт: аргументы или первые CAP из data/enc (детерминированно — sorted).
if [ "$#" -gt 0 ]; then
  CHARTS=("$@")
else
  mapfile -t CHARTS < <(ls -1 "$ROOT"/data/enc/*.chart 2>/dev/null | sort | head -n "$CAP")
fi
if [ "${#CHARTS[@]}" -eq 0 ]; then
  echo "нет карт: положи .chart в data/enc или передай явно. См. docs/DATA_SOURCES.md" >&2
  exit 1
fi

echo "gallery-export: ${#CHARTS[@]} карт -> tools/viewer/gallery/ ..."
"$BUILD/leadline" gallery-export tools/viewer "${CHARTS[@]}" || exit 1

if ! curl -s "http://localhost:$PORT/gallery.html" -o /dev/null 2>/dev/null; then
  ( cd tools/viewer && exec python3 serve.py "$PORT" >/tmp/leadline_gallery.log 2>&1 ) &
  echo $! > /tmp/leadline_gallery.pid
  sleep 1
fi

URL="http://localhost:$PORT/gallery.html"
echo "leadline gallery -> $URL   (сервер: kill \$(cat /tmp/leadline_gallery.pid))"
xdg-open "$URL" >/dev/null 2>&1 || echo "открой вручную: $URL"
