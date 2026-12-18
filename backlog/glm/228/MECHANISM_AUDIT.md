# MECHANISM_AUDIT — #228 placement law 5 vs mode 0

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base `2ed1057`; product default stays `--sched-placement-law 0`; no product surface, #151 invariant or default changed.
> Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw measurement outputs and temporary diagnostic dumps are under `/tmp/opencode/228audit/` (not committed).

## Commands

Build: `cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON && cmake --build build/release`.

Product x-ray (4096 points; `N = 0, 5`):

```
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law N
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

GR4APP12 hidden 30 m / 100 m (32768 points, frozen #216 command; holdout only changes):

```
build/release/crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart \
  --holdout 30 --sample-step 25 --densify-max-depth 0 --variant canonical --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --plot-center 29788.2 35392.4 --holdout-plot plot --holdout-records rec --sched-placement-law N
build/release/iso_quality --chart $DATA/GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 --worst 2 plot
```

GR4 hidden 100 m uses `--holdout 100 --plot-center 30807.4357 36365.4212`; crop
`26807.44,32365.42,34807.44,40365.42`. JP44 hidden 10 m (16384 points, frozen #216/#223 command):

```
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --sched-placement-law N
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 2 plot
```

The reachability counts (inserted point, selected-face centroid, proposal failures), surface probes at a fixed
100×100 world grid, raw unrounded iso segments and mesh dumps were produced by a temporary diagnostic build
that logged the chosen point alongside `InsertCandidate::point`/`centroid` and dumped `TinField` nodes,
triangles and `contourLevel` raw segments; it did not change scheduling, ranking or heights. The committed
tests below reproduce the P1 planar control and the curved positive control with `leadline_tests`.

## 1. Implementation reachability

`--sched-placement-law` reaches the scheduler on every path checked:

- `param_schema.cpp` declares `placementLaw` in `SchedulerParams`; `leadline densify` (`parseSchemaParamArg`) and
  `crossband_bench` (`parseSchemaFlag`) both apply it through `applySurfaceCliParam` into `SurfaceParams.scheduler`.
- `configureHoldoutOptions` copies `args.surface.scheduler` into `StripBenchOptions::schedulerParams`;
  `buildScheduledMesh` calls `buildCanonicalSurface(heldChart, opts.schedulerParams)`; the output dump used by
  the hidden bench is `canonicalMesh(heldChart, surf)`.
- `buildCanonicalSurface` builds `ChartEvidence(chart, in, params)` and `InsertScheduler(in, selectSources(...), chart, params)`.
  `selectSources` only filters `earsOnly`/`coarseOnly`; it does not touch `placementLaw`.
- In `insert_generators.cpp`, modes 4/5 call `proposeCoarseHybrid`; mode 5 selects via `choosePlacementPoint`
  → `chooseCavityPoint`. Modes 4/5 leave flat-ear and closed-pocket paths on their default points (mode 1–3
  only route ears through the law; pockets always use their seed).
- `--no-sched-profile` parses to `profileSpanning = false`; it does **not** disable the flat-ear path, whose
  `earHeight` still uses Hormann strip profile (`proposeEar` / `earCandidate`). That matters for the P1 control
  in §2.

### Inserted-point and mesh diffs (equal budget in every arm)

| site | budget | N0 kinds (coarse/ear/pocket) | N5 kinds | N5 moved coarse | law-point vs face-centroid offset mean / p50 / p95 / max (m) | equal free coordinates | equal triangles | product iso |
|---|---:|---|---|---|---:|---:|---:|---|
| GR4 hidden 30 m | 32768 | 32397 / 369 / 2 | 32398 / 368 / 2 | 32203 / 32398 (99.4%) | 130.6 / 80.1 / 404.2 / 6454.3 | 375 / 32768 (23 also same z) | 62462 / 150069 (41.6%) | — |
| GR4 hidden 100 m | 32768 | 32609 / 157 / 2 | 32608 / 158 / 2 | 32395 / 32608 (99.3%) | 127.7 / 72.5 / 405.5 / 6454.3 | 159 / 32768 (19 also same z) | 65565 / 147193 (44.5%) | — |
| JP44 hidden 10 m | 16384 | 16329 / 25 / 30 | 16343 / 25 / 16 | 16041 / 16343 (98.2%) | 76.4 / 25.6 / 303.0 / 4872.5 | 49 / 16384 (18 also same z) | 14933 / 61641 (24.2%) | — |
| GR4 x-ray | 4096 | 4087 / 9 / 0 | 4087 / 9 / 0 | 4012 / 4087 (98.2%) | 173.6 / 81.2 / 654.6 / 5672.4 | 8 / 4096 (audit log coords) | not dumped | sha differs; 110854 / 360133 iso lines differ |
| JP44 x-ray | 4096 | 3964 / 32 / 100 | 4039 / 31 / 26 | 3954 / 4039 (97.9%) | 38.9 / 14.6 / 144.6 / 1461.5 | 68 / 4096 | not dumped | sha differs |
| GR3 x-ray | 4096 | 4069 / 23 / 4 | 4070 / 22 / 4 | 3974 / 4070 (97.6%) | 115.0 / 64.5 / 301.9 / 12558.3 | 57 / 4096 | not dumped | sha differs |

Offset bins for the moved N5 coarse points (<10 m / 10–100 m / ≥100 m): GR4 h30 1296 / 18444 / 12658;
GR4 h100 1611 / 19178 / 11819; JP44 h10 3700 / 9525 / 3118; GR4 x-ray 289 / 1963 / 1835; JP44 x-ray
1583 / 2082 / 374; GR3 x-ray 299 / 2393 / 1378. The law does not make a point jitter; it moves points by
tens to hundreds of metres inside the selected face, and the resulting insertion order diverges. The first
356 inserted records are identical on GR4 h30 (the leading flat ears); record 356 is `coarse_face` in both
arms but on different owner faces: N0 `owner=72634` at `(37054.2, 51764.8, z=100)`, N5 `owner=68368` at
`(36956.1, 22858.6, z=477)`. Of 32768 inserted records, only 29 differ in kind; the rest differ in point or
order.

Triangle connectivity changes, not only point positions inside one fixed split: 58.4% (GR4 h30), 55.5%
(GR4 h100) and 75.8% (JP44 h10) of final triangles are absent from the other arm. Even the 356/375 points
that share coordinates after 32768 insertions mostly carry different relaxed heights (only 23/32768 share
both coordinate and depth on GR4 h30).

### Eligibility, spacing and proposal failures

Mode 0 proposes a centroid on every face passing the legacy need gate; mode 5's hybrid point search can fail
and then returns an empty `Proposal`:

| site | arm | generated | invalidated | regenerated | rej_spacing | rej_sounding_guard | rej_land | rej_bracket | hybrid calls / lawPointFail / lawNeedFail |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| GR4 h30 | 0 | 450783 | 305766 | 192236 | 6285 | 10701 | 6 | 41 | — |
| GR4 h30 | 5 | 560222 | 415400 | 161291 | 5618 | 10407 | 6 | 222 | 575067 / 6934 / 0 |
| GR4 h100 | 0 | 426197 | 285664 | 183965 | 7094 | 7626 | 6 | 47 | — |
| GR4 h100 | 5 | 535269 | 394848 | 151661 | 5680 | 7557 | 6 | 175 | 552006 / 8586 / 1 |
| JP44 h10 | 0 | 102035 | 76411 | 45216 | 41269 | 2485 | 2151 | 413 | — |
| JP44 h10 | 5 | 135990 | 106599 | 38419 | 5700 | 2635 | 3384 | 496 | 204431 / 54837 / 18 |
| GR4 xray | 0 | 66143 | 25225 | 13860 | 20710 | 4336 | 1 | 0 | — |
| GR4 xray | 5 | 80689 | 35855 | 13498 | 3758 | 4417 | 1 | 0 | 98510 / 14516 / 0 |
| JP44 xray | 0 | 33607 | 17933 | 10300 | 14879 | 1975 | 1791 | 49 | — |
| JP44 xray | 5 | 42761 | 24655 | 9221 | 2655 | 1879 | 1765 | 53 | 63839 / 15848 / 5 |
| GR3 xray | 0 | 83287 | 28870 | 15266 | 33006 | 6717 | 164 | 0 | — |
| GR3 xray | 5 | 98270 | 38864 | 14259 | 7721 | 6646 | 152 | 0 | 133506 / 28164 / 2 |

`lawPointFail` is 1.2% of hybrid proposals on GR4 h30, 1.6% on GR4 h100, **26.8% on JP44 h10**, and
14.7% / 24.8% / 21.1% on the GR4 / JP44 / GR3 product x-rays. Inside the law candidate grid, GR4 h30 N5 logged 22 405 627 usable candidate points,
4 941 549 spacing rejects and 6 054 682 inside-triangle rejects (duplicates 15 465 564); JP44 h10 N5 logged
4 038 391 usable, 5 781 667 spacing, 2 062 401 inside. `lawPointUsable` rejects candidates within
`law.spacingM` of a face corner before the scheduler's own spacing grid runs. On failure `proposeCoarseHybrid`
returns `Proposal{}` (lines 1065–1082), so the face is silently dropped instead of falling back to the
centroid; this is a real implementation discrepancy in the hybrid path, because mode 0 would still offer its
centroid candidate and let `InsertScheduler::validate` decide spacing.

A second hybrid discrepancy: `proposeCoarseHybrid` measures `lawNeed` at `lawPoint` and `finishCoarse` builds
the candidate from that `Need`, so `priority`, `targetM`, `spacingM` and the profile/defect payload are
computed at the moved point. With `--no-sched-profile` on GR4 h30, coarse `benefitM` is 0 and the queue orders
equal-rank coarse faces by priority/ratio; the moved point therefore changes the face-selection order as well
as the point inside a face (the step-356 different-owner insertion above is that effect). The diagnostic
hybrids as implemented are not "same chosen face order, only a different interior point".

## 2. P1 invariance and surface-height mechanism

**Exact local statement.** For one triangle `T=(A,B,C)` with any vertex heights, the P1 interpolant is an
affine function `f`. Inserting a strictly interior point `P` with `z_P=f(P)` gives three subtriangles on the
same plane; the P1 surface is geometrically unchanged for any `P`. A controlled planar chart (two straight
parallel contour edges, vertices coplanar) with `--sched-coarse-only --no-sched-profile` and no local relax
confirms this: mode 0 vs 5 inserted 13 vs 28 points with different point sets, yet the fixed-probe surface
difference is `max 3.55e-15` and raw level-15 iso geometry differs by `max 1.14e-13 m`.

**Limit of the statement on the live TIN.** Four stages sit between the theorem and the measured isobath:

1. **Free-edge Lawson flips change the P1 surface on a curved TIN.** The insertion splits one face, then
   `legalizeStar` flips free edges. Across an edge shared by non-coplanar original faces, the new diagonal can
   join a point in one plane to a vertex off that plane; the P1 interpolant changes. A temporary real-chart
   probe with `p1check` (GR4 h30, budget 2000, coarse-only, no profile, no relax) found inserted-node heights
   differing from the original base P1 mesh at their own coordinates for 1387/2000 (law 0) and 1317/2000
   (law 5) points, max deviations 80.2 m and 120.2 m. On the curved synthetic chart, law 0 vs 5 with profile
   off and no relax still changes surface at probes by max 0.58 m and iso-15 geometry by 17.1 m. This is a
   real placement effect through future triangulation, not a height-height bug.
2. **Non-barycentric height evidence exists in four independent places.** The strip profile
   (`profileSpanning`/Dean-Hormann), flat-ear Hormann profile (`earHeight` is still active with
   `--no-sched-profile`), closed-pocket derivative continuation, and the local QP/relaxer/tension height
   solve all write heights that differ from P1. Moving a point changes both the evaluated profile coordinate
   and the relaxation stencil.
3. **Face selection/order is not held fixed.** Hybrid 5 changes candidate payload and the child faces'
   priorities/benefits; insertion order diverges after the leading ears (step 356 above). Different seeds
   then change the entire subsequent mesh even where the point law itself was not reapplied.
4. **Measurement can see only a crop or a level set.** A local surface change away from the measured depth,
   or outside the crop's emitted segment midpoints, is invisible to the metric. Two configurations can even
   produce identical raw iso segments at one level while differing strongly at other depths.

### Controlled stage matrix, GR4 hidden 30 m, budget 4096, coarse-only, same probes

Fixed 100×100 world probe grid (0..37435 × 0..54123 m); `both` enables profile + QP local relax.

| stage (profile / QP) | surface probe Δz mean / p95 / max (m) | probes >1e-3 | raw iso common / total | worst raw iso deviation | recon_br mean N0 → N5 (m) |
|---|---:|---:|---|---:|---:|
| off / off | 1.719 / 8.508 / 49.01 (max at 2268.8, 21867.9) | 5085 / 9592 | 10616 / 10790–10785 | 124.4 m | 131.116 → 131.084 |
| profile / off | 1.181 / 6.454 / 61.05 (max at 1134.4, 13667.4) | 3665 / 9592 | 10729 / 10762–10764 | 95.04 m | 131.083 → 131.082 |
| off / QP | 2.553 / 12.00 / 143.47 (max at 16637.8, 35535.3) | 5411 / 9592 | 10600 / 10798–10789 | 113.3 m | 131.116 → 131.087 |
| profile / QP | 1.728 / 9.626 / 91.82 (max at 33275.6, 25694.8) | 2852 / 9592 | 10767 / 10767 (all equal) | ~7e-12 m | 131.073 → 131.073 |

The `profile / QP` row is the fourth mechanism: although the full surface differs by up to 91.8 m at probes,
the hidden-30 raw iso set is identical in both arms (10 767/10 767 segments) at this budget, so an
isobath-only instrument reports the same story while the surface is different. The product canonical tension
path (no local relax, `buildSurface(..., Canonical, ...)`, curved synthetic chart, budget 100) also moves:
law 0 vs 5 gives tension heights non-P1 16/17 vs 30/33, iso-15 geometry `max 45.95/45.07 m`, surface probes
`mean 0.2446 / max 0.6697 m` over 441 probes. Thus the mechanism includes the height solve, not the barycentric
splat alone.

### Actual full-budget surface numbers (not only iso metrics)

| site | fixed probes comparable | surface Δz mean / p50 / p95 / max (m) | probes >1e-6 | raw iso segments common / total | worst raw-iso deviation |
|---|---:|---|---:|---|---:|
| GR4 hidden 30 m | 9592 | 1.742 / 0.366 / 7.341 / 83.28 | 6551 | 8701 / 11104–11086 | 81.55 m |
| GR4 hidden 100 m | 9579 | 1.831 / 0.455 / 7.735 / 71.58 | 6591 | 60 / 4429–4548 | 597.8 m |
| JP44 hidden 10 m | 5795 | 0.0663 / 0.0163 / 0.302 / 2.372 | 3967 | 408 / 945–989 | 869.3 m |

JP44 hidden 10 m sampled along the hidden reference lines gives surface Δz mean 0.0959 / p95 0.484 / max
3.071 m (n=7074; 3661 samples >1e-6). These changes are present even where the crop's local iso segments
look unchanged.

## 3. Instrument audit

### What each metric computes

- `recon_br` (hidden bench): samples the **reconstruction** at 25 m arc length, tests each sample inside the
  bracketing rung strip (`insideBracket`, reach 259 m on GR4 h30), and reports nearest distance to the full
  hidden reference; both the sample positions and the bracketed population `recon_br_n` change when the
  reconstruction changes (21792 vs 21809 here). `recon_un` is the unbracketed remainder.
- `ref_sample_hash` / `ref_br_n`: hash of fixed reference-line sample positions classified against the
  bracketing rungs. It is derived from truth and reach, so it is identical across arms by construction; it
  certifies the fixed reference sample, not reconstruction agreement. It is 10271 / `99d30ddb77745eb3` on
  GR4 h30 for every arm.
- `unexc50` / `maxUnexc10` (iso_quality chart+holdout mode): turns of the stitched line resampled at 10 m,
  with breaks >50° and unexcused only when no source-rung break reach excuses them (#199); `maxUnexc10` is the
  worst unexcused turn. These are turn counts/angles, not positional distances: identical values can occur
  for different lines, and the crop/bbox decides which RECON segments enter.
- `local ref->rec`: every 25 m along windowed REF segments to the nearest RECON segment. It fixes the
  reference sampling but still depends on which REF/RECON segments the crop window keeps.
- Plot windowing (`holdoutPlotWindow` / `emitPlotSegments`) keeps segments whose **midpoint** is inside the
  1600 m square; `iso_quality --bbox` then keeps only RECON segments whose **both endpoints** are inside the
  box. Crop A has 216 RECON segments in the window and 214 after the corner test; crop B 154 and 153.

### Determinism and stale/cached output

Fresh output paths were used for every arm. Repeated runs of mode 0 reproduce `#223` exactly
(`recon_br_n=21792`, mean 130.635, p95 628.749); repeated mode-5 runs reproduce 21809 / 130.738 / 625.728.
The two same-mode audit dumps agree in inserted count, generated/invalidated/regenerated counts and iso
geometry; no cached file or cross-arm file was reused. Every run reports `inserted == budget` and
`dangling_interior_ends=0 isobath_on_land=0`.

