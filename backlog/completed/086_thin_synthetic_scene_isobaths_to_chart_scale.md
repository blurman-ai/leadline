# 086 — Thin the SYNTHETIC scene's isobaths to chart scale (honest sparse fixture)

> ✅ **DONE 2026-07-02 — visual gate accepted by author.** Shipped & committed: `contour_generalize.{h,cpp}`
> (Douglas-Peucker thinning, 67bbbc3) + pointwise Chaikin corner-smoothing baked into the synthetic test
> chart (d27f457). Headline by region on generalized 1:5000 input: channel **+19.7** / bank **+30.7** / wall
> **+12.3** (geomorph pays off per-feature; global −12.4 is a slope-averaging artifact). Wall k-ring barrier
> bug found & fixed (JOURNEY §60). **Supersedes the "Not committed" notes below.** Diagnose: `contour_density
> <denom>`; `/view` `map/contours` (smoothed) vs `map/contours-raw`.

**What & scope.** Generalize (Douglas-Peucker) the isobaths extracted from the **synthetic
analytic seabed only**, so the demo fixture is as sparse as a real chart instead of over-dense
(currently a vertex per truth-grid cell, ~5 m). **Real ENC/EMODnet charts are already
cartographer-generalized and are NOT touched by this task.** Purpose: make the geomorph-vs-naive
headline and the naive↔geomorph visual gate *honest* — on over-dense input there is no gap to
densify, so naive P1 is already near-perfect and geomorph has nothing to win (this is part of the
063 "naive not beaten" artifact). It is a controlled fixture with exact truth, made to resemble the
real sparse-chart task.

- Stage: 1 (ingest / sparse-source) — but affects stage 4 (surface/validation)
- Module: INGEST (chart / contour_extract)
- Complexity: medium
- Status: wip
- Opened: 2026-06-23 (author skepticism while reviewing triangulation; JOURNEY §58)
- Start date: 2026-06-23
- Related: **063** (explains "naive not beaten" from unexpected angle), 033/038 (headline metrics)
- Depends on: contour_extract (exists), readChart/writeChart (exists)

## Fact (measured, JOURNEY §58)

Demo builds marching squares contours from analytical seabed → vertex in EVERY grid cell. `contour_density`:

| input | median edge | spread |
|---|---|---|
| synthetic (demo) | **5.0 m** (= truth-grid step), almost no variance | 0–6.6 |
| ENC harbor (NOAA S-57) | ~5–16 m | 1.7–250 (denser on curves) |
| EMODnet | ~62 m | up to ~130 |

Real isobaths are generalized for scale: segment length/vertex density ≳ **0.3 mm at map scale**
(IHO for ENC; see GLOSSARY "Isobath generalization"), shape simplified by Douglas-Peucker — denser on curves, sparser on straight sections. Synthetic is both over-dense (median 5 m vs 15–60 m for real charts) and unnaturally UNIFORM.

## Why this matters (connection to 063)

The project's essence (BRIEF) — "densify isobaths **between** charted contours". With vertex spacing of 5 m, contours almost sample the surface → the densify task is degenerate, naive P1 is already close to truth, **geomorph/CT have nowhere to gain**.
Part of conclusion 063 "naive P1 not beaten" is an artifact of an easy task on over-dense input, not weakness of geomorph.
Honest measurement of geomorph's role is only possible on generalized (sparse) contours.

## What to do

- Thin synthetic contours **to target map scale** before triangulation: Douglas-Peucker with tolerance
  ε = (0.3…0.5 mm) × scale denominator (parameter; e.g., 1:50k → ε≈15 m). Apply to `Contour.segments`
  (stitch into polylines → simplify → return segments), not to soundings.
