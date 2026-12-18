# HEIGHT_OBJECTIVE — #228 height-sampling objective for the placement point (mode 9)

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `e1ebbeb`; product default stays `--sched-placement-law 0`; no product surface, #151
> invariant or existing mode 0–8 changed.
> Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs, diagnostic logs and temporary lab sources are under `/tmp/opencode/ho/` (not committed).

## Commands

Build:

```
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
```

Product x-ray (4096 points; `N = 0, 7, 9`):

```
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law N
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

GR4APP12 hidden 30 m / 100 m (32768 points; holdout only changes):

```
build/release/crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart \
  --holdout 30 --sample-step 25 --densify-max-depth 0 --variant canonical --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --plot-center 29788.2 35392.4 --holdout-plot plot --holdout-records rec --sched-placement-law N
build/release/iso_quality --chart $DATA/GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 --worst 2 plot
```

GR4 hidden 100 m uses `--holdout 100 --plot-center 30807.4357 36365.4212`, crop
`26807.44,32365.42,34807.44,40365.42`. JP44 hidden 10 m (16384 points, need-gain 10):

```
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot \
  --holdout-records rec --sched-placement-law N
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 2 plot
```

Full instrument (crop + larger box + full plot, recon_br, surface probes, raw unrounded
`contourLevel` segments, slivers<30, #151 invariants) used the temporary `mech_lab` built from
`/tmp/opencode/crit/mech_lab_new.cpp`:

```
c++ -std=c++20 -O3 -DNDEBUG -Isrc /tmp/opencode/crit/mech_lab_new.cpp \
  build/release/libleadline_lab.a build/release/libleadline_product.a -o /tmp/opencode/ho/mech_lab
