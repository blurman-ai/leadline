# SOURCE2_SKELETON — #228 source 2: medial-axis / skeleton points

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base `b1b437f`; product default stays `--sched-placement-law 0`; earlier modes 0–5 unchanged.
> Frozen inputs: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Law 6 implementation commits on this branch: `372a627`, `719175c`, `7388f88`, `1279577`.
> Raw outputs and temporary diagnostics are under `/tmp/opencode/228_source2/` (not committed).

## What was built

Mode 6 is the same hybrid contract as fixed modes 4/5: the #161/#204 height-evidence gate, ordering and
centroid-held payload remain exactly mode 0; only the interior point of a selected coarse face moves.
For mode 6 the point is the nearest **contour-skeleton (medial-axis) midpoint** inside that live face,
land-free and at least `spacingM` from the face corners; when none is usable, or on an exact-level
sounding plateau face, the mode-0 centroid is kept. The skeleton field is chart geometry only:
`contourSkeleton(tin, dcel)` on the chart's own `CdtInput` TIN (`delaunayConstrained` +
`buildTinField`), taking the midpoint of each `AxisSegment`, keeping it only when
`strictlyInsideTriangle` holds on its container face, then sorting/uniqueing the points for
deterministic range queries. No per-chart constants and no new schema fields. Modes 0–5 take none of
these branches; `--sched-placement-law 6` is opt-in, `param_schema_test` confirms the canonical hash is
unchanged (`d28a17f12a4048f5`).

Edits: `src/interpolate/insert_generators.cpp` (skeleton field + law-6 point choice),
`src/interpolate/insert_scheduler.h` and `src/params/param_schema.cpp` (mode description),
`tests/insert_scheduler_test.cpp` (mode 6 in the invariant loop + positive control).

## Commands

Build and tests:

```
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build/debug
(cd build/debug && ctest --output-on-failure)
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release
./build/release/leadline_tests
scripts/lint.sh src/interpolate/insert_generators.cpp src/interpolate/insert_scheduler.h \
  src/params/param_schema.cpp tests/insert_scheduler_test.cpp
```

Product x-rays (`N = 0, 6`):

```
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law N
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

GR4APP12 hidden 30 m / 100 m (`32768` points; frozen `#216` command):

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
`26807.44,32365.42,34807.44,40365.42`. JP44 hidden 10 m (`16384` points; frozen `#216/#223` command):

```
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot --holdout-records rec \
  --sched-placement-law N
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 2 plot
```

The full instrument was run through a temporary `mech_lab` program linked against the Release
libraries (same options as the frozen commands): `runStripBenchmark` for hidden sites,
`buildCanonicalSurface` for x-rays, fixed 100×100 world probes (`0 0 37435 54123` for GR4APP12,
`0 0 46211 27459` for JP44MONC, contour bounds for GR3CFQQK), raw unrounded `contourLevel` segments,
exact `minTriAngleDeg` sliver census, `checkIsobathInvariants`, and `closedLoops`/`analyzeIsoQuality`
on full and crop reconstruction. Crop `local ref→rec` samples REF segments whose midpoint lies in the
crop box at 25 m including both segment ends and measures to RECON segments whose midpoint lies in the
same box; full `local ref→rec` uses all REF and RECON segments. `skeleton` in the tables is the count of
inserted node coordinates equal to a chart base-TIN skeleton midpoint (a subset of `coarse`).

## 1. Helper verification on frozen charts / TINs

`contourSkeleton` on the chart's own TIN (the same CDT the scheduler starts from):

| chart / held level | rawBase segs = unique mids | strict in same face | on constraint | on land | orig node | dmin p50 (m) | pass `0.4·link` | deterministic |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| JP44MONC full | 8 444 | 8 444 | 0 | 23 | 0 | 39.40 | 7 641 | yes |
| GR4APP12 full | 32 488 | 32 488 | 0 | 3 | 0 | 30.41 | 29 761 | yes |
| GR3CFQQK full | 56 354 | 56 354 | 0 | 73 | 0 | 45.16 | 50 376 | yes |
| JP44MONC held 10 | 6 069 | 6 069 | 0 | 22 | 0 | 34.67 | 5 410 | yes |
| GR4APP12 held 30 | 24 710 | 24 710 | 0 | 3 | 0 | 38.62 | 23 000 | yes |
| GR4APP12 held 100 | 26 043 | 26 043 | 0 | 3 | 0 | 26.66 | 23 807 | yes |