- **Two steps (DECISIONS 2026-06-27):** (a) DP thinning = CHOOSING A SUBSET of original vertices (keeps
  existing points, no new points); (b) pointwise Chaikin **corner-smoothing** rounds corners sharper than
  120° by adding cut points snapped to the integer grid (constructed points — predicates stay exact). This
  is FABRICATION of the synthetic test chart (made to resemble a real chart's smooth isobaths), NOT a
  pipeline op; soundings/walls stay exact, real ENC contours are never touched.
- Target scale parameter — in `ChartBuildOptions` (e.g., `double targetScaleDenom = 0`; 0 = no
  generalization, backward compatibility).
- Re-measure `contour_density` on generalized synthetic — median should fall into real chart corridor.
- Run headline (naive vs geomorph) on generalized input — test hypothesis §58 that on sparse
  contours geomorph stops hopelessly losing.

## Gate + test (canon: both image and invariant)

- **Gate (/view):** demo contours after generalization look like a real chart — thinned (sparse, denser on
  curves) AND corner-smoothed (no marching-squares spikes/acute angles; rounded like spline isobaths).
  Naive↔geomorph on this input — geomorph should come alive.
- **Invariant tests:** (1a) DP-thinned (smoothing OFF) contour vertices ∈ original set (0 new points);
  (1b) with corner-smoothing ON, no corner sharper than 120° remains, added points are integer-grid
  (predicates exact) and endpoints are fixed; (2) on straight contour Douglas-Peucker leaves 2 endpoints;
  (3) median edge after ε≈15 m falls into [10,20] m; (4) vertex count of the THINNING step monotonically
  decreases with increasing ε.

## Do NOT do

- Corner-smoothing is for the SYNTHETIC test chart only (DECISIONS 2026-06-27): it constructs points, so
  never apply it inside the PIPELINE (densification between contours stays subset / strictly on a
  constrained edge) nor to REAL ENC contours (already generalized). Do not touch soundings and walls. Keep
  the bracket invariant: a smoothed vertex must stay between adjacent levels (verified ≤18 mm off isobath,
  levels 5 m apart).

## Data / tool

Measurement: `tools/contour_density.cpp` (no argument — raw synthetic; number = scale denominator → generalization;
`*.chart` file — readChart of real). Sources for cartographic rules: GLOSSARY "Isobath generalization" (IHO S-4;
Douglas-Peucker 1973; Skopeliti & Tsoulos 2021).

---

## Done (2026-06-23)

- **Module `contour_generalize.{h,cpp}`:** stitching unordered marching-squares segments into polylines (crossing endpoints exactly match) → Douglas-Peucker → back to segments. Perpendicular computed **exactly in `__int128`**
  (cross² vs eps²·len²), no floating-point predicate. DP keeps subset of original vertices — clean-room
  originals-exact preserved.
- **`ChartBuildOptions.targetScaleDenom`** (0 = no generalization, backward compatibility) + branch in `buildSparseChart`
  (ε[grid] = 0.3 mm × denominator × units/m). Applied only to synthetic; real ENC untouched.
- **`buildStage4Mesh(truth, targetScaleDenom=0)`** + `headline_gate <denom>` + `contour_density <denom>` —
  reproducible hypothesis run.
- **Invariant tests** (`tests/contour_generalize_test.cpp`, all green): (1) vertices ∈ original set;
  (2) straight → 2 endpoints; (3) [corrected, see below]; (4) monotonicity in ε.

## Finding: invariant (3) and hypothesis §58 NOT confirmed as stated

**(3) rewritten.** Measurement on smooth analytical seabed: median edge jumps **5 m (raw) → 30+ m (any noticeable ε)** with discontinuity — no gap [10,20] m. Reason: on smooth arc of radius R, spacing with tolerance ε ≈ √(8Rε);
for median 15 m need ε≈0.1 m (barely thins). Real ENC gives 5–16 m due to fine "jitter" in isobaths,
which analytical data lacks. Test (3) → median in real chart corridor **[15,80] m** + emerging spread
**p75/p25 ≥ 2** (dense on curves, sparse on straight) at 1:5000. Agreed with author.

**Contour mechanism verified (gen_probe):** midpoint of each segment stays at its level (median
deviation at 1:5000 — 0.04–0.06 m), no false chords across domain; "max 4.4 m" sits on wall itself and
matches raw input (wall step). Generalization does NOT break contours.

**HEADLINE VERDICT WITHDRAWN — I rushed again (memory: suspect-own-implementation-first).** I ran
headline and declared "hypothesis §58 refuted, geomorph not worth it" — that is, buried author's idea on
numbers from my unverified wrapper. This repeats yesterday's sliver trap. Raw numbers (for record, NOT
conclusion): raw synthetic reduct +1.65%, synthetic 1:5000 −30.6%, real ENC −15.8%. But `wall −55%` on
generalized input is a red flag that **I** broke geometry at wall (generalized contour edge,
probably **crosses wall break-line** — edge-edge that Stage 1 doesn't hold, BRIEF §8). This is about my
possible bug, not about geomorph's role.

**CHECK BEFORE ANY CONCLUSION:** (1) do generalized contour edges cross the wall; (2) where wall-
regression comes from. Only then — what headline says. No judgment on geomorph before this.

### Dug out (tracing outliers by id, author's advice)

Wall regression = two mechanisms, both MY bugs, not about geomorph:
1. **±7 m — measurement exactly on wall seam** (x=770): at discontinuity `locateFace` returns face on different sides
   (running hint), z jumps by `wallStep`; `wallBaryDepth` grabs far side. Edge-edge with wall
   checked — 0 intersections. Excluding seam: wall reduct −55%→−42%.
2. **−4 m — my generalization created sliver**: level-10 contour nearly parallel to wall (x≈767), DP collapsed
   vertices y=276..520 into one edge 244 m (id 1697→1698) → CDT-sliver 244×18 m (vertex 686) → aniso=6.27 vs
   truth 10.39. Sliver pathology §45–50/077–080, triggered by my over-simplification near wall.

**Fix (chosen): protect vertices near break-lines.** Contour vertices within ~25 m of wall — anchor for DP (not
simplified). Exact integer point↔segment distance (__int128). `ChartBuildOptions.protectLines`
set by caller before build. Wall reduct −55% → **+12.3%** (= raw input), sliver gone.

### Headline results by region (generalized 1:5000 + protection)

| region | reduct% |
|---|---|
| channel | **+19.7** geomorph better |
| bank | **+30.7** geomorph better |
| wall | **+12.3** geomorph better |
| slope | −37.7 (bulk 0.06/0.11 m — both near-perfect; 1.14% slivers) |
| **global** | −12.4 (dragged by slope = 78% nodes) |

**geomorph pays for itself on ALL features** (channel/bank/wall). Global minus is averaging artifact: smooth
slope gives 78% nodes, geomorph by design doesn't gain there (§58/063). My early conclusion "geo doesn't pay" withdrawn:
must measure by region, not global RMSE.

**Remainder (not geomorph bug):** ~1.14% slope nodes — slivers from long DP-edges OUTSIDE wall zone. Cleaned by
sliver machinery (077–080) or smarter generalization. Does not affect geomorph role.

### Root wall bug found and fixed (JOURNEY §60)

Author's method — trace outlier to geometry via id logs (memory [[instrument-to-see-mismatch]]).
Cross-profile showed: z-double correct, but beyond wall (back side) geomorph flies +2 m. k-ring dump:
`kRingNodes` blocked only wall-wall edges, and MLS-stencil **jumped gap through wall nodes**
(back → wall-node → water, 17/34 nodes ended up on wrong, water side) → fit pulled toward depth.

**Fix:** wall nodes — barrier for k-ring (flag `blockWalls`, `AnisoField.wallNode`), enabled ONLY in
depth paths (`vertexCorrection`); curvature/membership — no barrier (else false "bank" at wall). Back overshoot eliminated (+2.0 → +0.001 m), wall off-seam reduct +31.8% → +33.4%. All 228 tests green.

## Remaining

- **Gate /view** on generalized input (visual acceptance) — NOT passed.
- (opt.) undersampling water at wall (node z=10 vs truth 11.3) — separate wall-node depth resolution.
- (opt.) finish slope slivers from long edges outside walls.
- Not committed (awaiting command).

## Remaining

- **Gate (/view) — BUILT, awaiting author eyeball (2026-06-27).** Added `emitRawContours` +
  `map/contours-raw` layer (un-generalized contours, dim `#6b8aa0`) under bright `map/contours` (kept
  subset) so the thinning is visible side by side. Tuned ε: denom 6250→**3125** (ε≈0.94 m) per author
  ("на поворотах слишком выбрасывает"). Original grid = `dem/true bottom`; soundings grid =
  `map/soundings`/pits/banks (all pre-existing). Viewer wiring documented in `docs/VIEWER.md`.

- **Sharp-angle finding (author shift-click, 2026-06-27).** Author: one isobath has an acute angle that
  doesn't occur on charts. Measured (added `reportAngles`/`reportJunctions` to `tools/contour_density`):
  worst deflection 107–115° is **already in the raw marching-squares contour** (present at denom=4,
  pre-DP; DP only slightly sharpens it). **Not** a stitch bug — zero degree>2 junctions, so the walk has
  no branch choice. Root cause: marching-squares spikes/sinuosity where a level grazes a feature
  (channel thalweg at lvl 20).

- **DEAD END (reverted): deflection-based vertex drop.** Tried dropping kept vertices with deflection
  >60° (exact `__int128` angle test, pure subset). Cascades: a coarsely-sampled tight curve has >60° at
  every step → lvl 15 60→26 segs, **lvl 20 31→1 (contour destroyed)**. Angle can't tell spike from tight
  curve. Reverted all pipeline changes (`generalizeContour`/`ChartBuildOptions`/`stage4` back to before).

- **Framing correction (author, 2026-06-27).** The chart-like / no-sharp-angles requirement is on the
  **SYNTHETIC TEST CHART** synthesized from the DEM (the CDT input, a faithful stand-in for a real
  generalized chart), because upscale is later compared against the DEM. So smoothing is **baked into the
  test chart**, not a display gimmick and not aimed at the upscale-output isobaths. (I first chased the
  wrong object — display-only smoothing — and got steered back.)

- **Fix shipped: pointwise Chaikin corner-cutting BAKED into the test chart** (DECISIONS 2026-06-27).
  `generalizeContour(..., smoothCorners)` → after DP, replace only vertices with deflection >60° by two
  ¼-cut points snapped to integer grid (predicates exact); `ChartBuildOptions.smoothContourCorners`,
  enabled in `buildStage4Mesh`. Points added ONLY at sharp corners: lvl 10/15/20 **+2/+3/+2 verts**
  (not ×8). Angles: worst 81/70/115° → **51/57/58°, 0 sharp** everywhere, no contour collapse (lvl 20
  31→33). Bracket verified on real DEM: smoothed verts ≤**18 mm** off their isobath (levels 5 m apart).
  All 230 tests green. Removed the throwaway display-only `map/contours-smooth` layer. Changed:
  `contour_generalize.{h,cpp}`, `chart.{h,cpp}`, `stage4.cpp`, `export/viewer_data.cpp`,
  `tools/contour_density.cpp` (diagnostics `reportAngles`/`reportLevelFit`/`reportJunctions`, kept).

- **Remaining:** author eyeball of `/view` (`map/contours` now smooth vs `map/contours-raw`); decide §58
  geomorph-role interpretation. Not committed (awaiting command).