/tmp/opencode/ho/mech_lab hidden <gr4_h30|gr4_h100|jp44_h10> N prefix
/tmp/opencode/ho/mech_lab xray <JP44MONC|GR3CFQQK|GR4APP12> N prefix
/tmp/opencode/ho/mech_lab compare prefix_N0 prefix_N
```

Mechanism diagnostics used temporary sources in `/tmp/opencode/ho/` (`ho_prop.cpp` proposal
height metrics, `ho_exp.cpp` flag/height-swap controls, `ho_profile.cpp` profile-vs-sounding/reference
error, `ho_dump.cpp` audit/mesh dumps, `synth_search.cpp` mode-9 test-chart search). They did not
change scheduling, ranking or heights.

## 1. What the mode-7/8 moved points do to height quality

### 1.1 Proposal and insertion populations

Mode 7/8 keep the centroid-held payload/order and move 13 605 of the 32 609 inserted coarse points on
GR4 h100 (41.7 % of inserted coarse points; 58 252 moved proposal identities, 110 218 moved proposal
calls before invalidation/repeats). The mean offset from the parent-face centroid over the inserted
moved points is 14.25 m (p50 9.81, p95 44.60 m).

Height-sampling diagnostics on those 13 605 moved points (`ho_prop`, GR4 h100 mode 7; target =
Hormann auto-C1 strip profile between the rungs bracketing the face; child interpolation error
sampled at the child centroid and three edge midpoints, area-weighted over the three children):

| metric | moved point | centroid | moved/centroid |
|---|---:|---:|---:|
| point prediction residual `\|profile - P1\|` (m) | 18.741 | 18.720 | 1.14 (mean of per-point ratio) |
| child max interpolation error (m) | 2.213 | 2.212 | 1.002 |
| child area-weighted mean interpolation error (m) | 0.822 | 0.807 | 1.016 |
| child area ratio `max/min` | 1.273 | 1.000 | 1.273 |

Per-point acceptance rates of the three candidate guards over the same 13 605 points: point
residual no worse 49.2 %, child max no worse 95.5 %, child area-weighted mean no worse 41.7 %,
all three 47.1 %, child area ratio no worse 14.3 %.

So the shape guard (slivers <= centroid, worst max angle <= centroid, worst min angle >= centroid)
passes points that still **worsen local height sampling**: the child area-mean profile interpolation
error rises on 58.3 % of moves (mean +1.6 %), the child area ratio is 1.27x worse on average, and the
point's own prediction residual is worse on 50.8 % of moves. The effect is small per point but
systematic.

Profile prediction quality on the chart-derived target itself (Hormann C1 from the thinned chart):

| site / target | n | mean (m) | p50 (m) | p95 (m) | max (m) |
|---|---:|---:|---:|---:|---:|
| GR4 h100 hidden 100 m reference | 12 794 | 27.20 | 28.12 | 47.12 | 91.38 |
| GR4 h100 cartographic soundings in bracket | 1 603 | 16.02 | 7.29 | 54.98 | 272.26 |
| GR4 h30 hidden 30 m reference | 9 002 | 5.44 | 4.19 | 15.14 | 19.97 |
| GR4 h30 cartographic soundings in bracket | 1 603 | 11.51 | 5.02 | 38.19 | 272.24 |
| JP44 h10 hidden 10 m reference | 7 322 | 2.11 | 1.81 | 4.63 | 5.37 |
| JP44 h10 cartographic soundings in bracket | 2 441 | 1.36 | 0.82 | 4.55 | 10.61 |

Against nearby enough soundings for the GR4 h100 moved points: nearest cartographic sounding distance
is p50 440.7 m / p95 1838.8 m; within 100 m (3.7 %) mean `|profile - sounding|` is 17.45 m, within
200 m (19.2 %) 21.25 m, within 500 m (54.4 %) 29.67 m (p50 22.72, p95 77.12 m).

### 1.2 QP/tension height deltas and surface probes

Inserted coarse points' final surface height differs from their proposal `AuditRow` height by
`|final - audit|`: GR4 h100 mode 0 mean 3.26 m / p50 1.46 / p95 12.01 / max 156.72 (98.3 % > 0.01 m);
mode 7 mean 3.21 / p50 1.45 / p95 12.00 / max 211.40 (98.4 %). The difference in `max` and the
mesh-wide probes show the height field moves even where the geometry barely does.

Controlled geometry/height swaps on the final GR4 h100 meshes (`ho_exp factor`, same internal
uniform sampler; `S0`/`S7` are the actual arms, `G7_H0` = mode-7 mesh with mode-0 surface heights
sampled onto its vertices, `G0_H7` the reverse, `*_BASEP1` = held-chart base P1 heights sampled on the
two geometries):

| variant | full unexc50 | full loops | full max turn | crop unexc50 | crop max turn | local full mean/p95 (m) |
|---|---:|---:|---:|---:|---:|---|
| mode 0 | 34 | 11 | 153.85° | 2 | 62.35° | 99.835 / 269.808 |
| mode 7 | 44 | 12 | 154.32° | 3 | 85.80° | 101.410 / 272.335 |
| geom7 + height0 | 36 | 10 | 128.13° | 4 | 85.07° | 101.106 / 270.379 |
| geom0 + height7 | 32 | 8 | 124.64° | 4 | 66.94° | 102.265 / 274.215 |
| geom0 + baseP1 | 63 | 10 | 172.02° | 8 | 109.10° | 146.057 / 368.258 |
| geom7 + baseP1 | 70 | 12 | 148.96° | 11 | 95.51° | 146.216 / 370.965 |

The swapped-height variants do not reproduce either actual arm: the height field and the mesh
sequence are coupled through the sequential local QP relaxer, so this is an interaction rather than
an additive geometry-only or height-only difference. The base-P1 projection alone (no QP) moves both
arms far away from the QP surface, and the geometry difference on base P1 is only +7 full unexc50.

Cleaner mechanism separation by switching the height source, at equal budget and fixed geometry
(GR4 h100; `P1geom` = no profile + no QP, `profileOnly` = profile heights + no QP, `QPstd` = frozen
QP command, `QPprofile` = profile + QP):

| height stage | mode 0 full u50 / loops / crop max / local full mean | mode 7 full u50 / loops / crop max / local full mean |
|---|---|---|
| P1geom (h-only off) | 27 / 10 / 79.69° / 163.567 | 28 / 10 / 67.63° / 162.377 |
| profileOnly (no QP) | 95 / 10 / 134.03° / 138.831 | 91 / 10 / 149.76° / 138.669 |
| QPstd (frozen) | 34 / 11 / 62.35° / 99.835 | 44 / 12 / 85.80° / 101.410 |
| QPprofile | 93 / 10 / 120.89° / 134.031 | 94 / 10 / 129.29° / 134.188 |

The same ablation on GR4 h30 is flat outside QP: P1geom full u50 297→304, profileOnly 365→362,
QPstd 289→308 (crop max identical 62.90° in all). On JP44 h10: P1geom 91→102, profileOnly 97→101,
QPprofile (its frozen path) 106→103, with crop max 76.54°→78.80°.

Global tension heights (canonical without `--sched-local-relax`, GR4APP12 holdout 100, budget 4096,
`crossband_bench`): mode 0 `recon_br` 113.120 / 272.144 (mean/p95), mode 7 111.792 / 272.574,
mode 9 111.849 / 268.804; tension non-P1 heights 4016/4096, 4015/4096, 4018/4096. The loss does not
reproduce on the global tension path either; it is specific to the in-loop local QP sequence.

### 1.3 Worst GR4 h100 site (27582, 34789)

The worst mode-7 crop turn (85.80° at `(27582.0,34789.0)`) sits beside a mode-7 insertion record:

- step 17 976, owner 112464, point `(27599.16,34976.37)`, moved 27.45 m from its selected-face
  centroid by the cavity law. It passed the shape guard and improved the child area-mean profile
  error (1.121 vs 1.298 m), but **worsened the point prediction residual (32.72 vs 31.90 m)** and its
  child area ratio is 1.493 vs 1.000 for the centroid. Mode 8 admits it; mode 9's point-residual
  guard rejects it.
- The nearby vertex `(27579.7,34820.9)` is identical in both arms (owner 2709, step 15 144 in mode 0
  / 15 403 in mode 7, proposal height 83.33 m), but its final QP height is **98.86 m (mode 0) vs
  104.71 m (mode 7)**. The changed local mesh/QP sequence moved the shared vertex across the 100 m
  level.
- Mode 7's 100 m line then hooks through `(27580.3,34786.9)-(27598.3,34808.8)-(27608,34818)`; the
  hidden 100 m reference line is about 125 m NE at `(27662.8,34885.0)`. Mode 0 has no hook there
  (worst crop turn 62.35° at `(28765.4,35853.9)`), and mode 9 moves the worst crop turn away from
  this site to 70.39° at `(31565.1,34852.4)`.

Conclusion from §1: the remaining loss is **not** the pure geometry/P1 point set or the global
profile/tension path; it is the point criterion changing the **local QP height-sampling solve and
insertion sequence** while the shape guard passes points that worsen local height sampling. The
moved points are individually close to the centroid (mean 14.25 m) but systematically degrade the
profile split error and the point prediction residual, and their changed child geometry/initial
height changes the local QP relaxation order and accumulated vertex heights (five-metre changes at
shared vertices such as the one above).

## 2. Mode 9: height-sampling guard

`--sched-placement-law 9` keeps mode 8's centroid-held payload, centroid fallback, exact-level
plateau guard, scheduler admission parity and exact/interior/bracket/spacing/land rules, and adds a
local height-sampling acceptance test in `chooseCavityPointGuarded` (`insert_generators.cpp`):

1. Target field: the chart's own Hormann strip profile (auto-C1 where both outer rungs exist, linear
   otherwise) between the two ladder rungs bracketing the face's centroid P1 depth.
2. Split score of a point `p`: the three children `(p,a,b)`, `(p,b,c)`, `(p,c,a)`; each child is
   scored at its centroid by `|mean(h at vertices) - profile(centroid)|`, area-weighted into a mean
   and a maximum over the three children.
3. Point score: `|profile(p) - baryDepth(tri, p)|` (the point's own height-prediction residual).
4. A non-centroid candidate is admissible only if all three scores are `<=` the centroid split's
   scores (tolerance `1e-9`). The centroid is always admissible; if no candidate passes, mode 9
   returns the exact mode-0 centroid candidate (`proposeCoarseHybrid`). If the profile target is
   unavailable for the face, the guard is inactive and the mode-7 shape guard alone applies.
5. No per-chart constant: both sides are measured on the same face and rung pair.

Only mode 9 activates `buildHeightGuard`; modes 0–8 are unchanged and `insert_scheduler_placement_laws_deterministic_and_invariant`
now runs modes 1–9. Mode-9 insertion effect (`ho_prop` on the same live proposals):

| site | mode-7 inserted moved | mode-9 inserted moved | mode-9 moved proposals / unique | mean residual ratio | mean child-max ratio | mean child-mean ratio | mean area ratio factor | mean offset (m) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| GR4 h100 | 13 605 | 1 819 | 13 772 / 7 312 | 0.943 | 0.996 | 0.977 | 1.250 | 13.31 |
| GR4 h30 | — | 1 923 | 13 248 / 7 355 | 0.934 | 0.997 | 0.978 | 1.249 | 12.64 |
| JP44 h10 | — | 960 | 3 553 / 1 951 | 0.951 | 0.999 | 0.980 | 1.209 | 8.41 |

Mode 9 rejects about 86.6 % of the mode-7 moved insertions on GR4 h100 (1 819 kept of 13 605) and
the kept moves have lower prediction residual and split profile error than their centroids.

Tests added in `tests/insert_scheduler_test.cpp`:

- `insert_scheduler_mode9_height_guard_rejects_worse_profile_point_keeps_centroid`: curved-profile
  chart `(amp=150, shift=50)`; mode 8 moves points that pass the shape guard, mode 9 keeps the
  centroid on every face and its audit is identical to mode 0 (including `sameAudit`).
- `insert_scheduler_mode9_height_guard_keeps_height_safe_moved_point`: curved-profile chart
  `(amp=100, shift=0)`; mode 9 inserts a point set different from mode 0 and retains 4 points that
  mode 7 moved but mode 0 did not insert.
- `insert_scheduler_placement_laws_deterministic_and_invariant` now includes mode 9 (two runs,
  audit/mesh equality, originals exact, brackets, topology, `dangling_interior_ends == 0`,
  `isobath_on_land == 0` on the real ENC fixture).

Gates: `scripts/lint.sh` on the three changed files passes (clang-format, cppcheck, lizard). Release
`leadline_tests` **588 test(s), 0 failed, 0 check failure(s)**. Debug `ctest` **3/3 passed**.

## 3. Full re-measurement: mode 0 vs mode 7 vs mode 9

All arms insert exactly the budget (32 768 / 16 384 / 4 096) with identical constraint vertices and
surface flags. `local` is 25 m REF sampling to nearest RECON segment; `slivers<30` is the
whole-surface triangle count; #151 is `dangling_interior_ends` / `isobath_on_land`.

### 3.1 Hidden-isobath sites

GR4APP12 hidden 30 m (32 768 inserted; 150 069 triangles):

| view | arm | RECON segs | unexc50 | maxUnexc10 (worst coord) | loops | local n / mean / p95 / max (m) | slivers<30 |
|---|---|---:|---:|---|---:|---|---:|
| crop `28988.2,34592.4,30588.2,36192.4` | 0 | 214 | 1 | 62.90° (29177.6,36008.6) | 0 | 322 / 15.698 / 34.274 / 132.506 | 68 826 |
| crop | 7 | 214 | 1 | 62.90° (29177.6,36008.6) | 0 | 322 / 15.698 / 34.274 / 132.506 | 69 496 |
| crop | 9 | 214 | 1 | 62.90° (29177.6,36008.6) | 0 | 322 / 15.698 / 34.274 / 132.506 | 68 860 |
| larger `25788.2,31392.4,33788.2,39392.4` | 0 | 1 253 | 30 | 103.50° (31126.1,33548.0) | 2 | 1 337 / 16.433 / 46.072 / 93.948 | — |
| larger | 7 | 1 255 | 33 | 103.30° (25987.9,35571.6) | 2 | 1 337 / 16.422 / 46.072 / 93.948 | — |
| larger | 9 | 1 253 | 30 | 103.50° (31126.1,33548.0) | 2 | 1 337 / 16.433 / 46.072 / 93.948 | — |
| full | 0 | 11 102 | 289 | 146.30° (17341.8,26253.1) | 27 | 13 382 / 22.569 / 72.042 / 286.378 | — |
| full | 7 | 11 112 | 308 | 131.24° (16863.9,7608.1) | 27 | 13 382 / 22.488 / 71.735 / 277.907 | — |
| full | 9 | 11 095 | 291 | 146.33° (17341.8,26253.1) | 27 | 13 382 / 22.569 / 71.921 / 286.378 | — |

`recon_br` (n / mean / p95 m): mode 0 `21792 / 130.635 / 628.749`; mode 7
`21788 / 130.687 / 628.749`; mode 9 `21772 / 130.750 / 628.749` (unbounded means
183.635 → 181.847 → 183.507). #151 all arms `dangling=0 land=0`.

GR4APP12 hidden 100 m (32 768 inserted; 147 193 triangles):

| view | arm | RECON segs | unexc50 | maxUnexc10 (worst coord) | loops | local n / mean / p95 / max (m) | slivers<30 |
|---|---|---:|---:|---|---:|---|---:|
| crop `26807.44,32365.42,34807.44,40365.42` | 0 | 563 | 2 | 62.35° (28765.4,35853.9) | 0 | 2 313 / 75.725 / 204.083 / 285.454 | 63 402 |
| crop | 7 | 569 | 3 | 85.80° (27582.0,34789.0) | 0 | 2 313 / 77.846 / 208.036 / 351.981 | 64 076 |
| crop | 9 | 559 | 5 | 70.39° (31565.1,34852.4) | 0 | 2 313 / 76.910 / 196.077 / 287.550 | 63 488 |
| larger `22807.44,28365.42,38807.44,44365.42` | 0 | 1 060 | 7 | 119.29° (26134.0,36221.0) | 0 | 4 559 / 88.397 / 225.454 / 359.894 | — |
| larger | 7 | 1 070 | 8 | 133.47° (26133.5,36219.3) | 1 | 4 559 / 89.271 / 229.560 / 361.502 | — |
| larger | 9 | 1 062 | 8 | 109.54° (26134.2,36221.7) | 1 | 4 559 / 89.351 / 223.862 / 366.278 | — |
| full | 0 | 4 428 | 34 | 153.85° (10988.2,23596.2) | 11 | 18 410 / 99.835 / 269.808 / 523.764 | — |
| full | 7 | 4 429 | 44 | 154.32° (32557.4,53676.2) | 12 | 18 410 / 101.410 / 272.335 / 523.248 | — |
| full | 9 | 4 440 | 34 | 168.76° (10960.0,23556.8) | 11 | 18 410 / 100.452 / 269.910 / 523.762 | — |

`recon_br`: mode 0 `10652 / 93.264 / 242.251`; mode 7 `10658 / 93.305 / 244.927`; mode 9
`10651 / 93.373 / 243.910` (unbounded 126.739 → 126.984 → 130.628). #151 all arms `0 / 0`.

JP44MONC hidden 10 m (16 384 inserted; 61 641 triangles):

| view | arm | RECON segs | unexc50 | maxUnexc10 (worst coord) | loops | local n / mean / p95 / max (m) | slivers<30 |
|---|---|---:|---:|---|---:|---|---:|
| crop `7136.15,7839.27,15136.15,15839.27` | 0 | 13 | 1 | 76.54° (9023.0,10066.7) | 0 | 819 / 201.472 / 416.993 / 513.315 | 22 265 |
| crop | 7 | 13 | 1 | 78.80° (9022.8,10067.0) | 0 | 819 / 201.362 / 416.993 / 513.315 | 22 683 |
| crop | 9 | 13 | 1 | 72.99° (9023.4,10066.3) | 0 | 819 / 201.639 / 416.993 / 513.315 | 22 296 |
| larger `3136.15,3839.27,19136.15,19839.27` | 0 | 164 | 39 | 142.16° (4156.3,6159.6) | 9 | 3 478 / 171.731 / 416.738 / 1899.316 | — |
| larger | 7 | 163 | 39 | 142.16° (4156.3,6159.6) | 9 | 3 478 / 171.715 / 416.738 / 1899.316 | — |
| larger | 9 | 164 | 42 | 142.16° (4156.3,6159.6) | 9 | 3 478 / 171.771 / 416.738 / 1899.316 | — |
| full | 0 | 911 | 106 | 160.69° (1645.7,4789.9) | 20 | 10 586 / 117.063 / 363.301 / 807.780 | — |
| full | 7 | 907 | 103 | 160.69° (1645.7,4789.9) | 20 | 10 586 / 116.633 / 363.227 / 807.780 | — |
| full | 9 | 910 | 100 | 160.69° (1645.7,4789.9) | 20 | 10 586 / 117.117 / 363.301 / 807.780 | — |

`recon_br`: mode 0 `3953 / 144.375 / 520.758`; mode 7 `3981 / 145.619 / 519.584`; mode 9
`3955 / 143.329 / 517.718` (unbounded 100.501 → 101.135 → 100.602). #151 all arms
`dangling=0 land=7` (baseline 7; no rule weakened).

### 3.2 Product x-rays (4096 inserted, canonical + QP relax)

| chart | arm | inserted | unexcused | loops | unsupported | level_mark | deg segs | max unexc turn | slivers<30 | #151 dangling/land |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| JP44MONC | 0 | 4096 | 1477 | 177 | 28 | 19 | 791 | 175.7° | 29 070 | 0 / 0 |
| JP44MONC | 7 | 4096 | 1456 | 175 | 26 | 19 | 773 | 170.8° | 29 067 | 0 / 0 |
| JP44MONC | 9 | 4096 | 1474 | 177 | 28 | 19 | 791 | 175.7° | 29 075 | 0 / 0 |
| GR3CFQQK | 0 | 4096 | 10 817 | 1034 | 47 | 3 | 3102 | 167.7° | 112 712 | 0 / 0 |
| GR3CFQQK | 7 | 4096 | 10 828 | 1027 | 48 | 3 | 3098 | 167.7° | 112 709 | 0 / 0 |
| GR3CFQQK | 9 | 4096 | 10 774 | 1034 | 47 | 3 | 3108 | 167.7° | 112 724 | 0 / 0 |
| GR4APP12 | 0 | 4096 | 9498 | 774 | 2 | 2 | 857 | 173.4° | 72 311 | 0 / 0 |
| GR4APP12 | 7 | 4096 | 9498 | 774 | 2 | 2 | 857 | 173.4° | 72 370 | 0 / 0 |
| GR4APP12 | 9 | 4096 | 9498 | 774 | 2 | 2 | 857 | 173.4° | 72 310 | 0 / 0 |

Against the #231 chord noise floor (−55 … +75 unexcused breaks): mode 9 deltas are JP44MONC **−3**,
GR3CFQQK **−43**, GR4APP12 **0**, all inside the floor; mode 7 deltas are −21 / +11 / 0. Mode 9
slivers are within −1 … +12 of baseline on the x-rays (JP44 +5, GR3 +12, GR4 −1) versus mode 7's
−3 / −3 / +59, and within +31 … +86 on the hidden sites versus mode 7's +418 … +674. Inserted-kind
splits are unchanged (JP44 3964/32/100, GR3 4069/23/4, GR4 4087/9/0).

### 3.3 Surface probes and raw unrounded iso segments

Fixed 100×100 world probe grids; `raw common/total` is exact `contourLevel` unrounded segment set
equality; worst is max sampled distance in either direction.

| site | comparison | probe n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | raw common / total | worst raw iso (m) |
|---|---|---:|---|---:|---|---|
| GR4 h30 | 0→7 | 9 592 | 0.662 / 0.135 / 2.753 / 43.79 | 6 446 | 8 809 / 11 104–11 112 | 88.14 / 71.62 |
| GR4 h30 | 0→9 | 9 592 | 0.253 / 0.014 / 0.950 / 51.66 | 6 422 | 8 874 / 11 104–11 097 | 38.69 / 38.43 |
| GR4 h100 | 0→7 | 9 579 | 0.790 / 0.149 / 3.192 / 68.42 | 6 475 | 73 / 4 429–4 431 | 440.08 / 356.81 |
| GR4 h100 | 0→9 | 9 579 | 0.337 / 0.028 / 1.356 / 49.49 | 6 435 | 76 / 4 429–4 442 | 261.31 / 111.13 |
| JP44 h10 | 0→7 | 9 660 | 0.0175 / 0.0010 / 0.0821 / 2.002 | 5 763 | 495 / 945–940 | 276.78 / 152.72 |
| JP44 h10 | 0→9 | 9 660 | 0.0059 / 0.00003 / 0.0278 / 0.477 | 5 372 | 512 / 945–944 | 29.16 / 28.02 |
| JP44MONC x-ray | 0→7 | 9 697 | 0.00259 / 0 / 0.00756 / 0.866 | 1 611 | 19 731 / 24 607–24 581 | 264.77 / 297.58 |
| JP44MONC x-ray | 0→9 | 9 697 | 0.00089 / 0 / 0.00283 / 0.156 | 1 172 | 20 549 / 24 607–24 616 | 54.33 / 78.63 |
| GR3CFQQK x-ray | 0→7 | 8 760 | 0.0238 / 0 / 0.0142 / 12.69 | 686 | 553 224 / 584 260–584 484 | 192.35 / 255.90 |
| GR3CFQQK x-ray | 0→9 | 8 760 | 0.00465 / 0 / 0 / 4.11 | 353 | 565 045 / 584 260–584 267 | 91.26 / 75.12 |
| GR4APP12 x-ray | 0→7 | 9 592 | 0.522 / 0 / 2.410 / 88.86 | 2 929 | 360 088 / 360 088–360 088 | 0 / 0 |
| GR4APP12 x-ray | 0→9 | 9 592 | 0.0957 / 0 / 0.284 / 13.68 | 2 683 | 360 088 / 360 088–360 088 | 0 / 0 |

Mode 9 moves the surface much less than mode 7 on every site: GR4 h100 probe mean 0.790 → 0.337 m
(p95 3.192 → 1.356), JP44 hidden mean 0.0175 → 0.0059 m (max 2.00 → 0.48 m), raw-iso worst
GR4 h100 440 → 261 m, JP44 hidden 277 → 29 m. GR4APP12 x-ray raw segments remain exact-identical
(360 088/360 088, worst 0), while surface probes still change (max 13.68 m).

## 4. Verdict and next broken stage

**Mode 9 improves height stability and slivers over mode 7, but against mode 0 the hidden-isobath
result is still mixed.**

- **Wins over mode 7:** GR4 h100 full `unexc50` 44→34 and loops 12→11, crop max turn 85.80→70.39°
  (worst site moved off `(27582,34789)`), local crop p95 208.04→196.08 m, full p95 272.34→269.91 m,
  `recon_br` p95 244.93→243.91 m, slivers 64 076→63 488 (+86 over baseline vs +674 for mode 7);
  GR4 h30 full `unexc50` 308→291, loops 27, local full mean 22.488→22.569 (baseline), p95 71.735→
  71.921, slivers 69 496→68 860 (+34 vs baseline); JP44 hidden `recon_br` mean/p95 145.62/519.58→
  143.33/517.72, crop max turn 78.80→72.99° (baseline 76.54°), full `unexc50` 103→100, slivers
  22 683→22 296 (+31 vs baseline). Product x-rays move inside the #231 noise floor (JP44 −3,
  GR3 −43, GR4 0); GR3's +11 mode-7 loss becomes −43. Probe surface changes drop by ~2–3× on every
  site; GR4APP12 x-ray raw iso stays exact (360 088/360 088).
- **Still mixed/losing against mode 0:** GR4 h100 full `unexc50` matches 34 and loops 11, `recon_br`
  mean 93.373 vs 93.264 (+0.11 m) and p95 243.910 vs 242.251 (+1.66 m), local full p95 269.910 vs
  269.808; but crop `unexc50` is 5 vs 2, worst full turn 168.76° at `(10960.0,23556.8)` vs 153.85°
  at `(10988.2,23596.2)`, larger-box loops 1 vs 0, and local full mean 100.452 vs 99.835 m (+0.62 m).
  GR4 h30 is nearly baseline (full `unexc50` 291 vs 289, max 146.33 vs 146.30, local mean equal,
  p95 improves 72.042→71.921, BR mean +0.115 m) but not a win. JP44 h10 wins `recon_br` mean/p95
  (143.33 vs 144.33 / 517.72 vs 520.76 m), full `unexc50` (100 vs 106), crop max turn (72.99 vs
  76.54°), but larger-box `unexc50` is 42 vs 39 and local full mean 117.117 vs 117.063 m (+0.054 m).
- **Next concrete broken stage:** sequential local QP relaxation/order accumulation, not the point
  criterion or chart height source. Mode 9 rejects 86.6 % of mode-7 moves (keeping 1 819 of 13 605
  on GR4 h100, with lower profile residual and child error than their centroids), yet the remaining
  1 819 moves still change child face sequence and the local QP relaxation balls: the worst GR4 h100
  full turn at `(10960,23556)` is 168.76° vs mode 0's 153.85° at `(10988,23596)`, and shared
  vertices can still end 5 m apart (the `(27579.7,34820.9)` site). The geometry-only ablation
  (`P1geom`: 27→28 full `unexc50`, profileOnly 95→91), global tension run (113.12 vs 111.79 m mean
  `recon_br`) and swapped-height controls show the loss appears only when the local QP loop is
  active. The next lever is an order-independent/global height solve or the #232 forced-insertion
  trigger, not further point-choice constants. Default stays mode 0; #151 invariants stay 0/0 on
  every product x-ray and GR4 hidden site (JP44 hidden keeps its baseline `land=7`).
