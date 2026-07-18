# 084 — Data-dependent triangulation: diagonal orientation by gradient (ABN swap)

- Status: wip (start 2026-06-23)
- Stage: 3/4 (bridge; affects both naive surface and geomorph)
- Module: CDT / INTERPOLATE / GEOMORPH
- Complexity: medium-hard
- Depends on: CDT/Delaunay (exists), slope/anisotropy (gradients), 041 (Ware flat-swap — special case)
- Related: 055 (DDT already in DECISIONS), 083 (thalweg skeleton — repeat pass after break-edges)

## Problem (author's idea viewing result, 2026-06-23 — JOURNEY §56)
Delaunay (inCircle) selects the diagonal by empty circle — **blind to relief**. As a result, on the channel
bed some quads are triangulated so that the **diagonal CROSSES the channel axis** (it should go ALONG it),
and on slopes the diagonal is sometimes oriented the wrong way. This is visible in renders. Delaunay
maximizes the minimum angle (against slivers) but does NOT align triangulation with data — so the surface
across such faces breaks perpendicular to the feature.

## Method (Data-Dependent Triangulation, Dyn-Levin-Rippa 1990)
A separate edge-swap pass that selects the diagonal by DATA. Criterion — **ABN (Angle Between Normals)**:
for the shared edge of two faces `cost = angle (or 1−cos) between normals of their P1-planes (from vertex
depths)`. Flip if it reduces cost → diagonal aligns ALONG the feature (channel/slope), normals of adjacent
faces are more consistent (closer to the local gradient). This is NOT Delaunay: long thin triangles ALONG
the channel are acceptable and desirable (Rippa 1992). 041 (Ware flat-swap) is a special case of this
(flat diagonal → non-flat).

## What to do (cut into sub-commits)
- **(A) Swap-pass core.** `src/interpolate/ddt.{h,cpp}` (new): walk internal edges; for each shared edge
  of two non-constrained faces — quad convexity via EXACT `orient2d`; if flip reduces ABN-cost
  (normals from vertex depths, double — topology fixed, like 041) — flip. Iterate to fixpoint or N passes
  (deterministic walk by edge index). constrained (contours/walls) NOT flipped. Originals immutable
  (only quad diagonal changes, not vertices).
- **(B) Gradient term at vertices / contours.** ABN already indirectly accounts for gradient (normal =
  P1 gradient). Optional enhancement: prefer diagonal whose direction is closer to the local "along isobath"
  (perp structure-tensor from anisotropy) — but FIRST verify that pure ABN is sufficient (it likely
  already gives "along channel"). If contour tangent is needed — justify it.
- **(C) Timing.** Pass AFTER CDT, BEFORE densify (upscale inherits orientation). Repeat AFTER thalweg
  break-edge insertion (083). Record in pipeline (where called). NOT part of delaunayConstrained core.

## (D) Synthetic channel: "across" NOT eliminated by pure ABN — need metric + bottom insertion
Author observation (2026-06-23): on synthetic data TIN edges bridge ACROSS the channel (bank→bank),
surface reads as a saddle, not a V-trough. Progress below honestly records: **on analytic data ABN barely
fires (3 flips, −5.2%)** vs 77 on real harbour — on a symmetric model channel the normal jump across the
bridging diagonal is small, ABN doesn't flip it. So on synthetic data smoothness (ABN) is not enough;
a measurable result "channel reads as trough" and a mechanism that actually drives the metric to zero are needed.
- **(D1) "Transverse" metric (exact).** Channel axis is analytically known (`src/seabed.cpp`:
  `x = channelX0 + channelAmp·sin(channelWave·y)`) → ground truth. For each internal non-constrained edge:
  does the segment cross the axis AND the angle to the axis tangent > threshold (e.g. >60° = "transverse").
  Sign — EXACT `orient2d` against discretized axis polyline, NOT float intersection. Counters
  `transverseCrossCount` / `transverseCrossFrac`, baseline (Delaunay) → after. Tool: extend
  `tools/ddt_truth.cpp` (already about the channel axis) — do NOT create a duplicate. Probe layer (085)
  `channel/transverse-edges` highlights violators + axis + "mouth" landmark.
- **(D2) Primary mechanism on synthetic — bed vertex on axis (convergence 083/077/084, see §below).**
  Inserting F on axis with correct depth displaces the bridging diagonal (endpoints L,R stop being Delaunay
  neighbors, F is in their empty circle) → transverse edge physically cannot return. Reuse 083(D)/029
  `carveThalwegs`/Steiner, do NOT write a third insertion. Direction-term (B) — only if metric is still
  non-zero after insertion (YAGNI).

