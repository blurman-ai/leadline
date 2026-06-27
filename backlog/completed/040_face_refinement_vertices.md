# 040 — Insertion of refinement vertices for isobath densification (strictly inside faces / on constrained edges)

- Stage: 3 (bridge to Stage 4)
- Module: INTERPOLATE / CDT
- Complexity: medium
- Depends on: 020 (TIN depth surface), 021 (contouring)
- Blocks: 030 (anisotropic interpolation adds detail by same mechanism)

## Goal
Densify TIN between charted contours by inserting new vertices **strictly inside face or on constrained edge** — no constructed intersection points and no snapping. This provides skeleton for subsequent extraction of intermediate isobaths (021), with no original vertex/sounding/contour moved. Refinement vertex gets height via linear barycentric over containing face (§9 of notes), structurally preserving bracket.

## What to do
- New module `src/interpolate/refine.{h,cpp}` (single responsibility: generation and insertion of refinement vertices). Does NOT implement triangulation geometry — delegates to existing `cdt`/`dcel` (Open/Closed: do not touch geometry core).
- API (draft, under review):
  - `struct RefineParams { Int64 maxEdgeLenSq; /* edge length criterion, in fixed grid integer units */ … };` — thresholds in integer units of chart's fixed grid so criterion is deterministic and exact.
  - `[[nodiscard]] RefineStats refine(Cdt& cdt, const RefineParams& params);` — returns counters (vertices inserted, rejected, iterations).
- **Insertion criterion** — needs-citation (see below). Until closed by citation implement simplest deterministic criterion "constrained edge length > threshold" as reference, explicitly marked as stub; error-based (linear surface deviation from target) as separate sub-task after source agreement. If criterion grows — split to sub-tasks (≤1 responsibility, ≤~50 rows/commit).
- **Insertion point:**
  - on constrained edge — midpoint in integer arithmetic; if midpoint not integer-aligned on grid — do NOT snap, instead skip/select nearest valid integer candidate strictly on edge (fix rule deterministically, document in `DECISIONS.md`); no constructed intersections.
  - inside face — integer candidate strictly inside (sign of `orient2d` on all 3 edges same, non-zero), verify with exact predicates (`__int128`).
- **Local re-triangulation** around insertion — call standard CDT point insertion operation (`dcel`/`cdt`), restore Delaunay via `inCircle` (exact). Constrained edges correctly split at insertion into two constrained sub-edges (both immutable, inherit original contour membership).
- **Height z** of new vertex: linear barycentric over containing face (§9.2/9.3 of notes), numerators/denominator exact `__int128`, one division at evaluation; for vertex on edge — linear interpolation along edge (degenerate barycentric case).
- **Determinism:** face/edge traversal in fixed order (by DCEL indices, no hash-order), no wall-clock and no uninitialized random.
- Export TIN after refinement for gate plotter (Python in `tools/` only reads and plots — no geometry computation).

## Acceptance (DoD)
- **Contribution to Stage 3 gate:** image of TIN before/after refinement (overlay) — visible that between two charted contours new vertices/edges appeared, original contours and soundings in place, triangles subdivided only where criterion applied. "If it can't be seen, it isn't done."
- **Invariant tests** (`tests/refine_test.cpp`, harness `LL_TEST`):
  - **Consistency:** after refinement each original sounding/contour vertex present in TIN with zero coordinate and z deviation (originals immutable).
  - **In-face/on-edge:** each inserted vertex strictly inside face (same sign of `orient2d` on 3 edges, non-zero) OR exactly collinear with both ends of constrained edge and between them (exact predicates); zero constructed intersection points.
  - **Bracket:** z of each inserted vertex ∈ [min,max] of z-values of containing face vertices (consequence of convex barycentric) — violation count == 0.
  - **Determinism:** two runs on same fixture yield byte-identical exported TIN.
- (project rule: stage does not exist without gate image AND invariant test)

