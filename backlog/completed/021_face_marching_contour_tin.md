# 021 — Face-marching contouring over TIN + bracket invariant

- Stage: 3
- Module: CONTOUR
- Complexity: medium
- Depends on: 020
- Blocks: 022

## Goal

Extract **dense isobaths** from P1 surface by horizontal slicing per face
(naive baseline; gate shows terraces/kinks).

## What to do

- `contour_tin.{h,cpp}`: `IsoSeg{double ax,ay,bx,by; int face}`, `IsoLevel{double level; segs}`,
  `contourLevel(tin, L)`, `contourLevels(tin, levels)`.
- Per face: angle classification by tie rule `z≥L="above"`; single segment from two straddling edges;
  `t=(L−zP)/(zQ−zP)` in double, edge division canonicalized by ascending index (determinism);
  zero length dropped; `assert orient2d(face)≠0` (trip-wire). Isobath points are **output
  geometry in double**, not TIN vertices (do not reuse `Segment` type).
- Walls are barriers by construction (per-face slicing, does not cross `neighborFace`).

## Acceptance (DoD)

- Triangle {10,20,10}@L=15 → segment exactly at straddling-edge midpoints (manual case).
- Level outside face range → empty; vertex-at-level → no zero/false segments.
- **Bracket (slice consistency):** each IsoSeg at level L on face whose range contains L,
  and t∈[0,1]; violations=0. Full geographic bracket deferred (needs polygonization).
- Determinism: two runs byte-identical; output contains no nan/inf.

## Public sources

de Berg et al. §9; Lorensen & Cline 1987 (tie convention). DECISIONS 2026-06-20.

## Clean-room notes

Face-marching is standard; own implementation on ready DCEL, no heavy dependencies.

---

## Result (completed 2026-06-20)
- **Implemented:** `contour_tin.{h,cpp}` — `IsoSeg{double…}`, `IsoLevel`, `contourLevel`/`contourLevels`.
- **How it works:** per face — angle classification by tie rule `z≥L="above"`; single segment from
  two straddling edges; `t=(L−zP)/(zQ−zP)` in double, division canonicalized lo→hi by index
  (byte-identical common intersections); zero segments discarded; `assert orient2d≠0` (trip-wire).
  Points are output geometry in double, not TIN vertices. Walls are barriers by construction.
- **Verified:** `contour_tin_test` (manual case {10,20,10}@15 → exactly (50,0)-(75,40); outside range
  empty; vertex-at-level → no zero/valid segment); `stage3_bracket_test`
  (0 bracket-consistency violations, determinism, isobaths emitted).
- **Controlled by:** level list (in `densify` — strictly between source levels).
- **Connected to:** input — [020](020_tin_depth_surface_and_wall_depth.md); output — gate [022].
- **Diagnostics:** nan/inf in output → division by zero (should not happen with tie rule); duplicate
  segments on edge-at-level — known minor limitation (DECISIONS).