`AxisSegment` endpoints are chord-edge midpoints and lie on TIN edges (only 4 104/8 444 and 16 102/32 488
of JP44/GR4 endpoints are strictly interior after integer rounding), so they are **not** used as insertion
points; the segment midpoint is strictly inside the container face for every segment on every frozen TIN
and on the held charts (all counts above are both segments and unique midpoints; duplicates 0, original
nodes 0, constraint hits 0). Land hits are few (3–73) and vetoed by law 6. All midpoints are on chart grid
coordinates and `contourSkeleton` traverses faces by index, so the sorted field is deterministic; repeated
calls were byte-identical on JP44/GR4/GR3.

Alternative helpers measured on the same TINs:

| helper | JP44MONC full | GR4APP12 full | GR3CFQQK full | mapping / limitation |
|---|---:|---:|---:|---|
| `contourSkeleton` on soundings-free scaffold | 17 802 | 41 772 | 68 559 | all strict in base faces, 0 constraints, land 70/3/75, orig 0; container `face` is scaffold face, no base index; more coverage but larger sets |
| `thalwegFromChart` | 5 735 | 6 464 | 15 660 | all unique mids strict in base faces, 0 constraints, land 4/0/17; flat-pit subset only (`thalwegOnFlats` drops all slope strips); `face` is scaffold face (same index coincidentally 1/15 660 on GR3) |
| `traceSlopeLine` sampled from 200 face centroids to the next deeper rung | 196 tried, 69 arrived, 127 barrier; 468 unique interior mids | 160/108/52; 278 | 150/89/61; 195 | raw `pts` are integer-rounded crossed-edge midpoints, not guaranteed strictly interior; midpoint between consecutive crossings is strict (all sampled strict, 0 constraints, 0–6 land); sparse coverage; per call allocates `seen` over all faces and traverses the base TIN |

Held charts for the same sampling (`traceSlopeLine`): JP44 held 10 m 196/62/134, 459 unique interior
mids; GR4 held 30 m 151/94/57, 302; GR4 held 100 m 143/99/44, 241; all strict, 0 constraints, 0 land.
`thalwegFromChart` held: 4 440 / 6 595 / 5 325 segments, all strict in base faces, land 18/0/0.
`rawScaffold` held: 12 597 / 34 080 / 32 975, all strict, land 68/3/3.

**Chosen source:** `contourSkeleton` on the chart TIN, midpoints only. It maps one-to-one to the
scheduler's initial face slots, is strictly interior and constraint-free by construction, has ample
coverage on every frozen TIN (6k–56k candidates vs 4k–32k budgets), and needs no per-chart threshold.
`thalwegFromChart` is usable only as a flat-pit subset; scaffold coverage is larger but loses exact face
indexing. Steepest descent was verified but not implemented as a second law: the helper returns
edge-crossing midpoints, and a full-coverage field would need many `traceSlopeLine` calls or a separate
precompute, while the sampled coverage (195–468 mids) is far below the skeleton field.

Law 6 then re-checks each candidate on the **live** face with exact `strictlyInsideTriangle`, rejects
land (`LandQuery`) and points closer than `spacingM` to any face corner (`lawPointUsable`, same rule as
modes 4/5); any refusal falls back to the mode-0 centroid. The scheduler still validates the final
candidate (strict face, duplicate, land, spacing grid, bracket) before insertion.

## 2. Determinism, brackets, topology and #151 proofs

- `insert_scheduler_placement_laws_deterministic_and_invariant` now runs modes 1–6 on the real
  `enc_us5ny1cm_sub.chart` fixture: two runs each give identical audit/mesh, originals keep exact
  coordinates and depths, every candidate is inside its bracket, topology is valid, and
  `dangling_interior_ends == 0`, `isobath_on_land == 0`.
- New `insert_scheduler_placement_law6_skeleton_moves_isobath` on the curved control chart
  (`budget 100`, `coarseOnly`, `profileSpanning=true`, no local relax): the base skeleton set is non-empty,
  at least one inserted point lies on a skeleton midpoint, the point set differs from mode 0, surface
  probes differ by `>1e-3 m` and the level-15 isobath by `>1e-2 m`; the test fails if law 6 degenerates
  to the centroid or loses the skeleton point. Planar control (mode 0 vs 6 with profile off) remains the
  barycentric no-change control in the same suite.