### GR4 hidden 30 m: crop A, crop B, larger boxes and full chart

| view / arm | REF/RECON segs | RECON sampleHash | unexc50 | maxUnexc10 | local ref→rec n / mean / p95 / max (m) | REF–RECON proper crossings | worst turn10 coordinate |
|---|---|---:|---:|---:|---|---:|---|
| crop A (`28988.20,34592.40,30588.20,36192.40`) N0 | 117 / 214 | `6df76bfc0a4b03b7` | 1 | 62.90° | 322 / 15.873 / 34.274 / 132.506 | 26 | 62.90° at (29177.626, 36008.627) |
| crop A N5 | 117 / 214 | `6df76bfc0a4b03b7` | 1 | 62.90° | 322 / 15.873 / 34.274 / 132.506 | 26 | 62.90° at (29177.626, 36008.627) |
| crop B (`30019.563,36471.873,31619.563,38071.873`) N0 | 52 / 153 | `3a7fc31c312e1d98` | 3 | 67.30° | 151 / 12.728 / 34.529 / 53.656 | 14 | 67.30° at (30312.498, 37440.030) |
| crop B N5 | 52 / 153 | `3a7fc31c312e1d98` | 3 | 67.30° | 151 / 12.728 / 34.529 / 53.656 | 14 | 67.30° at (30312.498, 37440.030) |
| box C (`26807.44,32365.42,34807.44,40365.42`) N0 | 465 / 1342 | — | — | — | 1399 / 15.881 / 43.655 / 93.948 | — | — |
| box C N5 | 465 / 1341 | — | — | — | 1399 / 15.555 / 42.512 / 93.948 | — | — |
| full chart N0 | 4380 / 11102 | `baccec11cac32592` | 289 | 146.30° | 13382 / 22.616 / 71.879 / 286.378 | 959 | 146.30° at (17341.775, 26253.096) |
| full chart N5 | 4380 / 11085 | `474867fd26e23e2d` | 325 | 135.66° | 13382 / 23.179 / 71.867 / 367.044 | 973 | 135.66° at (36613.671, 45191.367) |