## Public sources
- Linear barycentric interpolation of z at new vertex (evaluation over face, exact `orient2d`): **Möbius** (foundational) and **Farin, G. (2002).** *Curves and Surfaces for CAGD*, 5th ed., Morgan Kaufmann, ISBN 978-1-55860-737-8 — see `docs/GEOMORPHOLOGY_METHODS.md` §9.2–9.3 (verified).
- Exact predicates `orient2d`/`inCircle` for "inside face / on edge" classification and Delaunay restoration: **Shewchuk, J.R. (1997).** Adaptive Precision Floating-Point Arithmetic and Fast Robust Geometric Predicates. *Discrete & Comput. Geometry* 18(3), 305–363. DOI:10.1007/PL00009321 — see §12 table (verified).
- Principle "insertion strictly inside faces / on constrained, no constructed intersections" — `docs/GEOMORPHOLOGY_METHODS.md` (section 6, line ~1020) and BRIEF.md §0/§5 (project's architectural invariant).
- **needs-citation (STOP-POINT):** specific *densification criterion* (longest-edge bisection / error-driven point insertion / Delaunay refinement) **not closed by verified source in notes** — this is geometric refinement absent from `GEOMORPHOLOGY_METHODS.md`. Before implementing criterion more complex than "edge length > threshold": find and add public citation (candidates to verify, NOT confirmed here: Rivara longest-edge refinement; Ruppert/Shewchuk Delaunay refinement — add to notes/DECISIONS.md after verification) or discuss criterion with author. Do not invent method.

## Clean-room notes
- All used methods public and patent-clean: barycentric (Farin/Möbius), exact predicates (Shewchuk, public-domain `predicates.c`). Insertion criterion before obtaining citation — simplest deterministic threshold by length, explicitly marked as reference stub, no borrowing from non-public sources.
- **TIN-only maintained:** no raster/grid as primary structure; refinement works via DCEL/half-edge, z evaluation per-face barycentric.
- **New vertices strictly inside face or on constrained edge**, integer candidates on chart's fixed grid; **no constructed intersection points and no snapping** (constraint §3). When splitting constrained edge both sub-edges remain immutable and constrained.
- **Originals immutable:** no original vertex/contour moves, resamples, or rounds; consistency test asserts zero deviation.
- If task size exceeds commit limit (≤~50 rows, ≤2 files, ≤1 class) — split: (a) reference criterion + insertion inside face; (b) insertion on constrained edge with splitting; (c) error-based criterion after citation closure.

## Plan (2026-06-23, agent 040)
New module src/interpolate/refine.{h,cpp} (stub ready, in CMake). Densify TIN between charted contours by
inserting Steiner vertices STRICTLY inside face / on constrained edge (no constructed intersections, no snapping
beyond ≤1 grid cell v2-relax), height by linear barycentric over containing face (§9 of notes) → bracket
structurally preserved. This finishes "pockets" of flat faces from 041 (there swap helpless — need insertion).
First ASSESS how 029/sliver insert (IncrementalDelaunay::insertVertex), reuse. Point selection strategy:
centroid of large/flat faces (sparse data). Test (tests/refine_test.cpp): inserted strictly inside face (exact orient2d),
originals exact, bracket holds (depth barycentric), count of flat/terraced faces falls, determinism. Gate tools/refine_gate.cpp
(stub, in CMake): TIN before/after densification. Skeptic 2-3 points. OK TO EDIT: src/interpolate/refine.{h,cpp},
tests/refine_test.cpp, tools/refine_gate.cpp, tools/plot_refine.py, gates/. CANNOT: CMake/JOURNEY/DECISIONS/
core(cdt/dcel/predicates), flat_correct.* (041), commit. Clean-room: barycentric §9, insertion via existing cdt API.


## ✅ Completed (2026-06-23)
refine: Steiner in large non-flat faces, flat count −16.8% (US3CT1AA). FINDING: flat pocket not caught by centroid
(barycentric=same depth) — needs skeleton (083), not insertion. bracket=0, originals exact. 6 tests, gate refine_040.
