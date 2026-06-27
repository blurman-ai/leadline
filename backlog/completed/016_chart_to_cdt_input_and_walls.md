# 016 — CDT input from chart + walls as break-edges

- Stage: 2
- Module: CDT / WALLS
- Complexity: medium
- Depends on: 015
- Blocks: 017, 018, 019

## Goal

Convert `SparseChart` to constrained-triangulation input: nodes = soundings **+ contour
vertices** (deduplicate by coincident coordinates — don't duplicate originals), constraints =
polyline segment pairs for contours and walls. Walls marked as `wall` — break-edges
through which Stage 3+ cannot interpolate and through which DCEL breaks adjacency.

## What to do

- Collect nodes: soundings + all contour vertices; index coincident coordinates → one
  node (immutable; exact integer coordinates, comparison exact).
- Constraints: consecutive vertex pairs from each contour → `ConstraintSegment`;
  each wall (`Wall.line`) → chain of constraints with `wall` flag.
- z-duplicate wall vertices (top/bottom) — **defer to Stage 3/4** (for interpolation);
  on Stage 2 wall is geometric constrained break-edge.

## Acceptance (DoD)

- Each contour vertex and each sounding appears in output TIN exactly once.
- Each contour segment and each wall link is a TIN edge (via invariant 015).
- Wall edges marked `wall` separately from ordinary constrained.

## Public sources

— (assembly of input; algorithms — in 015).

## Clean-room notes

Pure transformation of public S-57 chart to input; no borrowing.

---

## Result (completed 2026-06-20)
- **Implemented:** `cdt_input.{h,cpp}` — `cdtInputFromChart(chart)` → `CdtInput{nodes, depth, constraints}`.
- **How it works:** soundings and endpoints of each contour segment added as nodes with dedup by
  exact integer coordinate (common endpoints of adjacent segments merge into one node);
  contour segment → `ConstraintSegment{…, wall=false}`, wall link → `wall=true`. Node depth =
  sounding value / contour level / 0 at wall (z-duplicate top/bottom deferred to Stage 3).
  Degenerate (zero-length) segments skipped.
- **Verified:** `tests/cdt_input_test.cpp` — dedup common contour vertex, wall flag, depth transfer.
- **Controlled by:** structure of input `SparseChart`; no params.
- **Linked to:** input for [015](015_cdt_constrained_edges.md); chart source — `chart`/ingest.
- **Diagnostics:** on small chart nodes count = unique coordinates; constraints count =
  contour segments + wall links.
