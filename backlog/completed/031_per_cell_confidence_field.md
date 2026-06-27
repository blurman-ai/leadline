# 031 — Confidence field (uncertainty) over TIN

- Stage: 4
- Module: GEOMORPH
- Complexity: medium
- Depends on: 020, 030
- Blocks: 033, 034

## Goal
Compute per-vertex/per-face confidence field `C ∈ (0,1]` directly over TIN: high at original soundings/contours (Consistency ⇒ zero error ⇒ max confidence), low in wide gaps, far from data and where morphology is ambiguous. This is built-in uncertainty property (framing §0.5): field drives transparency/hatching in visualization and weighting in routing.

## What to do
- New module `src/geomorph/confidence.{h,cpp}`, single responsibility — field `C`. Does not touch geometry; reads already-built TIN (DCEL) and constraint/densified marks from stages 020/030.
- API (minimal surface):
  - `struct ConfidenceParams { double alpha, beta, gamma, dRef, kappaRef; };` (passive carrier, fields without underscore).
  - `[[nodiscard]] std::vector<double> computeConfidence(const Dcel& tin, const ConfidenceParams& p);` — returns `C` by vertex index; for constraint nodes `C == 1.0` strictly.
- Algorithm (TIN, configuration heuristic — section 8.3 of notes):
  1. For each vertex determine incident neighborhood via half-edge DCEL.
  2. `d(v)` — min distance to nearest **constrained edge/node** (compute to edges, not only nodes). Distance — normal double (metric, **not** predicate).
  3. Density `ρ(v)` — k-ring via twins: count of original nodes / total area of ring faces.
  4. Curvature `κ(v)` — take from curvature module (stage 020), do not recompute.
  5. Composition: `C(v) = exp(-[α·(d/dRef)² + β·κ/κRef]) / (1 + γ·(1/ρ))`, normalize to `(0,1]`; for original nodes `d=0, C=1`.
  6. Export per-vertex `C` to general TIN export format (that Python plotter reads); transparency/hatching rendering in `tools/` on Python, **no geometry computation**.
- Determinism: fixed DCEL traversal order, no hash iteration; one input → byte-identical vector `C`.
- Etherington cross-validation error-distance (section 8.4) and Yamamoto interpolation variance (8.2) — **not in this task**: this is separate data-dependent layer, split to sub-task (candidate for 032), here only configuration heuristic distance/density(+curvature).

## Acceptance (DoD)
- Contribution to Stage 4 gate: in gate image field `C` visible as transparency/hatching — opaque (high confidence) on original contours/soundings, transparent/hatched in wide gaps between contours and far from data. Visually should read "where data sparse — less confident".
- Invariant test `tests/confidence_test.cpp` (`LL_TEST`):
  - **Consistency invariant:** for each constraint vertex (original sounding/contour node) `C == 1.0` exactly (zero deviation), since `d=0`.
  - **Monotonicity by distance:** on fixture with two contours and gap — vertex mid-gap has strictly lower `C` than vertex at contour (verify 2–3 specific cases input → output, not just summary).
  - **Range:** `C ∈ (0,1]` for all vertices; no NaN/inf at `ρ→0`/horizontal face.
  - **Determinism:** re-run on same fixture yields byte-identical vector `C`.
- (project rule: stage does not exist without gate image AND invariant test.)

## Public sources
- docs/GEOMORPHOLOGY_METHODS.md §8 (Confidence field / uncertainty) — target section.
- **Amante, C.J. & Eakins, B.W. (2016).** Accuracy of Interpolated Bathymetry in Digital Elevation Models. *J. Coastal Research*, 76(sp1), 123–133. DOI:10.2112/SI76-011. (verified — uncertainty grows with distance/slope/curvature, falls with density — primary driver of heuristic 8.3.)
- **Goovaerts, P. (1997).** Geostatistics for Natural Resources Evaluation. Oxford UP. ISBN 978-0195115383. (verified — kriging variance as classic.)
- **Cressie, N.A.C. (1993).** Statistics for Spatial Data, rev. ed. Wiley, ch. 3. DOI:10.1002/9781119115151.ch3. (verified.)
- **Etherington, T.R. (2020).** Discrete natural neighbour interpolation with uncertainty using cross-validation error-distance fields. *PeerJ Computer Science*, 6, e282. DOI:10.7717/peerj-cs.282 (open access, CC-BY). (verified — for future data-dependent layer, not this sub-task.)
- **Calder, B.R. & Mayer, L.A. (2003).** CUBE. *G-Cubed*, 4(6), 1048. DOI:10.1029/2002GC000486. (verified — domain language for per-cell uncertainty, NOT method to copy.)

## Clean-room notes
- Error drivers (distance / density / curvature) — publicly documented (Amante & Eakins 2016; kriging-variance classic Cressie/Goovaerts). Method public.
- **Stop-flag (needs-calibration, not needs-citation):** specific functional form `C(v) = exp(-[…])/(1+…)` is engineering composition of public drivers, **not** reproduction of someone else's algorithm. Calibrate α,β,γ,dRef,κRef empirically; do not pass form off as published method. If tempted to introduce non-public form — STOP.
- TIN-only maintained: `C` computed per-vertex/per-face via half-edge DCEL traversal, no raster as primary structure. Distances are metric (double), but **not** in topological predicates (exact predicates only for topology).
- This task does not insert new vertices: module only annotates already-existing TIN nodes (original + densified from 030). Invariant "new vertices strictly inside face / on constrained edge" ensured by stages 020/030, not violated here.

## Plan (2026-06-23, agent C — confidence visualization)
`src/geomorph/confidence.{h,cpp}` EXISTS (`confidenceAt(tin,face,q,dRef)`). Task — DISPLAY confidence
(BRIEF §0.5: transparency/hatching where interpolation least reliable), don't rewrite core.
- First read confidence.{h,cpp} + test: understand what exactly confidenceAt measures (closeness to data?).
  If field already computed — task is purely visual.
- Gate `tools/confidence_gate.cpp` (stub ready) + `tools/plot_confidence.py`: geomorph surface on
  analytics, colored/shaded by confidence — LOW confidence (far from soundings/contours, in
  large faces) shown by transparency/hatching. Verify numerically: confidence high AT nodes, low in
  middle of large empty faces (skeptic: 2-3 points manually).
- If confidenceAt missing/incomplete — supplement minimally (distance to nearest data node /
  face size), with source. Test: confidence monotonically falls with distance from data; determinism.
- OK TO EDIT: src/geomorph/confidence.{h,cpp}, tests/confidence_test.cpp, tools/confidence_gate.cpp,
  tools/plot_confidence.py, gates/. CANNOT: CMakeLists/JOURNEY/DECISIONS, commit.


## ✅ Completed (2026-06-23)
Commit ad39039. confidenceAt (Gaussian by distance, Amante-Eakins). Display via transparency/hatching. Gate gates/confidence_analytic.png.
