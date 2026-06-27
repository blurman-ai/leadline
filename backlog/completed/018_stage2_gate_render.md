# 018 — Stage 2 gate: CDT render with walls

- Stage: 2
- Module: TOOLS / GATES
- Complexity: medium
- Depends on: 015, 016, 017
- Blocks: 019

## Goal

Visible Stage 2 gate: raw TIN (wireframe + flat-shade), **constrained edges and walls
highlighted**, check "walls stand, nothing flows through them". Picture in `gates/`.

## What to do

- Command `leadline cdt <chart> <out.tin>` (constrained triangulation of chart) — export
  TIN with edge marks (normal / constrained / wall).
- Render: normal edges thin gray, constrained — blue, wall — thick black; nodes depth-colored
  (as in current viewer). Interactive HTML — extend `view_triangulation.py`; static PNG for
  gate — `render_tin.py`.
- Gate picture `gates/stage2_cdt_walls_<chart>.png` (synthetic and/or real ENC).

## Acceptance (DoD)

- Picture shows each contour/wall as mesh edges (not "on top").
- Walls form continuous barrier; visually triangles across them not "stitched".
- **Author reviews gate** (Stage 3 doesn't start before this, CLAUDE.md / BRIEF §6).

## Public sources

— (render; plotting-only, CLAUDE.md "logic in C++, plotting in Python").

## Clean-room notes

Only reading exported data and drawing; geometry not computed in Python.

---

## Result (completed 2026-06-20)
- **Implemented:** command `leadline cdt <chart> <out.tin>`; `.tin` v2 format (vertices with
  depth + section `E` of constrained edges, wall=0/1); render `tools/render_tin.py` (PNG) and
  `tools/view_triangulation.py` (plotly, zoom/pan).
- **How it works:** render reads `.tin` v2 and draws gray mesh, **blue** constrained contours
  as mesh edges, **thick black** wall break-edges, nodes by depth (Viridis). Contours not
  "on top" but real edges.
- **Gate:** `gates/stage2_cdt_analytic.png` (1435 nodes, 2834 tri, 1348 contour + 1 wall edge),
  `gates/stage2_cdt_enc_us5ny1cm.png` (real NOAA ENC). Interactive: `data/stage2/*.html`.
- **Verified (skeptic):** exact integer test — all 1349/97 constrained edges really in mesh
  (0 missed) and 0 edges cross wall. Invariants in CI — [019](019_stage2_invariants_tests.md).
- **Controlled by:** input — `SparseChart`; colors/widths — in render scripts (plotting-only).
- **Linked to:** visualizes output of [015](015_cdt_constrained_edges.md)/[017]; **author
  reviews gate** — Stage 3 doesn't start before this (BRIEF §6).
- **Diagnostics:** if contour seen as line but not on mesh edges — constraint not inserted.
