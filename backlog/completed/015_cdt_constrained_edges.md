# 015 — CDT: insertion of constrained edges (own implementation)

- Stage: 2
- Module: CDT
- Complexity: hard
- Depends on: 004 (predicates), delaunay (Bowyer–Watson)
- Blocks: 016, 017, 018, 019

## Goal

Extend basic Delaunay to **constrained Delaunay**: given segments (contour edges,
coastlines) must appear in triangulation as union of its edges; away from constraints,
Delaunay property holds. Original vertices immutable, no new points introduced (constraint
endpoints — already existing vertices), exact predicates.

## What to do

- Input: `delaunay` points **plus** list of constraints `ConstraintSegment{int u, v}`
  (indices of existing vertices). Output: `Triangulation` + mark which edges are constrained.
- Algorithm for inserting one constraint (on ready Delaunay):
  1. if edge exists — mark constrained;
  2. else find edges/triangles crossed by segment (adjacency traversal);
  3. delete them, re-triangulate two pseudo-polygonal cavities on both sides of segment
     (recursively, Anglada);
  4. restore Delaunay with local flips **without touching constrained edges** (Lawson).
- **Crossing constraints** (need constructed intersection point) — NOT handled: detect
  and explicitly report/assert (v1 — single chart, no edge-edge, BRIEF §8; no constructed
  points, CLAUDE.md §3).

## Acceptance (DoD)

- Invariant **constraint-preservation:** each given segment appears as union of output
  edges (test).
- Away from constraints — still Delaunay (test on non-constrained edges).
- Original vertices reproduced exactly (zero deviation).
- Determinism: same input+constraints → byte-identical TIN.

## Public sources

Sloan 1993 *A fast algorithm for generating constrained Delaunay triangulations*
(Computers & Structures 47(3)); Anglada 1997 *An improved incremental algorithm for
constructing restricted Delaunay triangulations* (Computers & Graphics 21(2)).
Lawson 1977 (edge-flip restore). All public.

## Clean-room notes

Algorithm from published papers (Sloan/Anglada/Lawson).
From published sources only.

---

## Result (completed 2026-06-20)
- **Implemented:** `cdt::delaunayConstrained(points, constraints)` → `ConstrainedTriangulation`
  (mesh + list of actual constrained edges); types `ConstraintSegment{u,v,wall}`.
- **How it works:** basic Delaunay (Bowyer–Watson), then for each constraint —
  `insertConstraintEdge`: if edge exists, mark; else `collectStrip` walks strip of crossed
  triangles (findEntry → walkStrip by adjacency), `rebuildCavity` deletes strip and
  `retriangulate` builds two pseudo-polygonal sides by Delaunay criterion (Anglada).
  Collinear vertex on segment → split; `crossesLocked` pre-rejects crossing constraints
  (exception, not snapping).
- **Verified:** `tests/cdt_test.cpp` — mark existing edge, insert crossing (proven: edge
  absent in original Delaunay), split on collinear vertex, reject on crossing, determinism.
  Plus Stage 2 invariants (`stage2_invariants_test.cpp`).
- **Controlled by:** input — nodes and `ConstraintSegment`s (from `cdt_input`). No tuning params.
- **Linked to:** fed from [016](016_chart_to_cdt_input_and_walls.md), topology read by
  [017](017_dcel_halfedge_with_wall_break.md); method source — DECISIONS 2026-06-20 (Anglada).
- **Diagnostics:** `leadline cdt <chart> <out.tin>`; number of constrained edges in output =
  number of input constraints (more if split). Crossing → `cdt: crossing constraints ...` (exit 3).