- Debug and Release test runs pass (`582 test(s), 0 failed` in Release; Debug `ctest` green); lint on
  the changed files (`clang-format`, `cppcheck`, `lizard`) passes. The product CLI reports
  `dangling_interior_ends=0 isobath_on_land=0` on all three product x-rays for both laws.

## 3. Measurements — equal budget, mode 0 reference

### Hidden-isobath sites (with answer)

Constraint vertices, surface flags and budgets are identical across arms (`16384` JP44, `32768` GR4).
`ref→rec` is the local 25 m REF-to-RECON instrument; `recon_br` is the hidden bench's own bracketed
deviation; crop boxes are the frozen 1600 m windows (GR4 h100 `26807.44,32365.42,34807.44,40365.42`).
`skeleton` counts inserted points on chart skeleton midpoints (subset of `coarse`).

| site / arm | inserted | coarse / ear / pocket / skeleton | slivers<30° | `recon_br` n / mean / p95 (m) | crop unexc50 / maxUnexc10° / loops | full unexc50 / maxUnexc10° / loops | crop ref→rec mean / p95 / max (m) | full ref→rec mean / p95 / max (m) | #151 dangling / land |
|---|---:|---|---:|---|---|---|---|---|---|
| GR4 h30 N0 | 32768 | 32397 / 369 / 2 / 0 | 68 826 | 21792 / 130.635 / 628.749 | 1 / 62.90 / 0 | 289 / 146.30 / 27 | 15.698 / 34.274 / 132.506 | 22.569 / 72.042 / 286.378 | 0 / 0 |
| GR4 h30 N6 | 32768 | 32399 / 367 / 2 / 1 792 | 69 391 | 21802 / 130.707 / 625.728 | 1 / 62.90 / 0 | 299 / 150.42 / 27 | 15.698 / 34.274 / 132.506 | 22.646 / 71.032 / 269.295 | 0 / 0 |
| GR4 h100 N0 | 32768 | 32609 / 157 / 2 / 0 | 63 402 | 10652 / 93.264 / 242.251 | 2 / 62.35 / 0 | 34 / 153.85 / 11 | 75.725 / 204.083 / 285.454 | 99.835 / 269.808 / 523.764 | 0 / 0 |
| GR4 h100 N6 | 32768 | 32609 / 157 / 2 / 1 177 | 63 724 | 10706 / 94.553 / 245.908 | 4 / 73.46 / 1 | 34 / 152.39 / 13 | 75.087 / 203.662 / 273.285 | 99.884 / 269.556 / 548.207 | 0 / 0 |
| JP44 h10 N0 | 16384 | 16329 / 25 / 30 / 0 | 22 265 | 3953 / 144.375 / 520.758 | 1 / 76.54 / 0 | 106 / 160.69 / 20 | 201.472 / 416.993 / 513.315 | 117.063 / 363.301 / 807.780 | 0 / 7 |
| JP44 h10 N6 | 16384 | 16328 / 26 / 30 / 1 074 | 22 326 | 3958 / 144.442 / 520.758 | 1 / 76.54 / 0 | 102 / 160.69 / 20 | 201.472 / 416.993 / 513.315 | 116.570 / 363.301 / 807.780 | 0 / 7 |

The JP44 held-chart hidden-level check still has `isobath_on_land=7` in **both** arms because the bench's
hidden reconstruction is unmasked; the product CLI and all x-rays are `0 / 0`. Full plot rows are not a
small-crop artefact: surface probes and raw unrounded isobaths show the real changes below.

| site / arm | probes n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | max Δz site (z N0→N6) | raw iso common / total | worst raw iso N0→N6 / N6→N0 (m) |
|---|---:|---|---:|---|---:|---|
| GR4 h30 | 9592 | 0.504 / 0.022 / 2.198 / 65.631 | 6482 | (26469.19,48109.33): 286.45→220.82 | 8 761 / 11 104–11 100 | 69.606 / 67.556 |
| GR4 h100 | 9579 | 0.418 / 0.012 / 1.954 / 55.203 | 6498 | (17015.91,34988.61): 750.68→805.89 | 75 / 4 429–4 450 | 175.886 / 545.154 |
| JP44 h10 | 9660 | 0.002 / 0.000 / 0.008 / 0.958 | 2870 | (466.78,24962.73): 14.08→13.12 | 501 / 945–937 | 51.007 / 131.382 |

