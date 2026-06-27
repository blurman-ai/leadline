# 026 — Flow direction over TIN: per-face steepest descent + edge transition

- Stage: 4
- Module: GEOMORPH
- Complexity: hard
- Depends on: 024
- Blocks: 027

## Goal
Give each TIN face a unit flow direction vector (face plane antigradient) and rule for flow transition across edges to adjacent face. This is foundation of Stage 4 (flow accumulation → channels → thalwegs in 027): without consistent per-face flow direction there is no drainage network or confidence from flow convergence. No raster — only face geometry and half-edge traversal of DCEL.

## What to do
- New module `src/geomorph/flow_direction.{h,cpp}` (single responsibility: flow direction per face + edge transition). Stage 3 geomorphology (slope/aspect from 024) already gives per-face normal — reuse it, do not recompute.
- API (quantities per face, not per vertex):
  - `struct FaceFlow { FaceId face; double dirX, dirY; double slope; bool isFlat; };` — plan antigradient and face slope. `isFlat` for nearly horizontal faces (zero plan gradient).
  - `FaceFlow faceFlowDirection(const Dcel&, FaceId)` — from three face vertices: `n = (P2−P1)×(P3−P1)`, steepest-descent in plan `−(nx,ny)/nz`, `slope = sqrt(nx²+ny²)/|nz|`, `aspect = atan2(−ny,−nx)` (gradient-of-plane formula, section 4.2 of notes; for irregular TIN where Tarboton's catheti do not apply). Sign of `nz`/face orientation verified by EXACT `orient2d` from `predicates` — not `double`.
  - `std::optional<HalfEdgeId> downstreamEdge(const Dcel&, FaceId)` — through which of three face edges does antigradient exit (exit side determined by sign of dot product dir with edge outer normal; decisive sign via exact orient2d on vertex pairs, not float). Transition to neighboring face via `twin` half-edge.
  - Local minima/flat faces: face where antigradient does not exit through any edge (flow converges inward) OR `isFlat`, marked as pit/flat-face and in this task **only marked** (field `isFlat` + separate pit-face list). Their full handling (spilling saddles, no raster filling — section 6 of notes) is **separate sub-task**, not implemented here to avoid inflating commit.
- Wall semantics (constrained edge from WALLS): flow through constrained wall-edge is likely barrier. In this task — **explicitly** treat constrained edge as impassable for downstreamEdge (flow does not exit through wall), noting decision in `DECISIONS.md`. If other semantics needed — STOP and discuss.
- `tools/plot_flow_dir.py` (Python plots only): reads exported per-face dirX/dirY/centroid from C++, draws flow direction arrows over TIN. Python does NOT compute geometry — only quiver from ready numbers.
- **STOP point by scope:** if work requires *constructing exit points* for trickle-path on edges (constructing new points on constrained edges for continuous tracing) — that exceeds v1 (BRIEF §8, section 4.5 of notes): stop and discuss, do not include in this task.

## Acceptance (DoD)
- Contribution to Stage 4 gate: in gate image over TIN visible field of flow direction arrows per face (quiver), arrows on slope consistently "point downward", on bank/channel diverge/converge plausibly; pit/flat faces highlighted by color. Self-check: manually verify 2–3 faces (known slope → expected direction, e.g., face sloping east → dir ≈ (+1,0)).
- Invariant tests (`tests/flow_direction_test.cpp`, harness `LL_TEST`):
  1. **Direction consistency:** on analytical sloped plane (slope in known direction) each face's antigradient is collinear with true descent direction (deviation angle ≈ 0 within tolerance).
  2. **Edge transition consistent:** `downstreamEdge` of face and neighbor via `twin` give non-contradictory chain — flow on monotone slope reaches bottom in finite steps (no cycles on non-pit faces).
  3. **Predicate precision:** near-collinear / long-edge case where `double` could flip sign of exit side, yields correct sign via exact orient2d.
  4. **Determinism:** one input → byte-identical set of `FaceFlow` (face order by FaceId, ties resolved deterministically — first in order, like Tarboton's edge-clamp tie-break).
- (project rule: stage does not exist without gate image AND invariant test.)

## Public sources
All from notes `docs/GEOMORPHOLOGY_METHODS.md` §4.4 (verified):
- **O'Callaghan, J.F. & Mark, D.M. (1984).** The extraction of drainage networks from digital elevation data. *CVGIP*, 28(3), 323–344. DOI:10.1016/S0734-189X(84)80011-0. (D8 baseline)
- **Tarboton, D.G. (1997).** A new method for the determination of flow directions and upslope areas in grid DEMs. *Water Resources Research*, 33(2), 309–319. DOI:10.1029/96WR03137. (D-infinity, per-facet slope vector eq.1–6; edge-clamp tie-break)
- **Jones, N.L., Wright, S.G. & Maidment, D.R. (1990).** Watershed delineation with triangle-based terrain models. *J. Hydraulic Engineering*, 116(10), 1232–1251. DOI:10.1061/(ASCE)0733-9429(1990)116:10(1232). (per-face flow on TIN)
- **Driemel, A., Haverkort, H., Löffler, M. & Silveira, R.I. (2012).** Flow Computations on Imprecise Terrains. arXiv:1111.1651 (JoCG 2013). (surface vs network model; "flows from p to q" is NP-hard — do not build global watersheds by enumeration)
- **Yu, S., van Kreveld, M. & Snoeyink, J. (1996).** Drainage queries in TINs. *Proc. SDH'96*, Delft. (grey lit.; topological ordering by height)
- **Theobald, D.M. & Goodchild, M.F. (1990).** Artifacts of TIN-based surface flow modeling. *Proc. GIS/LIS'90*, 955–964. (grey lit.; pits/flats abundant on TIN)
- Gradient-of-plane formula (`−(nx,ny)/nz`, slope, aspect): §4.2 of notes — general result of vector analysis.

## Clean-room notes
- All methods public and standard; no patents found on algorithms themselves (§4.5 of notes). Use **only published formulas** (Tarboton eq.1–6; gradient-of-plane), **not code**: TauDEM under GPLv2, CGAL under GPLv3 — implementations not public domain, do not open or borrow.
- TIN-only maintained: flow direction computed OVER TIN faces (per-face antigradient) and transitions via edges (half-edge twin in DCEL). Raster D8/D-inf/MFD (3×3 window) is chart resampling, **forbidden**; use only face slope formula.
- No new vertices created: task only reads face geometry and DCEL topology, does not insert anything inside faces or on edges. Constructing trickle-path exit points on constrained edges is outside v1 scope → STOP and discuss (see STOP point above).
- Exact predicates for sign decisions (face orientation, flow exit side via edge) via `predicates::orient2d`, not float/epsilon.


## ✅ Completed (2026-06-23)
Commit 7dbd05d. flow_direction.{h,cpp}: per-face antigradient + downstreamEdge (orient2d). Gate gates/flow_dir_analytic.png. 4 tests. Controlled by: faceSlope(024). Connected to: 027.
