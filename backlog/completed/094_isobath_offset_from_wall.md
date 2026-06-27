# 094 — Isobath at wall sits outside (contour doesn't know about wall)

- Status: completed
- Start date: 2026-06-24
- Stage: 1/3 (contour extraction)
- Module: INGEST / CONTOUR (contour_extract → contour_tin)
- Complexity: medium
- Depends on: 054 (wall = constrained-edge, wall z-double), contour_tin (isobaths by TIN)
- Found: via probe-viewer (085) on analytic seabed — 2026-06-24
- Chosen fix: **#3** (wall-aware at source, in `contour_extract`). Plan: `~/.claude/plans/binary-wandering-rocket.md`

## Outcome (2026-06-24)
- Implemented wall-aware snap in `contour_extract`: crossing on horizontal DEM-cell edge snaps to provided
  break-line if cell crosses wall.
- `ChartBuildOptions::breakLines` passed to `buildSparseChart` → `extractContours`.
- `buildStage4Mesh` passes analytic wall segments as `breakLines` for viewer/stage4 path.
- Verified by build `cmake --build build/debug` and export `leadline viewer-export tools/viewer`.
- Author viewed and confirmed: "looks good".
- Tests intentionally not added at this step per author request ("no tests for now").

## Symptom (directly from author)
Isobath at quay wall **doesn't run along wall but sits outside** (from water side), not reaching wall. Visible
in any display mode.

## Data (measurement on analytics, viewer-export)
- Wall in truth: vertical depth jump at `x = wallX = 770` (`seabedDepth`: `x>=wallX → depth-=wallStep`,
  `wallStep=7`, `y∈[210,520]`). `buildWall` places wall-polyline at same spot, x=770 (matches).
- In wall band ALL contour points at `x≈765–766`, **none at `x≥770`** → isobaths sit outside ~one grid cell
  from wall line.

## Reason — CONFIRMED by measurement (2026-06-24, viewer-export → probe_scene.js)
Contours extracted from **discrete truth-grid** (`contour_extract`, marching-squares, `dx=5`), which knows
nothing about wall. Vertical jump (zero-width) at x=770 falls into ONE cell `[765,770]` (node 765 — deep, no
wall; node 770 — 7 m shallower). Linear interpolation places level INSIDE cell, not on wall.

**Numbers (wall band y∈[280,480]):** contour runs `x=765.06 → 768.11`, no point reaches 770; wall line
(`buildWall`) — exactly x=770. Check cell at y=405: nodes 12.3↔5.3 m, level 10 at t=0.33 → x=766.6. ✔
From one shift cascades two secondary artifacts:
- **sliver fan:** 2–5 m gap between contour nodes (x≈766) and wall nodes (x=770) → thin faces along wall
  (measure: min-height ~1 m at x≈768).
- **"shelf" on isobath:** `resolveWallNodeDepth` (cdt_input.cpp:104) copies to wall node depth of nearest
  non-wall neighbor = displaced contour = 10 → flat shelf at z=10 in band [766,770].

Not a viewer bug, not a triangulation bug — CDT honestly connects nodes it was given. Defect in contour
extraction (this module).

## Fix options
1. ~~Contours from TIN, not raw grid~~ — **REJECTED:** doesn't fix geometry. TIN is built from chart with already-
   displaced contour nodes (x≈766); isobath from such TIN reproduces the displacement. (If "touches" wall at
   L=10 — only by accident, from same wall node depth copy.) Only wall-aware fixes it.
2. **Wall-aware snapping (post-snap):** snap near-wall contour crossings to wall line in separate chart pass.
3. **(CHOSEN) Exact sampling at discontinuity:** in `contour_extract` cell whose horizontal edge cuts
   break-line wall → crossing placed ON wall (x=wallX), not interpolated across discontinuity. Level 10 at
   wall physically IS wall (discontinuity 5.3↔12.3 includes 10) → its place is x=770.

## Acceptance / gate
- In probe-viewer (085): isobaths at quay wall run ALONG wall (x=770), don't sit outside.
- Measurement: wall band has contour points on wall line (|x−wallX| ≤ tolerance), not just outside.
- Don't break bracket/consistency (isobaths stay between source-contours).

## Notes
- This is a bug in source data/extraction, not viewer. 085 (probe) found it — exactly the benefit for which
  "feature not done until visible" exists.
