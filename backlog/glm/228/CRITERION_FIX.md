# CRITERION_FIX — #228 sliver mechanism and guarded placement point (mode 7)

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `b1b437f`; product default stays `--sched-placement-law 0`; no product surface, #151
> invariant or default changed.
> Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs, diagnostics and temporary tools are under `/tmp/opencode/crit/` (not committed).

## Commands

Build:

```
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build/debug
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release
```

Product x-ray (4096 points; `N = 0, 5, 6`):

```
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law N
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

GR4APP12 hidden 30 m / 100 m (32768 points, frozen #216 command):

```
build/release/crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart \
  --holdout 30 --sample-step 25 --densify-max-depth 0 --variant canonical --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --plot-center 29788.2 35392.4 \
  --holdout-plot plot --holdout-records rec --sched-placement-law N
```

GR4 hidden 100 m uses `--holdout 100 --plot-center 30807.4357 36365.4212`. JP44MONC hidden 10 m
(16384 points, frozen #216/#223 command):

```
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot \
  --holdout-records rec --sched-placement-law N
```

Full instrument (crop + larger box + full plot, surface probes, raw unrounded `contourLevel`
segments, slivers<30, #151 invariants) used a temporary tool built from the same frozen flags:

```
/tmp/opencode/crit/mech_lab_crit hidden <gr4_h30|gr4_h100|jp44_h10> N prefix
/tmp/opencode/crit/mech_lab_crit xray <GR4APP12|JP44MONC|GR3CFQQK> N prefix
/tmp/opencode/crit/mech_lab_crit compare prefix_N0 prefix_N
```

Compilation: `c++ -std=c++20 -O3 -DNDEBUG -Isrc /tmp/opencode/crit/mech_lab_new.cpp
build/release/libleadline_lab.a build/release/libleadline_product.a -o /tmp/opencode/crit/mech_lab_crit`.
The tool reads the same `SurfaceParams`/flags as the frozen commands; it writes 100×100 world probe
grids and raw level segments, and calls `checkIsobathInvariants` on the final TIN. The mechanism
diagnostics in §1 were temporary counters in `proposeCoarseHybrid`, `chooseCavityPoint` and
`InsertScheduler::insert` in `build/diag`; they did not change scheduling, ranking or heights and were
removed before the committed build.

## 1. Sliver mechanism

### 1.1 Per-insertion accounting

The diagnostic tracked the exact global sliver count (`minAngle < 30°`) from the initial mesh and
decomposed every insertion into:

- `child`: sliver count among the three triangles formed by splitting the owner face at the inserted
  point (before Lawson legalization);
- `immediate`: `child - ownerSliver`;
- `lawson`: post-insertion global sliver delta minus `immediate` (Lawson flips replacing old faces);
- `net`: exact global sliver count change of that insertion (`immediate + lawson`).

Sliver counts before insertions are identical in both arms (same chart and initial mesh).

| site | arm | start | end | childSliversSum | immediate | lawson | net | net>0 / net<0 |
|---|---|---:|---:|---:|---:|---:|---:|---|
| GR4 h30 | 0 | 67 718 | 68 824 | 70 058 | +67 292 | −66 186 | +1 106 | 8 197 / 8 078 |
| GR4 h30 | 5 | 67 718 | 92 999 | 73 174 | +69 799 | −44 518 | +25 281 | 19 787 / 5 988 |
| GR4 h100 | 0 | 61 127 | 63 401 | 70 042 | +67 353 | −65 079 | +2 274 | 8 525 / 7 554 |
| GR4 h100 | 5 | 61 127 | 85 874 | 73 962 | +70 485 | −45 738 | +24 747 | 19 589 / 6 111 |
| JP44 h10 | 0 | 21 617 | 22 262 | 35 109 | +33 242 | −32 597 | +645 | 4 702 / 4 484 |
| JP44 h10 | 5 | 21 617 | 25 510 | 36 111 | +33 285 | −29 392 | +3 893 | 6 705 / 4 931 |

The excess comes from fewer slivers removed after the split, not from a large excess of
sliver-classified children alone: on GR4 h100 `childSliversSum` rises +3 920 while the net rises
+22 473 because the Lawson removal term is 19 341 slivers weaker. The decisive variable is child
degeneracy, not the binary `<30°` count: on GR4 h100 insertions with `childMin < 5°` are 1 064 in
mode 0 and 13 333 in mode 5; their net contribution is +1 853 (mode 0) and +17 276 (mode 5, 70% of
its total net growth). On GR4 h30 the same bucket has 1 110 mode-0 insertions (net +1 853) and
14 166 mode-5 insertions (net +18 919, 75% of total). On JP44 h10: 456 / net +513 versus 4 066 / net
+3 272.

### 1.2 Law-point children versus centroid children at proposal time

Per proposal inside `proposeCoarseHybrid` (mode 5; only proposals where the chosen law point differs
from the centroid), angles are physical world angles of the three children around the point and
`edge<0.1` is the point's minimum perpendicular distance to a face edge divided by the opposite
vertex altitude (the centroid has 0.333 on all three edges).

| site | moved proposals | child min mean law / centroid | child max mean law / centroid | child slivers mean law / centroid | law worse min / max / slivers | law better slivers | edge<0.1 | child max>170° | child min<10° |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GR4 h30 | 560 128 | 5.11° / 12.28° | 164.65° / 151.84° | 2.466 / 2.336 | 93.0% / 82.4% / 22.95% | 9.47% | 39.5% | 44.5% | 83.4% |
| GR4 h100 | 536 218 | 5.67° / 13.07° | 163.33° / 150.28° | 2.444 / 2.313 | 92.5% / 81.6% / 23.01% | 9.32% | 39.0% | 40.3% | 80.1% |
| JP44 h10 | 142 826 | 7.80° / 14.07° | 160.18° / 148.21° | 2.293 / 2.276 | 91.3% / 82.6% / 17.14% | 13.04% | 27.5% | 31.5% | 67.4% |

The law point makes a worse minimum angle than the centroid on 91–93% of moved proposals and a
worse maximum angle on 82–83%.

### 1.3 Cavity objective and candidate grid

In `chooseCavityPoint` the primary score is `cavityDestroyed`; the child shape score is only a
tie-break. `lawCandidates(g, true)` includes `appendCavityEdgeForI`, which places candidates exactly
along the three edges at fractions 0.1–0.9. After integer quantization a point on an edge can land
strictly inside the face at a sub-grid offset, passing `strictlyInsideTriangle` and `lawPointUsable`
(distance is checked only to the three corners, not to the edges). It then lies in the circumcircles
of thin neighbours across that edge and wins the destroyed score.

| site | cavity calls | chosen destroyed > best-shape destroyed | chosen min worse than best-shape min | chosen has more child slivers than best-shape | of those, chosen destroyed higher |
|---|---:|---:|---:|---:|---:|
| GR4 h30 | 568 266 | 535 451 (94.2%) | 470 176 (82.7%) | 67 397 (11.9%) | 67 397 |
| GR4 h100 | 543 155 | 504 004 (92.8%) | 447 583 (82.4%) | 57 043 (10.5%) | 57 043 |
| JP44 h10 | 145 827 | 109 994 (75.4%) | 100 030 (68.6%) | 10 973 (7.5%) | 10 973 |

Worst proposal sites (world coordinates in metres; `law` = mode-5 point, `cen` = centroid;
`ratio` = minimum edge-distance fraction):

```
GR4 h30  law=(36628.3674,44281.3820)  cen=(36679.0258,44257.5463)  lsli=3 csli=2
         lmin=9.7e-5° lmax=179.999806° cmin=29.58° cmax=120.61° ratio=9.64e-7