## Acceptance (DoD)
- On fixture WITH CHANNEL (and with slope): BEFORE — edges crossing the channel axis transversely; AFTER —
  diagonals run ALONG channel/slope (by number: total ABN-cost fell; fraction of edges crossing axis fell).
- **Synthetic (D):** `transverseCrossCount` baseline → 0 (or sharply down, number in gate); channel reads
  as V-trough, probe layer "transverse-edges" empty after fix. Test `tests/channel_cross_test.cpp`:
  counter drops to 0; counted by EXACT predicate against axis, not float. Any outcome is a result (if on a
  symmetric channel "transverse" cannot be eliminated without bed insertion — that IS the conclusion: ABN
  is powerless here, 083 needed).
- Delaunay-baseline for contrast (same mesh without DDT).
- Invariant tests: constrained edges NOT flipped; flip only on convex quads (orient2d); originals exact
  (vertices don't move); ABN-cost monotonically non-increasing per pass; determinism. Gate: channel/slope
  triangulation before/after (diagonal rotation visible) + naive surface smoother.
- Any outcome is a result: if ABN barely changes on our data — record that honestly.
- Project rule: gate + test.

## Progress (2026-06-23)
- **(A) Swap-pass core + significance + guard — DONE, invariants hold.** `src/interpolate/ddt.{h,cpp}`:
  `ddtSwap(tin, unitsPerMeter, minGain=0.01, minAngleDeg=20)` + `abnCost`. Flip criterion — ALL three:
  (1) quad convexity (exact orient2d); (2) SIGNIFICANCE — full local Δ ABN (diagonal + 4 external edges;
  ABN is non-separable — author confirmed "look at combined swap error") ≤ −minGain; (3) GUARD — does not
  create an oblique sub-floor sliver (min-angle of new pair ≥ floor OR not lower than old; along-feature
  thinness is OK). constrained/wall immutable, originals don't move. 9 invariant tests green (incl.
  `ddt_guard_no_new_slivers`), full suite 213/0. Gate tool `tools/ddt_gate.cpp [chart|analytic] [minGain]`
  + `tools/plot_ddt.py`.
  - **Units bug fixed:** normals were computed as XY(grid-units)/Z(metres) → ABN was tiny/scale-dependent.
    Fix: z·unitsPerMeter. Now physical (analytic 1.39, harbour 130.7).
  - **Guard eliminated sliver debt COMPLETELY:** even minGain=0 → slivers <10° +0 (was +3154). Default
    minGain=0.01: New York harbour 77 flips at steep slope/channel edge, ABN −2.3%; analytic 3 flips, −5.2%.
  - Gates: `gates/084_ddt_real_ny{,_channel}.png`, `_channel_g003.png` (threshold comparison), `_analytic.png`.
    JOURNEY §57. NO COMMIT — waiting for author threshold review (warmer/colder by picture).
- **(B) Direction term — DONE, effect modest.** `alignWeight·coherence·(1−alignment(diagonal,
  perp-gradient))` added to score. Sign verified (theta+90=along-isobath). meanAlign of diagonals grows
  0.309→0.314 (w=0.05); guard +0 slivers at any weight. ABN already provides the main alignment — term
  adds moderately. Default alignWeight=0. Gates `_dir`. JOURNEY §57(B). Pending author review: which
  weight as default.
- **(Next) After weight review:** (C) timing — integrate pass into pipeline (after CDT, before densify;
  repeat after thalweg-break-edges 083). Record call location. NOT part of delaunayConstrained core.
- **(D) BASELINE measured — `tools/channel_probe.cpp` (2026-06-23, NOT committed).** Measured on synthetic
  (201×201, world 0..1000), against TRUE axis `x=520+120·sin(0.0055·y)`. Skeptic hand-check matched
  (y=860: axis_x≈400.0, truth 29.48). **This is the "BEFORE" for (D) — what we measure the fix against.**
  - **Channel bed depth:** along axis 14.4 m (y≈20) → 31.6 m (y≈980); trough +9 m above slope;
    contour step 5 m.
  - **Surface under-dives (terraces at bracketing contour):** naive surplus(truth−surface)
    **mean +1.20 m, max +2.87 m**; **geomorph WORSE — mean +1.44, max +3.03** (aniso-smoothing pulls UP
    from bed; direct confirmation of 063). Where true bed is between levels (16 m with contours 15/20) —
    surface is a flat terrace on the shallow contour.
  - **High edges TRANSVERSE (main issue):** axis crossed by **238** edges, of which **229 "transverse"**
    (>45° to tangent); hanging above bed: **>1 m — 101 edges, >3 m — 8**. Worst **deficit 3.67 m @
    (523,567), angle 86°** (20-m contour edge bridges 24-m bed). Look here in `/view`.
  - **Conclusion:** channel is mostly captured (median ~1 m < 5-m step, expected for P1), but terraces +
    holds ~230 transverse bridges (8 high) + geomorph doesn't help. Goal (D): bed vertex on axis (083 D)
    removes bridges AND terrace; `transverseCrossCount` 238/"high" 8 → 0 — gate number.