Larger-box checks (same reconstruction, larger 8 km boxes): GR4 h30 N0→N6 `unexc50` 30→29,
`maxUnexc10` 103.50→102.73°, loops 2→2, local mean 16.433→16.394 m; GR4 h100 `unexc50` 7→7,
`maxUnexc10` 119.29→131.53°, loops 0→1, local mean 88.397→87.836 m; JP44 h10 `unexc50` 39→39,
`maxUnexc10` 142.16→142.16°, loops 9→9, local mean 171.731→171.731 m. No larger-box win.

### Product x-rays (`--sched-budget 4096`, canonical + QP relax)

| chart / arm | inserted | coarse / ear / pocket / skeleton | unexcused | loops | unsupported | level_mark | deg segs | max unexc turn | slivers<30° | #151 dangling / land |
|---|---:|---|---:|---:|---:|---:|---:|---|---:|---|
| JP44MONC N0 | 4096 | 3964 / 32 / 100 / 0 | 1 477 | 177 | 28 | 19 | 791 | 175.7° | 29 070 | 0 / 0 |
| JP44MONC N6 | 4096 | 3979 / 31 / 86 / 603 | 1 410 | 175 | 27 | 19 | 779 | 174.1° | 29 045 | 0 / 0 |
| GR3CFQQK N0 | 4096 | 4069 / 23 / 4 / 0 | 10 817 | 1 034 | 47 | 3 | 3 102 | 167.7° | 112 712 | 0 / 0 |
| GR3CFQQK N6 | 4096 | 4070 / 22 / 4 / 783 | 10 830 | 1 029 | 47 | 3 | 3 101 | 166.7° | 112 717 | 0 / 0 |
| GR4APP12 N0 | 4096 | 4087 / 9 / 0 / 0 | 9 498 | 774 | 2 | 2 | 857 | 173.4° | 72 311 | 0 / 0 |
| GR4APP12 N6 | 4096 | 4087 / 9 / 0 / 306 | 9 499 | 774 | 2 | 2 | 857 | 173.4° | 72 343 | 0 / 0 |

X-ray probe/raw-isobath instrument:

| chart | probes n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | max Δz site (z N0→N6) | raw iso common / total | worst raw iso N0→N6 / N6→N0 (m) |
|---|---:|---|---:|---|---:|---|
| JP44MONC | 9697 | 0.012 / 0.000 / 0.025 / 2.048 | 1072 | (14936.89,23021.18): 2.51→0.46 | 19 155 / 24 607–24 556 | 3878.393 / 125.860 |
| GR3CFQQK | 8760 | 0.033 / 0.000 / 0.013 / 25.409 | 661 | (25696.16,32608.89): 90.18→64.77 | 549 861 / 584 260–584 460 | 337.032 / 336.364 |
| GR4APP12 | 9592 | 0.532 / 0.000 / 2.384 / 53.841 | 2979 | (27225.45,48109.33): 306.90→360.74 | 360 016 / 360 088–360 104 | 21.302 / 35.506 |

The large directed raw-iso maxima are unmatched open/closed segments absent in one arm (as in
MECHANISM_AUDIT), not displacement of a common line.

## 4. Worst sites and mechanism

- **GR4 h100 is the clearest loss.** Crop `unexc50` 2→4, `maxUnexc10` 62.35°→73.46° at
  `(27590.8,34838.5)`, crop loops 0→1; `recon_br` mean 93.264→94.553 m and p95 242.251→245.908 m; full
  loops 11→13 and full local max 523.764→548.207 m; slivers +322. Only 1 177/32 609 coarse insertions
  were skeleton-positioned (3.6%), yet raw iso agreement is 75/4 429–4 450 and the probe max is 55.2 m at
  `(17015.91,34988.61)` (750.68→805.89), showing how the moved subset propagates through triangulation
  and local QP relaxation.
