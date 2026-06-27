# 086 — Generalization of synthetic isobaths to map scale (demo feeds with over-dense input)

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
- **Clean-room / originals-exact invariant:** generalization = CHOOSING A SUBSET of original vertices (Douglas-Peucker
  keeps existing points), NOT shifting and NOT new points. Remaining vertices immutable as before.
- Target scale parameter — in `ChartBuildOptions` (e.g., `double targetScaleDenom = 0`; 0 = no
  generalization, backward compatibility).
- Re-measure `contour_density` on generalized synthetic — median should fall into real chart corridor.
- Run headline (naive vs geomorph) on generalized input — test hypothesis §58 that on sparse
  contours geomorph stops hopelessly losing.

## Gate + test (canon: both image and invariant)

- **Gate (/view):** demo contours after generalization look visually like real chart (sparse, jagged on straight sections, denser on curves) — NOT "grid-smooth". Naive↔geomorph on this input — geomorph should come alive.
- **Invariant tests:** (1) all remaining contour vertices ∈ original set (originals-exact, 0 new
  points); (2) on straight contour Douglas-Peucker leaves 2 endpoints; (3) median edge after ε≈15 m falls into
  [10,20] m; (4) vertex count monotonically decreases with increasing ε.

## Do NOT do

- Do not shift or "smooth" vertices (this is geometry shifting — forbidden outside v2-relax; generalization = only
  subset selection). Do not touch soundings and walls. Do not generalize REAL ENC contours (they are already
  generalized — this is only for demo synthetic input).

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

- **Gate (/view):** show demo contours after generalization (sparse, jagged, denser on curves) — NOT
  "grid-smooth"; naive↔geomorph on this input. This is visual acceptance by author.
- Decide with author how to interpret refutation of §58 (open task on geomorph role?).
- Not committed (awaiting command).
