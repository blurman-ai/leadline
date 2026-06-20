#!/usr/bin/env bash
# ParaView-вьювер «смотреть сразу»: собрать -> экспортировать .vtk-набор -> открыть ParaView.
# Динамическое сечение/орбита/Warp — встроенные фильтры ParaView (см. docs/VIEWER_PARAVIEW.md).
#
# Использование: scripts/view_paraview.sh   (из корня репо).
set -uo pipefail

cd "$(dirname "$0")/.."
ROOT="$(pwd)"
BUILD="$ROOT/build/debug"
OUT="${OUT:-$ROOT/build/viewer_vtk}"

if [ ! -f "$BUILD/build.ninja" ]; then
  cmake -B "$BUILD" -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug || exit 1
fi
cmake --build "$BUILD" || exit 1

mkdir -p "$OUT"
"$BUILD/leadline" vtk-export "$OUT" || exit 1
echo "VTK-набор: $OUT  (tin_surface / tin_edges / truth / sparse .vtk)"

PV="$(command -v paraview || true)"
if [ -z "$PV" ]; then
  echo "ParaView не на PATH. Установи (apt install paraview / flatpak) и открой вручную:"
  echo "  paraview $OUT/tin_surface.vtk"
  echo "Инструкция по сечению/Warp: docs/VIEWER_PARAVIEW.md"
  exit 0
fi
"$PV" "$OUT/tin_surface.vtk" "$OUT/tin_edges.vtk" "$OUT/sparse.vtk" "$OUT/truth.vtk" >/dev/null 2>&1 &
echo "ParaView запущен. Сечение: Filters -> Contour by z_naive (тащи Isosurfaces). См. docs/VIEWER_PARAVIEW.md"