Crops A and B are not hiding a difference by dropping boundary segments: the raw unrounded iso segment sets
inside them are identical (A 216/216 exact; B 154/154 with max deviation 7.3e-12 m), and the windowed plot
files keep all 216 and 154 segments respectively before the iso_quality corner filter reduces them to 214 and
153. The measured **surface** does change inside crop A: at fixed probes in the
crop, 6 of 12 probes differ, max 4.84 m at `(29872.37, 36082.0)` (z 137.80 → 132.97 m); along 267 samples of
the hidden 30 m reference line in the crop the surface difference is exactly 0.0 m. The reason is local: the
faces traversed by the hidden 30 m level in this shallow region are unchanged between arms (changed inserted
nodes in the crop have minimum distance 133 m and median distance 306 m from the reference line), even though
35 vs 36 inserted nodes and their triangulation differ elsewhere in the crop. Crop A/B therefore measure a
locally invariant piece of the hidden line; box C already reveals a small local mean change, and the full
line changes in 2403/2385 segments, with worst deviation 81.55 m and mean 1.84 m (0→5). No changed raw-segment
midpoint lies in crop A or B.

On the full chart, `maxUnexc10` improves slightly for mode 5 (146.30 → 135.66) while `unexc50` worsens
(289 → 325), mean local deviation worsens, and p95 is unchanged; the full bench's `recon_br` mean worsens by
0.10 m while p95 improves by 3.0 m. The crop numbers are true for that window and are not evidence of no
effect.

