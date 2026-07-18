# 088 — Robust gradient field (vertex-based), replace naive per-face as morphology source

- Stage: 4
- Module: GEOMORPH
- Complexity: hard
- Depends on: 024 (faceSlope exists), 030 (structure tensor / anisotropy)
- Blocks: 089, 090, 091

## Goal

Replace naive per-face P1 gradient as **slope direction source** for all morphology
(aspect, flow, curvature, anisotropy, placement penalty 090). `faceSlope` — gradient of single
triangle plane: piecewise-constant, discontinuous at edges. On sparse/curved contours,
in flat pockets, at walls, and at domain boundary it gives **wrong direction** — and aspect, flow, curvature,
anisotropy, placement inherit that error. This is **root cause** under all three skeptic points. Confirmed by
literature: per-face PCE — least accurate method.

**This is a revision, not wrapper** (055: "per-vertex instead of per-face — key").

**Junction with 092:** this module gives gradient *at point* (locally, by neighborhood); macro-structure
"where does flow go between sparse contours" is **092** (correspondence + slope-lines). 092 traces
slope-line THROUGH this field, and where contours sparse and field locally degenerate (flat band),
direction comes from contour correspondence. Two levels of one — no duplication.

## Verify first (audit claim-vs-reality interrupted)

Before changing: instrument and **compare per-face vs vertex-based direction** on
real/generalized input, see jumps and direction error with your own eyes
([[instrument-to-see-mismatch]]). Don't conclude "must change" until difference visible on data.

## What to do

- New `src/geomorph/gradient_field.{h,cpp}` (single responsibility): per-vertex gradient by
  **neighborhood**, not single triangle. At least one vertex-based method from Mancinelli 2019:
  - **AGS** (area-weighted average gradient of star): `g(v)=(Σ_{f∈star}A_f·g_f)/(ΣA_f)`. Sum
    `Σ A_f g_f` already computed in `anisotropy.cpp` (structure tensor) → **reuse**, don't duplicate.
  - **or LR / LS-quadric** (principle Evans 1980 / Zevenbergen-Thorne 1987, adapted to TIN):
    least-squares fit local quadric by k-ring, gradient = linear coefficients at vertex. Better
    captures curvature, continuous.
- **Explicitly handle places where naive gradient lies:** flat faces/pockets (aspect unstable
  when slope≈0 → return "direction undefined" + low coherence, NOT garbage angle); faces
  at wall (k-ring barrier, flag `blockWalls` like in 086); boundary faces (one-sided neighborhood).
- **FLOAT / advisory:** gradient over z-double, exact predicates untouched (C3); denominator 2A —
  exact `orient2d` (like in `faceSlope`).
- Switch consumers (slope/aspect view, curvature, flow, anisotropy) to unified
  `gradient_field` — where it removes duplication/discontinuities. Split into commits: (a) field + comparison
  layer; (b) curvature; (c) flow; (d) anisotropy. **Don't refactor all at once** (project rule).

## Gate + test (canon: both image and invariant; visual comparison — author requirement)

- **Gate (/view):** layer drawing slope direction TWO ways at once — per-face (old) and
  vertex-based (new) — with arrows/color, to **see with eyes** where naive per-face gives
  wrong/jumpy slope (flat pockets, contour bends, at wall). This is "visually compare method impact" in action.
- **Invariant tests:** (1) on slope `z=ax+by` (known gradient) vertex-based reproduces
  exact direction, error < per-face; (2) on smooth dome direction continuous across edges
  (jump < threshold), unlike per-face; (3) flat face → coherence≈0 / "undefined", not garbage angle;
  (4) determinism; (5) at wall k-ring doesn't jump barrier.

## Public sources

- **MUST be in GLOSSARY + DECISIONS at implementation — anchor reference:** Mancinelli, Livesu & Puppo,
  **"A comparison of methods for gradient field estimation on simplicial meshes"**, Computers &
  Graphics 83 (2019) 92-102, DOI 10.1016/j.cag.2019.03.005 (also "Gradient Field Estimation on
  Triangle Meshes", STAG 2018). Compares per-face PCE vs vertex-based (AGS / LSDD — least-
  squares directional derivatives / LR — local regression); conclusion: **vertex-based more accurate and
  efficient**, per-face piecewise-constant — least accurate. Public (academia.edu, dl.acm.org).
- Evans 1980; Zevenbergen & Thorne 1987 — local quadratic surface fit for
  slope/aspect (raster lineage; **principle** = fit surface by neighborhood, don't
  differentiate one element; adapt to k-ring TIN).
- Aspect instability at slope≈0 — well-known (Horn vs Zevenbergen-Thorne diverge on flat);
  justification "return undefined on flat".
- structure tensor / steered anisotropy already in project (Takeda-Farsiu-Milanfar 2007, DECISIONS 2026-06-20).

## Clean-room notes

- **Method public?** Yes (Mancinelli/Evans/ZT). **Raster?** No — k-ring over DCEL. **New points?**
  No — it's a field descriptor. **C3:** float-gradient advisory, exact predicates untouched, 2A exact.
  **Confidence (C5):** field coherence feeds confidence-field.

## Don't do

- Don't duplicate structure-tensor sum — reuse `anisotropy.cpp`.
- Don't flip height convention. Don't introduce THIRD gradient next to `faceSlope`/structure-tensor:
  it's ONE house — `faceSlope` remains low-level brick, field built over it.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current, but ONE PREMISE NEEDS RE-CHECK against #117: at channel flanks the failure was
kernel BANDWIDTH (window-average curvature), with per-vertex coherence ~1.0 — i.e. the direction
field was NOT the bottleneck there. The 'root cause' framing should be re-validated per-place with
the trace before investing.
CHECK SOUNDING: anisoEstimateTrace at typed spots (coherence/ring columns) + `upscale_lab --spots` closure
tables before/after any gradient-source change; wrinkle gauge not worse.

## Verdict (2026-07-18, backlog review — fold)

CLOSED, superseded by measurement (#127b, 2026-07-18). `tools/normal_gap.cpp` on
production-realistic input (all contours kept, only soundings thinned): the production normals are
already directionally near-perfect — median angle ≈0°, ratio 1.00. And the Renka–Cline 1984 oracle
caps what even PERFECT normals buy: ≈½ digit on the mean, max error WORSENS. The residual
(collapse-to-flat far from soundings, ~9–24%) is a sounding-DENSITY problem — the insertion road
(#139/#136) — not a gradient-estimator one. Do not reopen without a промер showing a directional
gradient error on real input. Citations: docs/ALGO_WIKI.md transfer rulings + EXEMPLAR digest.