## Clean-room / invariants
- Published criterion only (Dyn-Levin-Rippa ABN; Rippa 1992) — formula, not code. EXACT predicates
  (orient2d) for convexity/flip legality; cost (normal angles) — double after topology is fixed (like
  041/055). Original vertices immutable; constrained immutable. This is data-dependent triangulation —
  already accepted in DECISIONS (055). Do NOT touch cdt/dcel/predicates core (only call orient2d).

## Author clarification (2026-06-23): direction + breakline, not just ABN
ABN (smoothness) — half the story. The other half — ALIGNING THE DIAGONAL WITH GRADIENT/FEATURE DIRECTION
(author's idea: "under a quay the diagonals should be along the wall"). Literature: anisotropic feature-aligned
triangulation by METRIC (depth Hessian / gradient structure-tensor) — eigenvectors define direction, edges
along low curvature (along isobath/channel/wall). Refined criterion:
- **score(diagonal) = w1·ABN(normal jump) + w2·alignment(diagonal, feature-direction)**, feature-direction
  = gradient perpendicular (minor eigenvector of structure-tensor from anisotropy.h) OR tangent of nearest
  breakline (wall/contour). Flip to better score.
- **Breakline case (quay/wall):** Hessian is sharply anisotropic across the wall → diagonals of adjacent
  quads ALONG the wall. Wall already constrained (not flipped); align adjacent quads.
- **HODT-bound (critical — otherwise conflicts with 077!):** allow departure from Delaunay WITHIN LIMITS
  (Higher-Order Delaunay, order k) — feature-alignment WITHOUT introducing slivers. Literature honestly:
  pure DDT creates slivers. Test: after pass min-angle does not drop below threshold (no new slivers) WHILE
  alignment improves.
- Sources (add to existing): Huang (Hessian metric for anisotropic adaptation); Gudmundsson/van
  Kreveld/Speckmann — Higher-Order Delaunay Triangulations (DDT without slivers); Alboul et al. (anisotropic DDT).

## Sliver policy on flip (author ideas, 2026-06-23) — reconcile 077↔084
IMPORTANT (project rule): constrained edges = ONLY real chart features (contours/coastlines/walls). Never
"protect" an internal edge with a constraint to preserve alignment — this is FORBIDDEN and unnecessary.

Two author answers to the apparent DDT↔slivers conflict:
1. **Guard (default):** don’t flip if resulting triangles have min-angle below threshold (exact predicate).
   BUT — min-angle does NOT penalize thinness ALONG a feature (Rippa 1992: a thin triangle along a channel/
   wall is GOOD). Guard only blocks OBLIQUE (not-along-feature) slivers.
2. **Kill (fallback) — and it does NOT undo alignment.** If an oblique sliver has formed and the location is
   a feature, the sliver-killer (077) inserts vertex F ON THE FEATURE AXIS (channel bed) with correct depth.
   This CHANGES the point set: endpoints of the bridging diagonal (bank tops L,R) stop being Delaunay
   neighbors (F is in their empty circle) → transverse diagonal physically cannot return; fan of edges to bed
   F forms and surface dives to F. No constraint protection needed — the insertion itself anchors the channel.

**Consequence for 077 (direction-aware sliver):** make the "bad sliver" definition direction-dependent —
a thin spanning face is bad ONLY if its long axis is NOT along the local feature (structure-tensor/gradient);
elongated along wall/channel — a good anisotropic face, do NOT touch. Otherwise 077 will kill exactly what
084 creates. New sub-task for 077 (or part of 084). Source: Rippa (1992), SIAM JNA 29:257–270.

**CONVERGENCE (key):** at feature locations (channel/quay) diagonal flip (084) = sliver kill (077) =
thalweg bed vertex insertion (083) — ONE operation: vertex on feature axis with correct depth. No conflict;
guard (point 1) needed only for "empty" oblique slivers without feature. The 083/084/077 node reduces to one.

## Verdict (2026-07-18, backlog review — fold)

CLOSED as measured + absorbed. The channel half was measured: diagonal swap does NOT fix the
channel (JOURNEY §61), and this task's own CONVERGENCE paragraph already reduced flip (084) =
directional sliver kill (077) = bed-vertex insertion (083) to ONE operation — "vertex on feature
axis with correct depth" — which is exactly #139's subject (bridge faces at the channel entrance).
The non-feature half (generic DDT for slope smoothness) has no measured demand; the #131
scoreboard's per-category dihedral rows are the промер that would revive it. 077 keeps the
direction-aware sliver definition note recorded there.