Only 2.7% (894/32768) of mode-0 free nodes lie within 100 m of the hidden 30 m reference and 2.3% (762) in
mode 5; 50 m: 509 vs 415; 500 m: 6331 vs 6002; 1000 m: 12910 vs 12693. The placement law is mostly active far
from the hidden rung, yet triangulation and relaxation carry the change into the hidden strip on the full
chart.

Other sites: GR4 hidden 100 m raw iso common 60/4429–4548, max deviation 597.8 m; bench `recon_br` 93.264 →
96.624 m (n 10652 → 10824), local full ref→rec 99.820/269.608/523.764 → 103.299/281.885/604.874 m; JP44 hidden
10 m raw iso common 408/945–989, max 869.3 m; bench `recon_br` 144.375 → 143.623 m, p95 520.758 → 537.578;
local crop ref→rec 201.671/417.109/513.315 (n=819) → 273.076/854.899/1067.334 m; full local 117.093/363.227/
807.780 → 122.550/388.599/1067.334 m.

## 4. Controlled positive/negative tests

Committed in `tests/insert_scheduler_test.cpp`:

- `insert_scheduler_placement_law5_p1_planar_control_cannot_move_isobath`: planar two-contour-edge chart,
  `profileSpanning=false`, `coarseOnly=true`, `localRelax=false`, budget 100. Asserts law 5 inserts points and
  its point set differs from mode 0, yet surface probes (`max <1e-9 m`) and raw level-15 iso distance
  (`<1e-9 m`) are unchanged. Measured: 13 vs 28 inserted points, surface max 3.55e-15 m, iso max
  1.14e-13 m. This fails if the law point is lost (point sets become equal) or if a non-barycentric height is
  injected into the planar coarse path.
