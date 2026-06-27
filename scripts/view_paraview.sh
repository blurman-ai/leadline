#!/usr/bin/env bash
# ParaView viewer "view immediately": build -> export .vtk set -> open ParaView.
# Dynamic section/orbit/Warp — built-in ParaView filters (see docs/VIEWER_PARAVIEW.md).
#
# Usage: scripts/view_paraview.sh   (from repo root).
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
echo "VTK set: $OUT  (tin_surface / tin_edges / truth / sparse .vtk)"

PV="$(command -v paraview || true)"
if [ -z "$PV" ]; then
  echo "ParaView not on PATH. Install (apt install paraview / flatpak) and open manually:"
  echo "  paraview $OUT/tin_surface.vtk"
  echo "Section/Warp instructions: docs/VIEWER_PARAVIEW.md"
  exit 0
fi
"$PV" "$OUT/tin_surface.vtk" "$OUT/tin_edges.vtk" "$OUT/sparse.vtk" "$OUT/truth.vtk" >/dev/null 2>&1 &
echo "ParaView started. Section: Filters -> Contour by z_naive (drag Isosurfaces). See docs/VIEWER_PARAVIEW.md"