GR4 h30  law=(6739.8637,20147.0929)   cen=(6804.5078,20158.7514)  lsli=3 csli=2
         lmin=1.66e-5° lmax=179.999967° ratio=1.64e-7
GR4 h100 law=(9589.2228,26798.4037)   cen=(9657.3426,26842.9608)  lsli=3 csli=2
         lmin=6.11e-5° lmax=179.999878° cmin=29.91° cmax=120.17° ratio=6.14e-7
GR4 h100 law=(35052.0308,36506.5304)  cen=(35045.9269,36252.5585)  lsli=3 csli=2
         lmin=0° lmax=179.999999° cmin=29.42° cmax=120.98° ratio=2.32e-9
JP44 h10 law=(624.3446,26230.2705)    cen=(696.9530,26263.8582)   lsli=3 csli=2
         lmin=1.87e-5° lmax=179.999962° cmin=29.65° cmax=120.59° ratio=1.87e-7
JP44 h10 law=(34401.4580,25868.9823)  best=(34433.5487,25866.3150) lsli=3 csli=1
         lmin=1.40e-4° lmax=179.999720° cmin=4.81° cmax=170.21° destroyed=1.353
```

### 1.4 Lawson flips, future insertions and QP relaxation

- The insertion and its Lawson star legalization are the immediate mechanism: the near-edge child
  slivers are not all removed by the local flip legalization (the Lawson removal term is 19 341
  weaker on GR4 h100); the net delta is concentrated in the `childMin < 5°` bucket above. Later
  insertions inherit the changed triangulation and face order: repeated proposals diverge after the
  first moved split, which is why the net difference persists to the final mesh.
- QP relaxation is not a direct source of planar sliver growth: `LocalRelaxer::relax` writes vertex
  depths only via `LiveCdt::setDepth`; vertex `(x,y)` coordinates and triangle angles are unchanged
  by relaxation. Heights can affect later candidate ordering through the height-evidence queue, but
  all counts above are measured on the actual relaxed insertion sequence.
- The guard test in §2 isolates the point criterion: rejecting the near-edge cavity point and keeping
  the centroid restores the insertion/gate sequence to mode 0 where no admissible point exists.

## 2. Implementation: opt-in mode 7 guard

`--sched-placement-law 7` keeps the mode-4/5 hybrid height-evidence gate/order, centroid-held payload,
centroid fallback, and exact-level plateau guard. Inside `chooseCavityPointGuarded`:

1. The centroid is always an admissible candidate, with its own destroyed score and child score.
2. A non-centroid candidate is admissible only if all three child-shape comparisons against the
   centroid hold (tolerance `1e-9`):
   - `slivers(cand) <= slivers(centroid)` (`minAngle < 30°` children);
   - `worstMax(cand) <= worstMax(centroid)`;
   - `worstMin(cand) >= worstMin(centroid)`.
3. Every child must satisfy the law's own angle bounds: `worstMin >= 20°` (`kLawMinMetricAngleDeg`)
   and `worstMax <= max(60°, placementAngleDeg)` (default 140°). These are the existing law
   parameters, not per-chart constants.
4. Among admissible candidates it chooses the highest `cavityDestroyed`, ties by `betterLawScore`.
   If the centroid wins, `proposeCoarseHybrid` returns the exact mode-0 `base` candidate.

No budget, spacing, land, bracket, strictly-interior, exact-predicate or #151 rule changed. Mode 0
output is bit-identical to base: product ISO bodies match `228fix` after the header, and hidden
mode-0 `recon_br` values match exactly (`g30 21792/130.635/628.749`, `g100 10652/93.264/242.251`,
`j10 3953/144.375/520.758`).

Tests:
- `insert_scheduler_mode6_guard_rejects_sliver_law_point_keeps_centroid` builds a 100×200 m
  rectangular coarse-face chart and checks mode 5 moves every coarse proposal to a point with a
  steeper child (`min < 20°` or `max > 140°` or worse than centroid), while mode 7 keeps the centroid
  for every such face.
- `insert_scheduler_placement_laws_deterministic_and_invariant` now covers modes 1–6: two runs each,
  audit/mesh equality, originals exact, brackets, topology, `dangling_interior_ends == 0`,
  `isobath_on_land == 0`; plus the existing mode-0 untouched check.
- Debug `ctest` 3/3 passed; Release `leadline_tests` `582 test(s), 0 failed, 0 check failure(s)`;
  `scripts/lint.sh` on all changed files passes (clang-format, cppcheck, lizard).

## 3. Re-measurement with the full instrument

All arms insert exactly the budget (32 768 / 16 384 / 4 096) with identical constraint vertices and
surface flags. `recon_br` is the bench bracketed deviation; `local` is every 25 m along REF segments
in the view to nearest RECON segment (`n` in parentheses); worst turn coordinates are
`maxUnexc10` coordinates or the worst turn10 coordinate where noted. `slivers<30` is the final
whole-surface count, shown on the crop row for each arm; the single-arm counts are repeated in the
paragraph below each table.

### 3.1 GR4APP12 hidden 30 m (`--sched-budget 32768`, 150 069 triangles)

| view (bbox) | arm | RECON segs | unexc50 | maxUnexc10 (worst coord) | loops | local n / mean / p95 / max (m) | slivers<30 |
|---|---|---:|---:|---|---:|---|---:|
| crop `28988.20,34592.40,30588.20,36192.40` | 0 | 214 | 1 | 62.90° (29177.6,36008.6) | 0 | 322 / 15.698 / 34.274 / 132.506 | 68 826 |
| crop | 5 | 214 | 1 | 62.90° (29177.6,36008.6) | 0 | 322 / 15.698 / 34.274 / 132.506 | 92 999 |
| crop | 6 | 214 | 1 | 62.90° (29177.6,36008.6) | 0 | 322 / 15.698 / 34.274 / 132.506 | 69 496 |
| larger `25788.20,31392.40,33788.20,39392.40` | 0 | 1 253 | 30 | 103.50° (31126.1,33548.0) | 2 | 1 337 / 16.433 / 46.072 / 93.948 | — |
| larger | 5 | 1 252 | 25 | 108.15° (32008.7,38919.4) | 2 | 1 337 / 16.137 / 46.072 / 93.948 | — |
| larger | 6 | 1 255 | 33 | 103.30° (25987.9,35571.6) | 2 | 1 337 / 16.422 / 46.072 / 93.948 | — |
| full | 0 | 11 102 | 289 | 146.30° (17341.8,26253.1) | 27 | 13 382 / 22.569 / 72.042 / 286.378 | — |
| full | 5 | 11 091 | 343 | 122.16° (36621.7,45203.1) | 26 | 13 382 / 23.224 / 71.919 / 367.044 | — |
| full | 6 | 11 110 | 308 | 131.24° (16863.9,7608.1) | 27 | 13 382 / 22.488 / 71.735 / 277.907 | — |

Hidden bench `recon_br` (n / mean / p95 m; unbounded mean): mode 0 `21792 / 130.635 / 628.749`
(183.635); mode 5 `21831 / 130.651 / 625.728` (189.692); mode 7 `21788 / 130.687 / 628.749`
(181.847). Guard slivers: 92 999 → 69 496 (baseline 68 826; +670, +0.97%).

### 3.2 GR4APP12 hidden 100 m (`--sched-budget 32768`, 147 193 triangles)

| view (bbox) | arm | RECON segs | unexc50 | maxUnexc10 (worst coord) | loops | local n / mean / p95 / max (m) | slivers<30 |
|---|---|---:|---:|---|---:|---|---:|
| crop `26807.44,32365.42,34807.44,40365.42` | 0 | 563 | 2 | 62.35° (28765.4,35853.9) | 0 | 2 313 / 75.725 / 204.083 / 285.454 | 63 402 |
| crop | 5 | 553 | 4 | 69.69° (27909.0,34458.3) | 0 | 2 313 / 76.929 / 202.961 / 340.137 | 85 874 |
| crop | 6 | 569 | 3 | 85.80° (27582.0,34789.0) | 0 | 2 313 / 77.846 / 208.036 / 351.981 | 64 076 |
| larger `22807.44,28365.42,38807.44,44365.42` | 0 | 1 060 | 7 | 119.29° (26134.0,36221.0) | 0 | 4 559 / 88.397 / 225.454 / 359.894 | — |
| larger | 5 | 1 070 | 7 | 80.38° (26134.6,36222.9) | 0 | 4 559 / 86.357 / 216.665 / 394.917 | — |
| larger | 6 | 1 070 | 8 | 133.47° (26133.5,36219.3) | 1 | 4 559 / 89.271 / 229.560 / 361.502 | — |
| full | 0 | 4 428 | 34 | 153.85° (10988.2,23596.2) | 11 | 18 410 / 99.835 / 269.808 / 523.764 | — |
| full | 5 | 4 528 | 48 | 151.22° (16539.3,10158.4) | 16 | 18 410 / 103.975 / 284.365 / 604.874 | — |
| full | 6 | 4 429 | 44 | 154.32° (32557.4,53676.2) | 12 | 18 410 / 101.410 / 272.335 / 523.248 | — |

Hidden bench `recon_br`: mode 0 `10652 / 93.264 / 242.251` (126.739); mode 5 `10877 / 95.015 /
248.685` (147.295); mode 7 `10658 / 93.305 / 244.927` (126.984). Guard slivers: 85 874 → 64 076
(baseline 63 402; +674, +1.06%).

### 3.3 JP44MONC hidden 10 m (`--sched-budget 16384`, 61 641 triangles)

| view (bbox) | arm | RECON segs | unexc50 | maxUnexc10 (worst coord) | loops | local n / mean / p95 / max (m) | slivers<30 |
|---|---|---:|---:|---|---:|---|---:|
| crop `7136.15,7839.27,15136.15,15839.27` | 0 | 13 | 1 | 76.54° (9023.0,10066.7) | 0 | 819 / 201.472 / 416.993 / 513.315 | 22 265 |
| crop | 5 | 14 | 1 | 59.80° (9024.5,10065.0) | 0 | 819 / 200.150 / 416.993 / 513.299 | 25 511 |
| crop | 6 | 13 | 1 | 78.80° (9022.8,10067.0) | 0 | 819 / 201.362 / 416.993 / 513.315 | 22 683 |
| larger `3136.15,3839.27,19136.15,19839.27` | 0 | 164 | 39 | 142.16° (4156.3,6159.6) | 9 | 3 478 / 171.731 / 416.738 / 1899.316 | — |
| larger | 5 | 178 | 44 | 142.16° (4156.3,6159.6) | 10 | 3 478 / 172.970 / 461.744 / 1899.316 | — |
| larger | 6 | 163 | 39 | 142.16° (4156.3,6159.6) | 9 | 3 478 / 171.715 / 416.738 / 1899.316 | — |
| full | 0 | 911 | 106 | 160.69° (1645.7,4789.9) | 20 | 10 586 / 117.063 / 363.301 / 807.780 | — |
| full | 5 | 958 | 99 | 160.69° (1645.7,4789.9) | 22 | 10 586 / 117.810 / 374.270 / 807.780 | — |
| full | 6 | 907 | 103 | 160.69° (1645.7,4789.9) | 20 | 10 586 / 116.633 / 363.227 / 807.780 | — |

Hidden bench `recon_br`: mode 0 `3953 / 144.375 / 520.758` (100.501); mode 5 `3995 / 138.490 /
508.578` (140.118); mode 7 `3981 / 145.619 / 519.584` (101.135). Guard slivers: 25 511 → 22 683
(baseline 22 265; +418, +1.88%).

#151 invariants: product x-rays all report `dangling_interior_ends=0 isobath_on_land=0` (modes 0,5,6,
9 runs total). Hidden GR4 h30/h100 report `dangling=0 land=0` in all arms. Hidden JP44 h10 reports
`dangling=0` in all arms and `land=7` for mode 0, `10` for mode 5, `7` for mode 7; the baseline 7 is
present before any law point, and mode 7 keeps the baseline count while mode 5 adds 3. No #151 rule
or validation was changed.

### 3.4 Product x-rays (4096 points, canonical + QP relax)

| chart | arm | inserted | unexcused | loops | unsupported | level_mark | deg segs | max unexc turn | slivers<30 | #151 dangling/land |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| JP44MONC | 0 | 4096 | 1477 | 177 | 28 | 19 | 791 | 175.7° | 29 070 | 0 / 0 |
| JP44MONC | 5 | 4096 | 1441 | 177 | 28 | 19 | 748 | 170.8° | 29 248 | 0 / 0 |
| JP44MONC | 6 | 4096 | 1456 | 175 | 26 | 19 | 773 | 170.8° | 29 067 | 0 / 0 |
| GR3CFQQK | 0 | 4096 | 10817 | 1034 | 47 | 3 | 3102 | 167.7° | 112 712 | 0 / 0 |
| GR3CFQQK | 5 | 4096 | 11015 | 1025 | 51 | 3 | 3062 | 172.5° | 113 397 | 0 / 0 |
| GR3CFQQK | 6 | 4096 | 10828 | 1027 | 48 | 3 | 3098 | 167.7° | 112 709 | 0 / 0 |
| GR4APP12 | 0 | 4096 | 9498 | 774 | 2 | 2 | 857 | 173.4° | 72 311 | 0 / 0 |
| GR4APP12 | 5 | 4096 | 9491 | 774 | 2 | 2 | 857 | 173.4° | 72 899 | 0 / 0 |
| GR4APP12 | 6 | 4096 | 9498 | 774 | 2 | 2 | 857 | 173.4° | 72 370 | 0 / 0 |

Against the #231 noise floor (−55 … +75 unexcused product breaks): JP44MONC mode 7 is −21 and GR3
+11 (both inside); GR4APP12 is 0 and all other counts equal mode 0. Guard slivers on x-rays:
JP44 −3, GR3 −3, GR4 +59 (all within 0.15% of baseline), versus mode 5 +178 / +685 / +588.

### 3.5 Surface probes and raw unrounded iso-segment diffs

Probes are the fixed 100×100 world grid per site; `common/total` is exact unrounded `contourLevel`
segment-set equality; worst is max sampled distance in either direction.

| site | comparison | probe n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | max Δz coord (z0→zN) | raw iso common / total | worst raw iso (m; coord) |
|---|---|---:|---|---:|---|---:|---|
| GR4 h30 | 0→5 | 9 592 | 1.760 / 0.380 / 8.027 / 83.281 | 6 551 | (31384.90,8200.45): 287.02→370.31 | 8 700 / 11 104–11 092 | 81.55 (14688.2,26930.6); 78.51 reverse |
| GR4 h30 | 0→6 | 9 592 | 0.662 / 0.135 / 2.753 / 43.792 | 6 446 | (26469.19,48109.33): 286.45→242.66 | 8 809 / 11 104–11 112 | 71.62 (11066.3,14732.1); 88.14 reverse |
| GR4 h100 | 0→5 | 9 579 | 1.824 / 0.427 / 8.609 / 77.114 | 6 585 | (26469.19,48109.33): 307.11→230.00 | 52 / 4 429–4 533 | 540.09 (36792.7,53859.9); 2190.01 reverse |
| GR4 h100 | 0→6 | 9 579 | 0.790 / 0.149 / 3.192 / 68.420 | 6 475 | (17015.91,34988.61): 750.68→819.10 | 73 / 4 429–4 431 | 356.81 (3496.7,12949.8); 440.08 reverse |
| JP44 h10 | 0→5 | 9 660 | 0.080 / 0.013 / 0.420 / 9.172 | 6 515 | (3734.22,9430.36): 3.19→12.36 | 417 / 945–992 | 231.30 (44602.1,27030.6); 3123.86 reverse |
| JP44 h10 | 0→6 | 9 660 | 0.018 / 0.001 / 0.082 / 2.002 | 5 763 | (42943.56,25517.45): 13.62→15.62 | 495 / 945–940 | 152.72 (44602.1,27030.6); 276.78 reverse |
| JP44 x-ray | 0→5 | 9 697 | 0.030 / 0 / 0.183 / 4.908 | 1 996 | (35475.11,25794.82): 10.00→5.09 | 18 496 / 24 607–25 036 | 3878.39 (46089.3,9620.5); 1295.50 reverse |
| JP44 x-ray | 0→6 | 9 697 | 0.003 / 0 / 0.008 / 0.866 | 1 611 | (21938.56,13590.82): 13.52→12.66 | 19 731 / 24 607–24 581 | 297.58 (2849.0,4761.6); 264.77 reverse |
| GR3 x-ray | 0→5 | 8 760 | 0.159 / 0 / 0.566 / 45.743 | 812 | (7974.67,41604.44): 139.90→185.64 | 546 020 / 584 260–584 574 | 366.29 (72721.5,95543.0); 455.40 reverse |
| GR3 x-ray | 0→6 | 8 760 | 0.024 / 0 / 0.014 / 12.692 | 686 | (11518.97,40480.00): 125.03→137.72 | 553 224 / 584 260–584 484 | 255.90 (39440.5,33511.5); 192.35 reverse |
| GR4 x-ray | 0→5 | 9 592 | 1.801 / 0 / 8.892 / 373.006 | 3 287 | (14368.99,31708.42): 590.50→963.51 | 360 016 / 360 088–360 088 | 25.85 (33372.8,48402.1); 26.01 reverse |
| GR4 x-ray | 0→6 | 9 592 | 0.522 / 0 / 2.410 / 88.862 | 2 929 | (26091.06,47562.64): 390.27→301.41 | 360 088 / 360 088–360 088 | 0.00; 0.00 reverse |

GR4 x-ray raw iso is all-level exact-segment common 360 088/360 088 with zero worst deviation, while
surface probes still move (max 88.86 m), so the iso instrument alone is blind to part of the change.

## 4. Verdict and next broken stage

**Guard mechanism: wins.** Mode 7 removes 23 503 of the 24 173 excess slivers on GR4 h30 (92 999 →
69 496), 21 798 of 22 472 on GR4 h100 (85 874 → 64 076), and 2 828 of 3 246 on JP44 h10 (25 511 →
22 683); product x-ray slivers return to baseline (JP44 −3, GR3 −3, GR4 +59). The remaining excess
over mode 0 is +0.97% / +1.06% / +1.88% on hidden sites, so the sliver-growth stage is fixed.

**Placement criterion: still mixed, no promotion.** The guard does not turn mode 5 into a win on
hidden isobaths:

- **GR4 h100 clearly loses against mode 0:** crop maxUnexc10 62.35° → 85.80° at
  `(27582.0,34789.0)`, crop unexc50 2 → 3, crop local mean/p95/max 75.725/204.083/285.454 →
  77.846/208.036/351.981 m; larger box unexc50 7 → 8, maxUnexc10 119.29° → 133.47°, loops 0 → 1;
  full unexc50 34 → 44, loops 11 → 12, local mean 99.835 → 101.410 m, p95 269.808 → 272.335 m;
  `recon_br` mean 93.264 → 93.305 m, p95 242.251 → 244.927 m. Mode 7 is much closer than mode 5 but
  still worse on the shape/distance metrics.
- **GR4 h30 and JP44 h10 are mixed:** GR4 h30 full local mean/p95/max improve
  (22.569/72.042/286.378 → 22.488/71.735/277.907 m) and maxUnexc10 improves (146.30° → 131.24°) but
  full unexc50 rises 289 → 308 and larger-box unexc50 rises 30 → 33; JP44 h10 full unexc50
  106 → 103 and local full mean improves 117.063 → 116.633 m, but crop maxUnexc10 rises 76.54° →
  78.80° at `(9022.8,10067.0)`, crop local mean changes slightly 201.472 → 201.362 m (p95/max
  unchanged), and `recon_br` mean rises 144.375 → 145.619 m while p95 improves 520.758 → 519.584 m.
- **Product x-rays:** JP44 −21, GR3 +11, GR4 0 unexcused breaks, all inside the #231 −55…+75 noise
  floor; loops change −2 / −7 / 0. No product gain beyond noise.

**Next concrete broken stage.** With the sliver criterion fixed, the residual loss is the movement of
a small admissible subset of points still changing the mesh and the sampled surface: on GR4 h100
mode 7 changes 6 475 / 9 579 probes >1e-6 (mean 0.790 m, p95 3.192 m, max 68.42 m at
`(17015.91,34988.61)`), raw iso common only 73 / 4 429–4 431, crop max turn 85.80° at
`(27582.0,34789.0)`, and full loops 11 → 12; on JP44 h10 crop max turn 78.80° at
`(9022.8,10067.0)` and raw iso common 495 / 945–940. The remaining lever is scheduler eligibility and
face-order parity (the moved point can enter faces whose centroid mode 0 would reject by spacing/land,
and its child faces change later priority/relaxation sampling), not the local child shape. The next
experiment is an admissibility-parity arm: move a point only where the centroid itself passes the
scheduler gate and the move is justified by the relaxation/height evidence, or leave the centroid in
place; do not tune constants per chart or promote mode 7. No default change; mode 0 remains the
product scheduler.