- `insert_scheduler_placement_law5_curved_profile_moves_isobath`: curved upper contour chart, same budget,
  `profileSpanning=true`, `coarseOnly=true`, `localRelax=false`. Asserts point sets differ and the surface and
  level-15 contour move: measured surface max 0.2554 m (mean 0.03692 over 441 probes), iso distance max
  8.9077 / 8.8957 m. This fails if mode 5 degenerates to mode 0 (measured difference 0).

The tests fail on the real "law point ignored" defect and pass after restoring it: temporarily replacing
`choosePlacementPoint` by `return centroid(tri)` made both tests fail in `leadline_tests` (planar control
failed the moved-point-set check; curved positive failed the moved-point-set check and the >1e-3 surface /
>1e-2 iso-distance thresholds; run result: `578 test(s), 2 failed, 4 check failure(s)`), and restoring the law
gives `578 test(s), 0 failed`, including the new tests. Commands:
`cmake --build build/release --target leadline_tests && ./build/release/leadline_tests` (the suite checks
all #151 invariants too; the existing `insert_scheduler_placement_laws_deterministic_and_invariant` remains
green for modes 1–5).

## 5. Verdict

**GR4 hidden 30 m crop.** It is both a real local invariance and an instrument-window
fact. In crop A/B the hidden 30 m line crosses faces whose vertex sets/depths and raw iso segments are
identical in both arms; the surface changes elsewhere in the same crop (up to 4.84 m) and everywhere else,
and the full hidden line differs in 2403/2385 segments. The full metrics are mixed, not neutral:
`unexc50` 289 → 325, `maxUnexc10` 146.30° → 135.66°, local full mean 22.616 → 23.179 m, bench `recon_br` mean
+0.10 m / p95 −3.02 m. The crop bbox must be reported with the full-plot and multiple-box numbers.