- **GR4 h30 is mixed/neutral.** Crop A/B are identical (`unexc50=1`, 62.90° at `(29177.6,36008.6)`;
  local crop identical; raw iso changes are outside the crop), while the full line worsens `unexc50`
  289→299 and `maxUnexc10` 146.30°→150.42° at `(17341.1,26251.4)` (N0 `(17341.8,26253.1)`), improves
  full local p95 72.042→71.032 m and max 286.378→269.295 m, and lowers `recon_br` p95 by 3.0 m (mean
  +0.072 m); probes max 65.6 m at `(26469.19,48109.33)`. 1 792 coarse insertions on skeleton (5.5%).
- **JP44 h10 is nearly neutral.** Crop metrics and local ref→rec are byte-identical; full plot improves
  `unexc50` 106→102 (−4) and local mean 117.063→116.570 m but keeps `maxUnexc10` 160.69° at
  `(1645.7,4789.9)` and loops 20; `recon_br` mean +0.067 m, p95 unchanged; probe max only 0.958 m.
  1 074/16 328 coarse insertions on skeleton (6.6%).
- **Product x-rays are neutral to marginally better on JP44, no clear gain.** JP44 −67 unexcused breaks
  (1477→1410), loops 177→175, unsupported 28→27, max turn 175.7°→174.1° at `(39346.6,25016.9)`
  (N0 `(39355.2,25024.7)`), close to the #231 ±55…75 noise-floor edge; GR3 +13 breaks (10817→10830,
  inside the floor), loops 1034→1029, max turn 167.7°→166.7° at `(72890.1,32602.4)`; GR4 +1 break
  (9498→9499), loops/unsupported/deg unchanged, worst site identical `(14630.1,28916.6)` 173.4°.
  Slivers<30° move +61/+565/+322 on hidden sites, −25/+5/+32 on x-rays (≈0.3–0.8% of triangles).

**Mechanism.** Law 6 keeps the height-ranked face sequence and centroid-held payload fixed, so the only
change is the point inside a subset of selected coarse faces. The skeleton midpoint is mid-strip and
therefore changes the split geometry and the local QP relaxation stencil. It is not a graded mid-strip
inserter: each base-TIN skeleton midpoint belongs to one original face and can fire only once in one
descendant; faces containing soundings often have no skeleton chord, and after the first split the
skeleton field is inherited by only one child. Measured skeleton contribution is 3.6–19.2% of coarse
insertions depending on chart/budget, and the resulting mesh divergence is global (hundreds of probes
differ, raw iso common segments drop sharply where the triangulation crossed a face). The moved point
changes no height objective itself, so a sparse set of mid-strip splits does not systematically correct
the hidden isobath or the product break population; on GR4 h100 it perturbs it in the wrong direction
(loops +2 full, +1 crop, `recon_br` mean +1.29 m). The hidden 10 m crop being identical is an
instrument-window result: full reconstruction, probes and raw iso do differ.

## 5. Verdict

**Neutral-to-mildly-negative; do not promote.** Skeleton/medial-axis placement through `contourSkeleton`
is implemented, deterministic, exact-interior, bracket- and #151-clean, and strictly opt-in (mode 0
unchanged). At equal budget it does **not** beat mode 0: GR4 hidden 100 m loses clearly on crop
unexcused turns/loops and `recon_br`, GR4 hidden 30 m is mixed (full `unexc50` +10, `maxUnexc10` +4.1°,
but `recon_br` p95 −3.0 m and local max/p95 better), JP44 hidden 10 m is near-neutral with only a −4
full `unexc50` change, and the three product x-rays are within or at the edge of the noise floor
(JP44 −67, GR3 +13, GR4 +1) with no chart-independent gain. Slivers rise on every hidden site and on
GR3/GR4 x-rays. The source is not the broken stage (modes 4/5 fixed that): the remaining deficit is that
one fixed mid-strip point per original face without a height/relaxation-aware objective or graded
spacing does not target the worst hidden turns, and it perturbs faces where mode 0 was already stable.

Next on this line would be a chart-derived graded mid-strip field (size from local source spacing to
half strip width, updated on the live mesh, with admissibility parity against the centroid), or the
scaffold skeleton field with the same parity rule and an explicit plateau rule; steepest descent would
need a precomputed live-mesh flow field because `traceSlopeLine` returns edge crossings and is sparse
per start. No default change.
