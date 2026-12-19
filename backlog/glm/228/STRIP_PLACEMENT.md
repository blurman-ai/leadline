# STRIP_PLACEMENT — #228 strip-interior movement and the near-source placement law (mode 11)

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `254df23`; product default stays `--sched-placement-law 0`; modes 0–10 and the default
> `--sched-post-loop-height` off are unchanged. Mode 11 is opt-in.
> Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs, temporary labs and comparison dumps are under `/tmp/opencode/strip/` (not committed).

## What was built

`--sched-placement-law 11` keeps every mode-9 mechanism (height-evidence gate/order, centroid-held
payload, centroid fallback, exact-level plateau guard, admission parity, mode-7 shape guard, mode-9
strip-profile height guard, exact interior predicates, brackets and #151 invariants) and adds one
criterion (`nearSourceData` in `src/interpolate/insert_generators.cpp`):

- a candidate law point is accepted only when its distance to the nearest charted isobath is at most
  the local source link (`linkAt(p)`, the chart's median contour link when `--sched-local-scale` is
  off), **or** its distance to the nearest cartographic sounding is at most the median cartographic
  sounding spacing (`sndSpacingM`);
- otherwise the exact mode-0 centroid candidate `base` is returned (same point, height, payload,
  bracket and profile flags);
- both thresholds are chart quantities, with no per-chart constant and no strip-width constant.

Alternatives tested in diagnosis: adding a quarter-strip contour distance (`0.25 * widthM`) moved
1 187 rather than 663 of the 1 819 GR4 h100 mode-9 moves and gave a worse GR4 h100 result (`recon_br`
mean 94.902 vs 93.538 for link+sounding), so the narrower link+sounding rule is kept.

## Commands

Build:

```
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
```

Hidden-isobath bench (GR4 hidden 100 m shown; GR4 hidden 30 m uses `--holdout 30` and
`--plot-center 29788.2 35392.4`, JP44 hidden 10 m uses the JP44MONC/JP54MONC, `--holdout 10`,
16384 budget and `--sched-need-gain 10` command of `ORDER_QP.md`):

```
build/release/crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart \
  --holdout 100 --sample-step 25 --densify-max-depth 0 --variant canonical --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --plot-center 30807.4357 36365.4212 --holdout-plot plot --holdout-records rec \
  --sched-placement-law N [--sched-post-loop-height]
build/release/iso_quality --chart $DATA/GR4APP12.chart --holdout 100 \
  --bbox 26807.44,32365.42,34807.44,40365.42 plot
```

Full instrument (crop + larger box + full plot, `recon_br`, fixed 100×100 world-grid probes, raw
unrounded hidden-level `contourLevel` segments, slivers<30, #151 invariants), built from
`/tmp/opencode/order/mech_order.cpp` against the Release libraries:

```
c++ -std=c++20 -O3 -DNDEBUG -Isrc /tmp/opencode/order/mech_order.cpp \
  build/release/libleadline_lab.a build/release/libleadline_product.a -o /tmp/opencode/strip/mech_order
/tmp/opencode/strip/mech_order hidden <gr4_h30|gr4_h100|jp44_h10> N <post 0|1> prefix
/tmp/opencode/strip/mech_order xray <JP44MONC|GR3CFQQK|GR4APP12> N <post 0|1> prefix
/tmp/opencode/strip/mech_order compare prefixA prefixB
```

Final-vertex subset lab (`/tmp/opencode/strip/strip_lab.cpp`, built the same way):

```
/tmp/opencode/strip/strip_lab scan <gr4_h100|gr4_h30|jp44_h10>
/tmp/opencode/strip/strip_lab variants <gr4_h100|gr4_h30|jp44_h10>
```

The lab builds the mode-9 surface with `--sched-post-loop-height`, replays the inserted audit rows to
record each point's selected-face centroid, `kind` and parent-face shape, evaluates chart distances
(contour link, nearest sounding, local strip width and cross-strip coordinate `u`), then builds each
variant vertex set by replacing selected moved points with their parent centroid, re-inserts all
points in the original order with `LiveCdt::insert`, and runs the same global post-loop QP height
solve (`relaxBiharmonicQpGlobal`) with the original per-node brackets. The base variant reproduces
mode 9 exactly (tris equal, `recon_br` 10 640/95.311/245.845, probes/raw-iso identical), and all
variants keep 32 768 inserted points.

Product x-rays (4096 points, canonical + QP relax; run for `N = 0, 9, 11` and with/without
`--sched-post-loop-height`; `S0/S9/S11` are post-loop on, `N11` is post-loop off):

```
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law N [--sched-post-loop-height]
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

Localized worst-site/loop extraction (`/tmp/opencode/strip/analyze_site.cpp`) reads a prefix's
`_rawiso.tsv` and `_probes.tsv`, calls `closedLoops`, evaluates the #199 iso metric and local
REF→RECON distance in a ±250 m box around `(27582,34789)`, and reports the nearest probe height.

## 1. Mode-9 moved points and chart-derived split

Mode 9 inserted the same budget on every site; the moved coarse points are a small fraction of the
insertion set. `link` is the chart median contour link, `sndSpacing` the median cartographic sounding
spacing, `near` is `dContour <= link || dSnd <= sndSpacing`, `mid` is its complement; `dHidden` is the
post-hoc distance to the hidden reference line (**diagnosis only, not a rule**).

| site | budget | coarse inserted | moved coarse | link / sndSpacing (m) | offset p50 / p95 / max (m) | dContour p50 / p95 (m) | dSnd p50 / p95 (m) | u p10 / p50 / p90 | near / mid | dHidden ≤100 / ≤300 | dContour ≤0.25w |
|---|---:|---:|---:|---:|---|---|---|---|---|---|---:|
| GR4 h100 | 32 768 | 32 609 | 1 819 | 29.9 / 315.4 | 8.82 / 44.73 / 156.79 | 382.1 / 1 704.8 | 436.6 / 1 627.1 | 0.12 / 0.45 / 0.88 | 663 / 1 156 | 198 / 475 | 816 |
| GR4 h30 | 32 768 | 32 397 | 1 923 | 31.7 / 315.4 | 9.18 / 40.34 / 154.92 | 285.2 / 1 371.9 | 389.1 / 1 517.4 | 0.12 / 0.47 / 0.87 | 789 / 1 134 | 36 / 191 | 891 |
| JP44 h10 | 16 384 | 16 328 | 960 | 28.8 / 346.7 | 2.88 / 42.85 / 176.65 | 154.7 / 2 139.6 | 221.6 / 861.5 | 0.18 / 0.43 / 0.81 | 642 / 318 | 16 / 79 | 269 |

Most moved points sit in the strip interior far from both source contours and soundings (64 % GR4
h100, 56 % GR4 h30, 33 % JP44 h10 by the link/sounding test; by `u` outside the outer quarters it is
50–63 %). The smallest face-area half contains about half of the moves on each site (910 / 962 / 481
points).

## 2. Final-vertex subset restoration on GR4 hidden 100 m

For each subset, selected moved points of the mode-9 final vertex set were restored to their
parent-face centroid; the remaining points stayed at their mode-9 coordinates; the set was
retriangulated and solved with the same post-loop global QP. `probes` and `rawiso` are vs mode 0.
All rows insert 32 768 points; slivers<30 stay 63 402 (mode 0) vs 63 426–63 530 for the variants
(base mode 9 63 488). `geom` is the same variant mesh with free heights set to the base chart TIN P1
(geometry-only, no QP).

| subset | restored | BR mean / p95 (m) | FULL u50 / max° / loops | CROP u50 / max° | LARGE u50 / loops | LOC full mean / p95 | LOC crop mean / p95 | probes vs N0 mean / p95 / max (m) | rawiso common / worst (m) | geom BR mean | geom FULL u50 / loops |
|---|---:|---|---|---|---|---|---|---|---|---:|---|
| mode 9 base | 0 | 95.311 / 245.845 | 37 / 135.69 / 11 | 3 / 79.64 | 6 / 1 | 105.116 / 277.731 | 83.214 / 217.636 | 0.253 / 1.170 / 44.70 | 76 / 4388–4396 / 307.5 | 139.676 | 59 / 10 |
| mode 0 reference | — | 93.368 / 243.518 | 41 / 160.31 / 12 | 2 / 105.06 | 5 / 0 | 104.876 / 277.254 | 83.294 / 219.072 | 0 / 0 / 0 | exact | — | — |
| restore all moved | 1 819 | 95.144 / 245.375 | 41 / 163.66 / 11 | 3 / 84.97 | 7 / 1 | 105.170 / 278.031 | 83.409 / 216.938 | 0.237 / 1.105 / 44.99 | 77 / 4388–4397 / 314.7 | 139.554 | 60 / 10 |
| restore mid (near kept) | 1 156 | 95.327 / 246.436 | 45 / 164.47 / 11 | 2 / 82.40 | 6 / 1 | 105.154 / 278.228 | 83.349 / 217.639 | 0.241 / 1.116 / 45.00 | 76 / 4388–4396 / 307.7 | 139.602 | 55 / 10 |
| restore near (mid kept) | 663 | 95.148 / 245.309 | 41 / 121.93 / 11 | 2 / 82.33 | 9 / 1 | 105.131 / 277.425 | 83.294 / 217.121 | 0.250 / 1.151 / 44.69 | 77 / 4388–4398 / 314.6 | 139.628 | 58 / 10 |
| restore mid `u∈(0.25,0.75)` | 910 | 95.313 / 245.775 | 46 / 121.91 / 11 | 3 / 82.25 | 5 / 1 | 105.097 / 278.040 | 83.166 / 217.103 | 0.252 / 1.164 / 44.71 | 77 / 4388–4395 / 307.8 | 139.520 | 57 / 10 |
| restore near `u≤0.25 or ≥0.75` | 909 | 95.100 / 245.613 | 45 / 169.57 / 11 | 4 / 92.39 | 7 / 1 | 105.190 / 277.976 | 83.457 / 218.084 | 0.238 / 1.105 / 44.98 | 76 / 4388–4396 / 314.5 | 139.710 | 61 / 10 |
| restore dHidden ≤100 | 198 | 95.284 / 245.882 | 39 / 140.00 / 11 | 2 / 98.28 | 5 / 1 | 105.076 / 277.626 | 83.444 / 217.968 | 0.250 / 1.146 / 44.70 | 77 / 4388–4405 / 307.5 | 139.653 | 56 / 10 |
| restore dHidden ≤300 | 475 | 95.360 / 246.102 | 41 / 169.35 / 11 | 4 / 93.23 | 7 / 1 | 105.146 / 277.930 | 83.433 / 217.318 | 0.249 / 1.148 / 44.69 | 77 / 4388–4404 / 314.6 | 139.643 | 59 / 10 |
| restore dHidden >300 | 1 344 | 95.213 / 245.778 | 43 / 162.05 / 11 | 3 / 83.19 | 7 / 1 | 105.141 / 277.914 | 83.190 / 217.578 | 0.241 / 1.115 / 44.99 | 76 / 4388–4390 / 307.7 | 139.587 | 62 / 10 |
| restore offset <10 m | 996 | 95.213 / 245.254 | 40 / 140.05 / 11 | 3 / 77.94 | 6 / 1 | 105.122 / 277.765 | 83.225 / 217.912 | — | — | 139.735 | 60 / 10 |
| restore offset ≥100 m | 15 | 95.311 / 245.845 | 37 / 135.68 / 11 | 3 / 79.64 | 6 / 1 | 105.116 / 277.731 | 83.214 / 217.636 | — | — | 139.676 | 59 / 10 |
| restore small face area | 910 | 95.079 / 245.822 | 35 / 129.76 / 11 | 4 / 77.07 | 7 / 1 | 105.037 / 278.014 | 82.878 / 217.894 | — | — | 139.657 | 63 / 10 |

Mode 9 vs mode 0 probes: `mean 0.253 / p50 0.017 / p95 1.170 / max 44.70 m`, 6 460 / 9 579 probes
>1e-6, raw-unrounded hidden-100 segments common 76 / 4 388–4 396, worst directed 307.5 m / 272.2 m.

**Result of the final-set restoration.** No subset — interior, near-source, hidden-near, hidden-far,
offset-bin or face-shape — recovers mode 0: every GQP row stays in `BR 95.079–95.360 m` (mode 0
`93.368`), all 1–10 m worse than mode 0, and the geometry-only rows stay in `139.520–139.735 m` vs
base `139.676`. Restoring all 1 819 final moved positions changes `BR` by only −0.167 m (probes vs N0
mean 0.253→0.237 m); restoring mid-strip or near-source positions changes it by +0.016 / −0.163 m.
The final point offsets are not the carrier of the loss: the earlier moved splits change child-face
geometry and later centroid insertions, so the whole final vertex set/triangulation remains the
mode-9 one even when all moved points are put back on their parent centroids. The live-loop arm in
§4 is therefore the separating test: it changes what the scheduler does at the move itself.

## 3. Worst site, loop sites, and GR4 h30 / JP44 subsets

Localized ±250 m box around the mode-9 crop worst site `(27582,34789)` (raw hidden-100 segments,
#199 unexcused turn and local REF→RECON):

| prefix | local segs | u50 | max turn (site) | local REF→RECON mean / p95 / max (m) | nearest probe z (m) |
|---|---:|---:|---|---|---|
| mode 0 | 8 | 1 | 89.75° at (27579.0,34790.0) | 40.46 / 79.07 / 98.59 | 109.55 |
| mode 9 | 8 | 1 | 87.71° at (27578.9,34789.9) | 40.40 / 79.04 / 98.57 | 109.61 |
| mode 11 | 8 | 1 | 89.69° at (27579.0,34789.9) | 40.44 / 79.07 / 98.59 | 109.57 |
| final-set restore all | 8 | 1 | 86.49° at (27578.9,34789.8) | 40.40 / 79.03 / 98.56 | 109.61 |
| final-set restore mid | 8 | 1 | 87.63° at (27578.9,34789.8) | 40.40 / 79.04 / 98.57 | 109.61 |

The crop worst turn of mode 9 moved to `(27578.6,34790.4)`; in mode 11 it is `72.67°` at
`(28747.1,35856.7)` and mode 0's crop worst is `105.06°` at `(27580.6,34788.4)`. The mode-0 full
loops=12 vs mode-9/mode-11 loops=11 differs in small loops: mode 9/new mode 11 keeps a 907 m-perimeter
loop at `(33542.1,44115.6)` (inside the larger box, where mode 0's loop at `(33544.2,44326.0)` is
cut by the box edge) and a ~334 m loop at `(9872.6,25599.3)`; mode 11 restores the mode-0 small loop
at `(23662.3,7670.4)` (56 525 m² vs 54 722 m² in mode 9) and the tiny loop at `(9899.8,25644.3)`.
Mode 9 drops mode 0's 1 m² loop at `(9271.8,21852.6)`. No visible loop defect appears in the
full-plot metrics; the loop count difference is real geometry.

GR4 hidden 30 m subsets (all insert 32 768; base mode 9 `BR 130.738`, mode 0 `130.659`, geom base
`132.139`):

| subset | restored | BR mean / p95 (m) | FULL u50 / max° / loops | CROP u50 / max° | LOC full mean / p95 | geom BR mean |
|---|---:|---|---|---|---|---:|---:|
| mode 9 base | 0 | 130.738 / 628.749 | 288 / 174.35 / 28 | 1 / 62.90 | 22.141 / 69.688 | 132.139 |
| restore all moved | 1 923 | 130.694 / 628.749 | 285 / 174.35 / 28 | 1 / 62.90 | 22.144 / 69.589 | 132.155 |
| restore mid | 1 134 | 130.734 / 628.749 | 289 / 174.35 / 28 | 1 / 62.90 | 22.140 / 69.689 | 132.149 |
| restore near | 789 | 130.698 / 628.749 | 286 / 174.35 / 28 | 1 / 62.90 | 22.145 / 69.589 | 132.145 |
| restore dHidden ≤100 | 36 | 130.694 / 628.749 | 288 / 174.35 / 28 | 1 / 62.90 | 22.144 / 69.589 | 132.155 |
| restore dHidden >300 | 1 732 | 130.738 / 628.749 | 288 / 174.35 / 28 | 1 / 62.90 | 22.141 / 69.697 | 132.139 |
| restore small face area | 962 | 130.698 / 628.749 | 285 / 174.34 / 28 | 1 / 62.90 | 22.144 / 69.589 | 132.145 |

JP44 hidden 10 m subsets (all insert 16 384; base mode 9 `BR 128.215`, mode 0 `128.328`, geom base
`129.953`):

| subset | restored | BR mean / p95 (m) | FULL u50 / max° / loops | CROP u50 / max° | LOC full mean / p95 | geom BR mean |
|---|---:|---|---|---|---|---:|---:|
| mode 9 base | 0 | 128.215 / 469.087 | 96 / 160.69 / 19 | 1 / 50.14 | 117.630 / 363.786 | 129.953 |
| restore all moved | 960 | 128.260 / 469.087 | 96 / 160.69 / 19 | 1 / 50.15 | 117.584 / 363.786 | 129.904 |
| restore mid | 318 | 128.184 / 469.087 | 96 / 160.69 / 19 | 1 / 50.15 | 117.629 / 363.786 | 129.953 |
| restore near | 642 | 128.291 / 469.087 | 96 / 160.69 / 19 | 1 / 50.15 | 117.586 / 363.786 | 129.904 |
| restore dHidden ≤100 | 16 | 128.231 / 469.087 | 96 / 160.69 / 19 | 1 / 50.14 | 117.608 / 363.786 | 129.954 |
| restore dHidden >300 | 881 | 128.225 / 469.087 | 98 / 160.69 / 19 | 1 / 50.15 | 117.632 / 363.786 | 129.926 |
| restore small face area | 481 | 128.246 / 469.087 | 95 / 160.69 / 19 | 1 / 50.14 | 117.630 / 363.786 | 129.953 |

The same conclusion holds on both: final-set subset restorations are within ±0.2 m on BR and do not
recreate the other arm's mode-9 result; geometry-only and QP rows move together. The GR4 h100 loss is
therefore an insertion-history/triangulation effect of the mode-9 move set, not a final coordinate
offset, and the live-loop law change is the test that can remove it.

## 4. Mode 11 proofs and tests

Changed files: `src/interpolate/insert_generators.cpp`, `src/interpolate/insert_scheduler.h`,
`src/params/param_schema.cpp`, `tests/insert_scheduler_test.cpp`.

- Modes 0–10 unchanged: mode 0 and 9 hidden/x-ray `S0`/`S9` numbers reproduce `ORDER_QP.md`
  (`GR4 h100 S0 recon_br 10 609/93.368/243.518`, `S9 10 640/95.311/245.845`; `JP44 h10 S0
  3 901/128.328/469.087`; GR4 x-ray `S0 9 492/774/857`), and the default path does not enter the new
  branch.
- Mode 11 selects the exact mode-0 centroid candidate when the law point is not near source data,
  with payload, height, bracket, profile flags and warnings unchanged; it keeps the mode-9 guards,
  post-loop height solve, plateau guard, fallback and admission parity for near-source faces.
- `insert_scheduler_mode11_near_source_moves_mid_strip_keeps_centroid`: synthetic identical coarse
  face at `y=0` (near chart isobaths, within link 100 m) and `y=450` (mid-strip, 450 m away). On
  both, mode 9 moves the law point to `(37,30)` / `(37,480)`; mode 11 keeps `(37,30)` on the near
  face and returns the exact mode-0 centroid `(40,483)` with identical `z`, priority, target,
  spacing, benefit and bracket on the far face. Adding two cartographic soundings near the far face
  (spacing 40 m) makes it near-source by the sounding-spacing arm and mode 11 moves it again.
- `insert_scheduler_placement_laws_deterministic_and_invariant` now runs modes 1–11 on the real ENC
  fixture: two runs each byte-identical audit/mesh/depths, originals exact, brackets, topology,
  `dangling_interior_ends == 0` and `isobath_on_land == 0`.
- `scripts/lint.sh` on the four changed files passes clang-format, cppcheck and lizard; Release
  `leadline_tests` **592 test(s), 0 failed, 0 check failure(s)**; Debug `ctest` **3/3 passed**.

## 5. Full re-measurement: hidden-isobath sites

`S0/S9/S11` enable `--sched-post-loop-height`; all arms insert exactly the budget with identical
constraint vertices and surface flags. `local` is 25 m REF→RECON sampling; slivers and #151 are on the
whole final surface; `#151` is `dangling_interior_ends / isobath_on_land`. Inserted-kind splits:
GR4 h100 32 609/157/2 (coarse/ear/pocket) all arms; GR4 h30 32 397/369/2 all arms; JP44 h10 S0
16 329/25/30, S9 and S11 16 328/26/30.

### GR4APP12 hidden 100 m (32 768 inserted, 147 193 triangles)

| arm | `recon_br` n / mean / p95 (m) | FULL uexc50 / max° / loops (worst) | CROP uexc50 / max° (worst) | LARGE uexc50 / max° / loops (worst) | local FULL mean / p95 | local CROP mean / p95 | slivers<30 | #151 |
|---|---|---|---|---|---|---|---|---|
| S0 | 10 609 / 93.368 / 243.518 | 41 / 160.31 / 12 (16169.7,9044.3) | 2 / 105.06 (27580.6,34788.4) | 5 / 109.46 / 0 (26134.2,36221.7) | 104.876 / 277.254 | 83.294 / 219.072 | 63 402 | 0 / 0 |
| S9 | 10 640 / 95.311 / 245.845 | 37 / 135.69 / 11 (26133.5,36218.7) | 3 / 79.64 (27578.6,34790.4) | 6 / 131.50 / 1 (26133.6,36219.6) | 105.116 / 277.731 | 83.214 / 217.636 | 63 488 | 0 / 0 |
| S11 | 10 653 / 93.538 / 243.875 | 38 / 133.66 / 11 (26133.9,36218.9) | 4 / 72.67 (28747.1,35856.7) | 4 / 125.96 / 1 (26133.8,36220.4) | 104.823 / 276.820 | 83.085 / 216.931 | 63 426 | 0 / 0 |

Local LARGER mean/p95 (m): S0 94.404/231.017, S9 94.558/231.053, S11 94.088/228.912. N11 (post-loop
off) `recon_br` 10 663/93.215/242.306, FULL uexc50 30 max 154.34 loops 12, CROP 3/58.99, LARGE 5/104.84
loops 1, local full 100.254/270.083, slivers 63 426, #151 0/0.

### GR4APP12 hidden 30 m (32 768 inserted, 150 069 triangles)

| arm | `recon_br` n / mean / p95 (m) | FULL uexc50 / max° / loops (worst) | CROP uexc50 / max° | LARGE uexc50 / max° / loops | local FULL mean / p95 | local CROP mean / p95 | slivers<30 | #151 |
|---|---|---|---|---|---|---|---|---|
| S0 | 21 787 / 130.659 / 628.749 | 288 / 174.34 / 28 (17554.5,17452.8) | 1 / 62.90 (29177.6,36008.6) | 27 / 103.77 / 2 | 22.145 / 69.589 | 15.698 / 34.274 | 68 826 | 0 / 0 |
| S9 | 21 775 / 130.738 / 628.749 | 288 / 174.35 / 28 (17554.5,17452.8) | 1 / 62.90 (29177.6,36008.6) | 27 / 103.73 / 2 | 22.141 / 69.688 | 15.698 / 34.274 | 68 860 | 0 / 0 |
| S11 | 21 784 / 130.686 / 628.749 | 290 / 174.34 / 28 (17554.5,17452.8) | 1 / 62.90 (29177.6,36008.6) | 27 / 103.73 / 2 | 22.113 / 69.689 | 15.698 / 34.274 | 68 827 | 0 / 0 |

Local LARGER mean/p95: S0 16.435/46.072, S9 16.435/46.072, S11 16.435/46.072. N11 `recon_br`
21 780/130.700/628.749, FULL 290/146.32 loops 27, CROP 1/62.90, LARGE 30/103.50 loops 2, slivers
68 827, #151 0/0.

### JP44MONC hidden 10 m (16 384 inserted, 61 641 triangles)

| arm | `recon_br` n / mean / p95 (m) | FULL uexc50 / max° / loops (worst) | CROP uexc50 / max° | LARGE uexc50 / max° / loops | local FULL mean / p95 | local CROP mean / p95 | slivers<30 | #151 |
|---|---|---|---|---|---|---|---|---|
| S0 | 3 901 / 128.328 / 469.087 | 96 / 160.69 / 19 (1645.7,4789.9) | 1 / 50.09 (9025.3,10064.2) | 37 / 142.16 / 9 | 117.595 / 363.786 | 204.905 / 416.908 | 22 265 | 0 / 7 |
| S9 | 3 905 / 128.215 / 469.087 | 96 / 160.69 / 19 (1645.7,4789.9) | 1 / 50.14 (9025.2,10064.3) | 37 / 142.16 / 9 | 117.630 / 363.786 | 204.907 / 416.908 | 22 296 | 0 / 7 |
| S11 | 3 907 / 128.156 / 469.087 | 94 / 160.69 / 19 (1645.7,4789.9) | 1 / 50.13 (9025.2,10064.3) | 37 / 142.16 / 9 | 117.612 / 363.786 | 204.907 / 416.908 | 22 299 | 0 / 7 |

Local LARGER mean/p95: S0 172.319/416.484, S9 172.316/416.484, S11 172.317/416.484. N11 `recon_br`
3 955/144.307/520.758, FULL 104/160.69 loops 20, CROP 1/76.54, LARGE 39/142.16 loops 9, slivers
22 299, #151 0/7. (The JP44 hidden `isobath_on_land=7` is the unchanged baseline present before any
placement law; no #151 rule was changed.)

### Surface probes and raw unrounded hidden-level segments (vs S0)

| site | comparison | probe n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | max Δz coordinate | raw iso common / total | worst raw iso N0→S / S→N0 (m) |
|---|---|---:|---|---:|---|---:|---|
| GR4 h100 | S0→S9 | 9 579 | 0.2528 / 0.0168 / 1.1696 / 44.70 | 6 460 | (26469.19,48109.33) 344.36→389.06 | 76 / 4 388–4 396 | 307.51 / 272.18 |
| GR4 h100 | S0→S11 | 9 579 | 0.0735 / 0.0013 / 0.1904 / 31.21 | 6 444 | (26091.06,48109.33) 374.04→405.25 | 76 / 4 388–4 408 | 288.09 / 272.20 |
| GR4 h30 | S0→S9 | 9 592 | 0.1877 / 0.0076 / 0.6842 / 58.68 | 6 425 | (26469.19,48109.33) 324.13→382.81 | 8 795 / 11 119–11 111 | 37.59 / 37.81 |
| GR4 h30 | S0→S11 | 9 592 | 0.0753 / 0.0002 / 0.1404 / 39.63 | 6 380 | (26469.19,48109.33) 324.13→363.76 | 8 795 / 11 119–11 115 | 37.59 / 37.81 |
| JP44 h10 | S0→S9 | 9 660 | 0.00405 / 0.00005 / 0.0219 / 0.441 | 5 676 | (466.78,26072.18) 16.10→15.66 | 503 / 932–933 | 20.47 / 22.80 |
| JP44 h10 | S0→S11 | 9 660 | 0.00088 / 0.00001 / 0.0020 / 0.441 | 5 565 | (466.78,26072.18) 16.10→15.66 | 503 / 932–933 | 20.48 / 22.80 |

Mode 11 reduces the surface and hidden-level change versus mode 9 by ~2–4× on GR4 h100 and JP44
hidden, while moving the GR4 h100 crop worst turn by −32.4° and the full `unexc50` by −3.

## 6. Full re-measurement: product x-rays (4096 inserted)

All arms insert 4 096 points with the same coarse/ear/pocket splits (JP44MONC 3 964/32/100,
GR3CFQQK 4 069/23/4, GR4APP12 4 087/9/0); #151 is `0 / 0` on every run.

| chart | arm | segments | unexcused | loops | unsupported | level_mark | deg segs | max unexc turn (worst site) | slivers<30 | #151 |
|---|---|---:|---:|---:|---:|---:|---:|---|---:|---|
| JP44MONC | S0 | 24 184 | 1 460 | 170 | 22 | 20 | 762 | 170.8° (1622.7,14305.2) | 29 070 | 0 / 0 |
| JP44MONC | S9 | 24 195 | 1 432 (−28) | 170 | 22 | 20 | 761 | 170.8° (1622.7,14305.2) | 29 075 | 0 / 0 |
| JP44MONC | S11 | 24 192 | 1 433 (−27) | 170 | 22 | 20 | 760 | 170.8° (1622.7,14305.2) | 29 065 | 0 / 0 |
| JP44MONC | N11 (no post-loop) | 24 617 | 1 471 | 177 | 28 | 19 | 791 | 175.7° (39355.3,25024.8) | 29 065 | 0 / 0 |
| GR3CFQQK | S0 | 583 358 | 10 744 | 1 033 | 39 | 3 | 3 072 | 170.7° (72973.4,32410.2) | 112 712 | 0 / 0 |
| GR3CFQQK | S9 | 583 346 | 10 752 (+8) | 1 033 | 39 | 3 | 3 074 | 170.7° (72973.4,32410.2) | 112 724 | 0 / 0 |
| GR3CFQQK | S11 | 583 346 | 10 747 (+3) | 1 033 | 39 | 3 | 3 074 | 170.7° (72973.4,32410.2) | 112 719 | 0 / 0 |
| GR3CFQQK | N11 (no post-loop) | 584 258 | 10 770 | 1 034 | 47 | 3 | 3 103 | 167.7° (72766.0,32889.0) | 112 719 | 0 / 0 |
| GR4APP12 | S0 | 360 088 | 9 492 | 774 | 2 | 2 | 857 | 173.4° (14630.1,28916.6) | 72 311 | 0 / 0 |
| GR4APP12 | S9 | 360 088 | 9 492 (0) | 774 | 2 | 2 | 857 | 173.4° (14630.1,28916.6) | 72 310 | 0 / 0 |
| GR4APP12 | S11 | 360 088 | 9 492 (0) | 774 | 2 | 2 | 857 | 173.4° (14630.1,28916.6) | 72 311 | 0 / 0 |
| GR4APP12 | N11 (no post-loop) | 360 088 | 9 498 | 774 | 2 | 2 | 857 | 173.4° (14630.1,28916.6) | 72 311 | 0 / 0 |

Against the #231 collinear-vertex chord noise floor (−55 … +75 unexcused product breaks): S11 is
**JP44MONC −27**, **GR3CFQQK +3**, **GR4APP12 0** — all inside the floor (S9 is −28 / +8 / 0). N11 vs
mode-0 N0 (1 474 / 10 817 / 9 498) is −3 / −47 / 0. S11 is closer to S0 than S9 on unexcused breaks on
JP44 and GR3, and identical to S0 on GR4.

X-ray probes and raw unrounded all-level iso segments:

| chart | comparison | probe n | Δz mean / p95 / max (m) | probes >1e-6 | raw iso common / total | worst raw iso N0→S / S→N0 (m) |
|---|---|---:|---|---:|---|---|
| JP44MONC | S0→S9 | 9 697 | 0.000216 / 0.000101 / 0.1007 | 1 247 | 19 365 / 24 184–24 195 | 39.55 / 33.60 |
| JP44MONC | S0→S11 | 9 697 | 0.000099 / 0.000043 / 0.1007 | 1 105 | 19 370 / 24 184–24 192 | 39.50 / 33.60 |
| GR3CFQQK | S0→S9 | 8 760 | 0.00296 / 0.000033 / 2.706 | 639 | 550 236 / 583 358–583 346 | 79.06 / 96.96 |
| GR3CFQQK | S0→S11 | 8 760 | 0.00132 / 0.000014 / 2.711 | 599 | 550 236 / 583 358–583 346 | 79.06 / 96.97 |
| GR4APP12 | S0→S9 | 9 592 | 0.0649 / 0.2339 / 10.040 | 2 642 | 360 088 / 360 088–360 088 | 0 / 0 |
| GR4APP12 | S0→S11 | 9 592 | 0 / 0 / 0 | 0 | 360 088 / 360 088–360 088 | 0 / 0 |

Mode 11 is exactly mode 0 on GR4APP12 x-ray (probes and raw iso identical; mode 9 moves probes up to
10.04 m with identical iso segments) and halves the probe change of mode 9 on JP44/GR3, while staying
inside the #231 floor.

## Verdict

1. **Subset diagnosis.** In the mode-9 final vertex set, restoring moved points — any chart-derived
   subset (near/mid strip, `u` quarter, offset bin, face area) or post-hoc hidden-near/far subset — to
   their parent centroids does not recover mode 0: GR4 h100 `recon_br` stays 95.08–95.36 m vs mode 0
   93.368 m; restoring all 1 819 moves changes it only 95.311→95.144 m; geometry-only changes only
   139.676→139.554 m. The final point offset is not the mechanism; the moved splits alter the live
   insertion history/whole final vertex set and triangulation. The isolating live-loop rule is the
   near/mid criterion in §4: keeping centroids in the mid-strip while moving only near-source shape
   points changes GR4 h100 `recon_br` mean/p95 95.311/245.845 → 93.538/243.875 (mode 0
   93.368/243.518), local full mean 105.116 → 104.823 (mode 0 104.876), local crop/larger means
   improve too, and full `unexc50`/loops 37/11 → 38/11 (mode 0 41/12), crop max turn 79.64→72.67°
   (mode 0 105.06°), larger `unexc50` 6→4 (mode 0 5).
2. **Mode 11 result.** It removes most of the intrinsic GR4 h100 placement loss and is parity/slight
   plus on GR4 h30 (BR +0.027 m mean, p95 equal; local full mean −0.032 m; `unexc50` +2, loops/slivers
   equal) and JP44 h10 (BR −0.172 m mean, p95 equal; local full mean +0.017 m; full `unexc50` −2;
   loops unchanged). It still does not beat mode 0 everywhere: GR4 h100 BR is +0.170 m mean / +0.357 m
   p95, crop `unexc50` is 4 vs 2 (S9 3), and larger-box loops remain 1 vs 0; GR4 h30 full `unexc50`
   is 290 vs 288 and GR4 hidden slivers are +24/+1/+34 over S0 on h100/h30/JP44.
3. **Product x-rays.** S11 unexcused deltas vs S0 are JP44MONC −27, GR3CFQQK +3, GR4APP12 0, all
   inside the #231 −55…+75 floor; S9 is −28 / +8 / 0. Loops/unsupported/level_mark are unchanged vs
   S0; max unexcused turn unchanged on all three; sliver counts are −5 / +7 / 0. Mode 11 halves the
   probe change vs mode 9 on JP44/GR3 and is bit-identical to mode 0 on GR4APP12 x-ray.
4. **Decision.** No default change: mode 0 remains the product scheduler and `--sched-post-loop-height`
   remains off. Mode 11 is retained as opt-in experimental evidence that the strip-interior
   shape-law movement is the causal class and that limiting shape points to chart-derived near-source
   distances recovers most of the GR4 hidden 100 m loss without a per-chart constant. The remaining
   GR4 h100 crop `unexc50`/BR loss and the distinct loop set belong to #232 mesh-changing relaxation
   or a farther-reaching placement law, not to a default promotion.