**GR4 hidden 100 m and JP44 hidden 10 m.** Law 5 is active on both (99.3% and 98.2% of coarse
points moved from the selected-face centroid; 98%+ free coordinates differ; surface and raw iso change well
beyond noise). In GR4 100 m the moved points produce a slightly worse local mean (75.7 → 82.0 m crop;
99.8 → 103.3 m full), worse maxUnexc10 (62.35° → 66.25°; worst at (27635.698, 34867.359)) and a slightly worse
full unexc50 (34 → 37) despite a lower worst full turn. On JP44 10 m the failure is localized to moved points
on exact-level sounding plateau faces: the reproduced worst crop turn is 134.95° at
`(10137.231, 14782.978)` (mode 0: 76.54° at `(9023.036, 10066.717)`), and the insertion traces around
`(10137, 14783)` show mode 5 placing points at `(9916.8, 15751.7)`, `(10379.7, 13847.9)`, `(9377.8, 14165.4)`
with 110–376 m offsets from the selected centroids, replacing mode 0's `(10237.8, 15555.1)` /
`(10916.6, 14226.8)` / `(9231.4, 14201.6)` points. That is a #232 forced-insertion trigger/plateau
interaction, not a sign that the point law does nothing.

**Product x-rays JP44 and GR3.** Product x-rays are not instrument-limited: mode 5 moves 98% of coarse
points with large offsets (JP44 mean 38.9 m, p95 144.6 m; GR3 mean 115.0 m, p95 301.9 m), changes the mesh
and outputs (distinct ISO hashes), and the x-ray results are reproducible: mode 0
1477 unexcused → mode 5 1416 (−61, inside the #231 ±55…75 chord noise floor; loops 177 → 172, deg segs
791 → 804, max unexcused turn 175.7° → 170.8°); GR3 10817 → 11153 (+336, outside the noise floor; loops
1034 → 997, deg segs 3102 → 3100, max turn 167.7° → 172.7°). GR4 x-ray moves 9498 → 9491 (−7, inside the
floor; all other counts equal). The hybrid keeps the height-evidence ordering but not the same face
sequence because the candidate payload changes at the moved point; the law-point frames (cavity overlap near
thin/obtuse circumcircles) change local mesh geometry. On GR3 this degrades break count; on JP44 the apparent
small x-ray gain is not reproducible across charts and lies in the vertex-noise band.

**Required implementation changes.**

1. Fix `proposeCoarseHybrid` silent drops: when the law has no candidate point, fall back to the default
   centroid `finishCoarse(ctx, baseNeed, nullptr)` (or explicitly record a refusal reason), and verify whether
   the centroid would have passed scheduler spacing. The measured `lawPointFail` rate is up to 26.8%
   (JP44 h10) and 14.7% (GR4 x-ray); until then mode 5 is not only choosing an interior point on faces mode 0
   would consider.
2. If the experiment is meant to isolate point position from face ordering (as the hybrid description says),
   measure the candidate payload (`priority`/`targetM`/`spacingM`/`benefitM`) once on the selected-face
   centroid and substitute only `point.p`/its barycentric/profile height; otherwise the changed heap order
   and changed child priorities are a separate variable. In particular, with `--no-sched-profile` and
   `needGain=0`, coarse rank is 0 and the heap tie-break is on the moved-point payload, which is why the
   first coarse insertion at step 356 enters a different owner face.
3. Re-run the hidden 30/100/10 sites and x-rays after (1)–(2), and report crop bbox + full plot + a larger
   box + surface probes/height deltas. Do not use the 30 m crop's identical counts as a verdict on the law;
   the full surface and full hidden line do change.
4. Keep #151 invariants (`dangling_interior_ends == 0`, `isobath_on_land == 0`) and default mode 0 unchanged;
   current measurements pass every #151 check on the synthetic controls and all product x-rays.

**Instrument scope.** The hidden bench measures reconstruction-to-reference distance on an arm-dependent
sample population, not a fixed set of truth positions, and its crop plot contains only segments whose
midpoint lies in the window; iso_quality then applies a further corner-inside bbox filter. `ref_sample_hash`
is fixed by truth and cannot certify agreement; `unexc50`/`maxUnexc10` are counts/angles that can be equal
for different geometry and change with crop/level. Surface probes, raw unrounded iso segment diffs and
mesh/triangle diffs are required to see the mechanism; a crop or a single-level iso can be identical while
surface heights differ by tens of metres (the `profile/QP` matrix row and the 30 m crop are concrete cases).
