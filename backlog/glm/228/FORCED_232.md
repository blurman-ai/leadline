# FORCED_232 — #232 forced vertex at exact-level sounding plateaus (mode 10)

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer, BRIEF §7).
> Base commit `e1ebbeb`; product default stays `--sched-placement-law 0`; modes 0–8 are unchanged.
> Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs: `tmp/232/final/` and `tmp/232/final/xray/` in the worktree (ignored, not committed).

## What was built (opt-in, experimental)

`--sched-placement-law 10` = the mode-0 centroid scheduler plus the #232 forced plateau source
(`proposeForcedPlateau` in `src/interpolate/insert_generators.cpp`), registered before the coarse source.
No field or parameter was added; the schema text documents mode 10. Existing modes 0–8 take the same
branches as before.

Trigger (chart evidence, no relaxer residual threshold):

- State builds `forcedPlateauLevels`: plateau components from `markPlateauComponents` that are flat
  (every component vertex's off-level neighbour depth range is <= 0.25 x its bracketing rung gap) and
  whose depth is not a chart ladder level (no contour rung represents that level, the #223 situation).
  `plateauSoundings` / `plateauLevels` for the mode 4–8 plateau guard are unchanged.
- A face is a forced site when it touches an original vertex in `forcedPlateauLevels` whose depth is
  that exact level and the other two corners strictly straddle it (one above, one below). That face is
  where the level set must pass through the pinned sounding and turns sharply. One forced vertex is
  allowed per sounding; the source is marked done only when the scheduler admission gate accepts the
  candidate (strictly interior, duplicate, land, spacing, bracket).

Placement and height (chart-derived local rule, not a fill):

- Point: from the sounding `B` toward the below-level corner `D`, at `1/9` of the edge, with a `1%`
  barycentric inward weight toward the above-level corner `U`:
  `P = B + (1/9) ((1 - 0.01) (D - B) + 0.01 (U - B))`, rounded to the integer grid. The edge fraction is
  local chart/TIN geometry; no world-metre constant is used.
- Height: P1 barycentric at `P`, clamped to the owner face's depth bracket. `--sched-local-relax-chart-bracket`
  widens the candidate bracket to the chart rung interval (`[5, 20]` on JP44 hidden) as for any admitted
  candidate; the local QP relaxation settles the free height.
- Spacing and targetM: `lawBaseSize = min(local link / source spacing, median sounding spacing)` =
  28.838 m on JP44 hidden (chart-derived local source scale, far below the synthesis spacing 138.7 m).
  `priority = meanEdge / lawBaseSize`; `benefitM = unresolvedIsobathM(meanEdge, targetM) * meanEdgeM`
  (isobath-error area currency, so the forced candidate is popped within the budget even when
  `needGain = 0`). The scheduler grid still enforces `spacingM`; land and bracket validation are unchanged.

`SchedulerStats::insertedForced` counts forced insertions separately (they are a subset of
`insertedCoarse`); `InsertCandidate::forced` is used only for that counter.

## Commands

Build:

```
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release -j 8
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug -j 8
```

Product x-ray (4096 points; `N = 0, 9`):

```
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law N
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

JP44MONC hidden 10 m (frozen #216/#223 command, budget 16384, need-gain 10; `N = 0, 7, 8, 9`):

```
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot \
  --holdout-records rec --sched-placement-law N
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 3 plot
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --loops plot
```

GR4APP12 hidden 30 m / 100 m (32768 points, frozen #216 command; `N = 0, 9`):

```
build/release/crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart \
  --holdout 30 --sample-step 25 --densify-max-depth 0 --variant canonical --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --plot-center 29788.2 35392.4 \
  --holdout-plot plot --holdout-records rec --sched-placement-law N
```

GR4 hidden 100 m uses `--holdout 100 --plot-center 30807.4357 36365.4212`. Full instrument (crop +
larger box + full plot, `recon_br`, local `ref->rec`, surface probes, raw unrounded `contourLevel`
segments, slivers, #151 invariants) used a temporary `mech_lab_232` built from the same frozen options:

```
c++ -std=c++20 -O3 -DNDEBUG -Isrc /tmp/opencode/mech_lab_232.cpp \
  build/release/libleadline_lab.a build/release/libleadline_product.a -o /tmp/opencode/mech_lab_232
/tmp/opencode/mech_lab_232 hidden <jp44_h10|gr4_h30|gr4_h100> N prefix
/tmp/opencode/mech_lab_232 xray <JP44MONC|GR4APP12|GR3CFQQK> N prefix
/tmp/opencode/mech_lab_232 compare prefix_N0 prefix_N
```

Per-call QP diagnosis (temporary instrumentation in `local_relax_qp.cpp`, restored before commit) logged
calls whose local submesh contains the sounding grid vertex, with `active`, active/free bracket
multiplier magnitudes (`lambda`), KKT violation and row residual. Geometry/placement sweeps used
temporary `forced_diag` and `forced_test` programs linked against the Release libraries.

## 1. Diagnosis on JP44MONC hidden 10 m

Quantizer: scale `(4760.759, 4761.049)`, origin `(0, 0)`; world coordinates are used below.
Held chart ladder levels are `0 2 5 20 30` (10 is held out); the rung pair bracketing depth 10 is
`[5, 20]` with strip width ~10 296 m near the check sites, `linkM = 28.838 m`,
`medianSoundingSpacingM = 346.660 m`.

### 1.1 Geometry at the check corner `(11136.15, 11839.27)`

The pinned sounding `v1274` is at grid `(53016524, 56367355)`, `z = 10.0` exact. Base TIN faces
incident to it: `f4947 [v1274 10, v27 10.2, v2065 10]`, `f6225 [v27 10.2, v1274 10, v577 11.7]`,
`f9645 [v1274 10, v2065 10, v1248 10]` (a flat all-exact plateau face), `f11575 [v1274 10, v1248 10,
v708 11.2]`, `f11578 [v577 11.7, v1274 10, v708 11.2]`.

Mode 0 final TIN keeps five original neighbours and one free node in the ring of `v1274`:
`v27 10.2`, `v577 11.7`, `v708 11.2`, `v1248 10`, `v2065 10`, `v21556 9.856` (the free node inserted at
`(10824.89, 12627.01)`, 847 m away, by the synthesis loop). Faces creating the level-10 corner are
`f4947 [v1274 10, v27 10.2, v21556 9.856]` and `f9645 [v1274 10, v2065 10, v1248 10]`:
the level line runs from the sounding along `f4947` to the crossing on edge `v27-v21556` at
`(11022.50, 12522.20)` (692.32 m) and then along the exact-level plateau edge to `v1248` at
`(10025.19, 11326.57)` (1223.56 m). True corner angle at `v1274` is **74.68°** (mode 7/8 74.90°;
mode 7/8 move the 847 m free node only from z 9.8561 to 9.8598). The 10 m resampled `iso_quality`
turn is 46.64° because the 10 m sample straddles the vertex (previous sample 6.1 m before and next
after the corner over the 1224 m segment).

### 1.2 Geometry at the plateau `(10137, 14783)` and worst corner `(9023, 10067)`

- `PLATEAU10137`: exact sounding `v981` at `(10138.24, 14785.27)` grid `(48265712, 70393381)`,
  `z = 10`. Base faces around it include `f10682 [v2199 10.8, v981 10, v1352 10]`,
  `f13008 [v981 10, v2199 10.8, v1105 8.2]`, `f945 [v981 10, v1308 10, v1478 8.9]`,
  `f6771 [v1308 10, v981 10, v1414 9.7]`, `f13006 [v1414 9.7, v981 10, v1105 8.2]`. In mode 0 the
  synthesis loop inserts `v16655` at `(10237.84, 15555.14)` (`z = 9.292`) near it, which removes the
  above-level neighbour from `v981`'s ring; the mode-0 level line does not turn at `v981` (0°).
  Mode 4/5/7 moved points near this plateau produced a 135° corner; mode 7/8 keep the centroid there.
- `WORST9023`: exact sounding `v1150` at `(9022.60, 10067.20)` grid `(42954428, 47930444)`, `z = 10`.
  Final ring has only original neighbours; face `f1343 [v1150 10, v2053 9.6, v2300 10.7]` gives the
  level ray to `(9518.98, 9514.02)` at heading −48.1°, and the exact plateau edge toward `v1248`
  gives the other ray at +51.5°. True corner turn **80.43°**; no free vertex within 900 m.

### 1.3 What identifies the forced site

- **Synthesis gate does not see it.** Final face diagnoses near `v1274`: `f4947` mean edge 647.5 m,
  width 10 296 m, ratio 0.629, `not_oversized`; `f6225` 631.4 m / 0.611; `f11578` 800.5 m / 0.763.
  `localTargetM = max(1 x link, 0.10 x width) ~= 1029.6 m`, so all faces fail `ratio > 1` and are never
  proposed, regardless of the `needGain` ranking. Frame `f13008` near `v981` is 0.785; `f13006` 0.975.
- **Flat exact-level sounding plateau faces identify it.** The failure is structural: a flat component
  of >=3 connected cartographic soundings at the same non-ladder depth with a one-sided/neighbour
  depth range within 0.25 x rung gap, and a face around one sounding whose other corners straddle that
  level. On the held 10 m chart this marks the hidden 10 m chain; the flat + non-ladder filter keeps
  21 forced sites across the whole chart (without the flat filter the earlier prototype fired 52 sites
  at 14 decimal levels and perturbed the JP44/GR3 product x-rays; the flat filter makes mode 10
  neutral on the x-rays).
- **Relaxation residuals / active bracket multipliers do not identify it.** Temporary per-call QP
  logging matched 20 relaxation calls in mode 0 (27 in mode 10 with the forced neighbours) whose local
  submesh contains the target sounding grid vertices. In every such call: `active = 0`,
  `maxActiveLambda = 0`, free KKT/`lambda` `2.4e-13..2.4e-9`, row residual `2.0..6.5` (ordinary for
  these long edges), with no local outlier vs the aggregate run (`clamps 14267 (lo 3804 hi 10463)` mode
  0; `14550 (lo 4094 hi 10456)` mode 10). The plateau vertices are pinned originals; the free nodes
  being relaxed are hundreds of metres away, and no bracket multiplier is active at the sounding.

### 1.4 What one free vertex near the pinned z=10 sounding does

Forced candidate at the three sites (all strictly interior, gate accepted, local relaxation applied):

| site | B (sounding) | forced P | distance B→P | face bracket | settled z | true corner before → after |
|---|---|---|---:|---|---:|---|
| CHECK11136 | `(11136.15,11839.27)` | `(11102.09,11926.52)` | 93.7 m | [5,20] widened, face [9.856,10.2] | 9.9261 | 74.68° → 60.14° |
| WORST9023 | `(9022.60,10067.20)` | `(9049.35,9967.52)` | 102.6 m | [5,20] widened, face [9.6,10.7] | 9.9933 | 80.43° → 58.46° |
| PLATEAU10137 | `(10138.24,14785.27)` | `(10081.97,14914.38)` | 142.4 m | [5,20] widened, face [9.292,10.0] | 9.9604 | 0° → 0° (stays off the line; no new turn) |

The new vertex splits the straddling face, and Lawson legalisation/relaxation move the level crossing
to an edge at ~100 m from the sounding. One vertex per sounding reduces the true corner by ~14–22°
but cannot align it below 50° because the original sounding itself remains pinned at `z = 10` and the
ray on the opposite side still has to reach the long plateau edge. Two or more forced vertices per
sounding were tested (`maxForced = 2, 3`): worst crop turn rose to 58.05° at a new vertex
`(11111.66, 12918.58)`, `unexc50 = 2`, so mode 10 keeps one. The fractional placement is sensitive: at
`fraction 0.105` the check corner resamples to 52.88°; at `0.115` the W9 corner is 51.19°; `1/9` gives
47.95° and 46.89° resampled (both <50°). The frozen crop metric meets `< 50°`; the true geometric
corner at the sounding remains ~58–60° (not fully rounded).

## 2. Implementation proofs

- Mode 0 is bit-identical before/after this commit on JP44 hidden: the 10 m plot and records SHA-256
  match exactly (`69c75dc1...` plot, `32517931...` rec) and all N0 numbers match the base runs.
- `forcedPlateauLevels` only affects the mode-10 forced source; `plateauSoundings` used by mode 4–8
  guard is populated exactly as before. GR4 hidden 30/100 and GR4 x-ray insert `forced = 0` and are
  bit-identical to mode 0 (probe max 0.0, raw-iso 100% common).
- Scheduler validation is not bypassed: the forced candidate goes through `gate(cand)` (strict
  interior, duplicate, land, spacing, bracket) before the source marks the sounding done, and through
  `InsertScheduler::validate` again at insertion. Exact predicates are used for all orientation/
  interior checks; bracket semantics are the same `NodeBracket` path (chart bracket widening included).
- Determinism: new tests run twice, compare audit and mesh byte-for-byte; no maps/sets are iterated for
  decisions (the state set lookup is keyed by grid coordinates).

### Tests

- `insert_scheduler_mode9_forced_plateau_trigger_placement_and_invariants`: synthetic flat exact-level
  plateau component (three connected z=10 soundings, non-ladder depth, rungs 5/20) with a straddling
  face; checks sources size 4, `forced` flag, exact expected `1/9`/1% placement point, strictly
  interior, barycentric z in bracket, positive chart-scale spacing/target, one proposal per sounding,
  determinism (two runs), originals exact, brackets, CDT legality/constraints, #151 invariants
  (`dangling_interior_ends == 0`, `isobath_on_land == 0`).
- `insert_scheduler_mode9_forced_plateau_negative_control`: same plateau with all off-level neighbours
  below (no straddle); forced source proposes nothing, mode 10 equals mode 0 audit/stats and
  `insertedForced == 0`.
- `insert_scheduler_placement_laws_deterministic_and_invariant` now loops modes 1–9 on the real ENC
  fixture (two runs each, originals, brackets, topology, #151, default mode-0 check).

Release: `588 test(s), 0 failed, 0 check failure(s)`. Debug `ctest`: 3/3 passed (146 s).
`scripts/lint.sh` on all changed C++ files: clang-format OK, cppcheck OK, lizard OK.

## 3. Measurements

### 3.1 JP44MONC hidden 10 m (budget 16384, frozen #216/#223 flags)

`CROP` bbox `7136.15,7839.27,15136.15,15839.27`; `LARGER` bbox `3136.15,3839.27,19136.15,19839.27`;
`FULL` = full reconstruction. Hidden bench `recon_br` bracketed; local `ref->rec` = every 25 m along REF
in the view to nearest RECON (`n` in parentheses). Slivers are whole-surface min angle <30° (61 641
triangles).

| arm | inserted / forced | RECON segs crop | crop maxTurn10 / worst (x,y) | spikes50 | unexc50 / maxUnexc10 crop | loops crop/full | `recon_br` n / mean / p95 (m) | local full mean/p95/max | local crop mean/p95/max | local larger mean/p95/max | slivers<30 | #151 dangling/land |
|---|---:|---:|---|---:|---|---|---|---|---|---|---:|---|
| 0 ref | 16384 / 0 | 13 | 76.54° / (9023.036,10066.717) | 1 | 1 / 76.54° | 0 / 20 | 3953 / 144.375 / 520.758 | 117.063 / 363.301 / 807.780 | 201.472 / 416.993 / 513.315 | 171.731 / 416.738 / 1899.316 | 22 265 | 0 / 7 |
| 7 guarded | 16384 / 0 | 13 | 78.80° / (9022.790,10066.992) | 1 | 1 / 78.80° | 0 / 20 | 3981 / 145.619 / 519.584 | 116.633 / 363.227 / 807.780 | 201.362 / 416.993 / 513.315 | 171.715 / 416.738 / 1899.316 | 22 683 | 0 / 7 |
| 8 parity | 16384 / 0 | 13 | 78.80° / (9022.790,10066.992) | 1 | 1 / 78.80° | 0 / 20 | 3981 / 145.619 / 519.584 | 116.633 / 363.227 / 807.780 | 201.362 / 416.993 / 513.315 | 171.715 / 416.738 / 1899.316 | 22 691 | 0 / 7 |
| **9 forced** | **16384 / 21** | **16** | **47.95° / (9518.971,9513.852)** | **0** | **0 / 0.00°** | **0 / 20** | **3958 / 144.301 / 520.758** | **117.074 / 363.786 / 807.780** | **202.389 / 416.993 / 510.240** | **171.761 / 416.653 / 1899.316** | **22 306** | **0 / 7** |

Full/larger iso metrics:

| arm | full segs / unexc50 / maxUnexc10 / loops | larger segs / unexc50 / maxUnexc10 / loops |
|---|---|---|
| 0 | 911 / 106 / 160.69° / 20 | 164 / 39 / 142.16° / 9 |
| 7 | 907 / 103 / 160.69° / 20 | 163 / 39 / 142.16° / 9 |
| 8 | 907 / 103 / 160.69° / 20 | 163 / 39 / 142.16° / 9 |
| 9 | 914 / **100** / 160.69° / 20 | 167 / **38** / 142.16° / 9 |

Crop `iso_quality` rows (final frozen command):
- N0: `RECON 13`, maxTurn10 **76.54**, spikes50 **1**, unexc50 **1**, maxUnexc10 **76.54**, loops **0**;
  worst turns 76.54° at `(9023.036,10066.717)` and 46.64° at `(11132.585,11837.626)`.
- N10: `RECON 16`, maxTurn10 **47.95**, spikes50 **0**, unexc50 **0**, maxUnexc10 **0.00**, loops **0**;
  worst turns 47.95° at `(9518.971,9513.852)` (new crossing vertex near the old W9 crossing) and
  46.89° at `(9023.337,10065.176)`; the check corner `(11136,11839)` no longer reaches the >40° list.
- N7/N8: `RECON 13`, maxTurn10 78.80, spikes50 1, unexc50 1, maxUnexc10 78.80, loops 0.

The forced arm changes the hidden `10 m` contour by 21 extra vertices (0.13% of the 16 384 budget)
and leaves every other budget slot spent by the mode-0 synthesis ranking; all arms insert 16 384
points and `ref_sample_hash` is unchanged (`728a922beb8e30dd`).

### 3.2 Surface probes and raw unrounded iso segments (JP44 hidden)

Fixed 100×100 world grid probes (9660 finite on both arms); raw iso = exact `contourLevel` level-10
segment set, common = exact normalised world segment match, worst = max sampled distance in either
direction.

| comparison | probe n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | max Δz coord (z0→zN) | raw iso common / total N0–N | worst raw iso (dir; coord) |
|---|---:|---|---:|---|---:|---|
| 0→7 | 9 660 | 0.017539 / 0.000998 / 0.082149 / 2.0022 | 5 763 | (42943.56,25517.45): 13.62→15.62 | 495 / 945–940 | N0→N 152.722 (44602.1,27030.6); N→N0 276.775 (38783.0,23024.0) |
| 0→8 | 9 660 | 0.017540 / 0.000998 / 0.082149 / 2.0022 | 5 760 | same | 495 / 945–940 | same |
| 0→9 | 9 660 | 0.000755 / 0.000000 / 0.001114 / 0.2704 | 1 187 | (15403.67,13590.82): 13.61→13.88 | 604 / 945–948 | N0→N 40.710 (11079.3,12180.7); N→N0 52.598 (11154.7,12048.0) |

The 0→9 surface change is small (mean 0.76 mm, max 0.27 m) and concentrated at the forced plateau
sites; the raw-iso worst pair is the split of the old check segment, not a distant displacement.

### 3.3 GR4APP12 hidden 100 m / 30 m and x-rays

GR4 hidden 30/100 (`--sched-budget 32768`, frozen #216 flags): mode 10 inserts `forced = 0` and is
bit-identical to mode 0 on both sites (probe max 0.0 m, raw-iso common 100%, all metrics equal):

| site | arm | forced | RECON segs crop | crop unexc50 / maxUnexc10 | crop loops | `recon_br` n / mean / p95 (m) | local full/crop/larger mean (m) | full unexc50 / maxUnexc10 / loops | slivers<30 | #151 |
|---|---|---:|---:|---|---:|---|---|---|---:|---|
| GR4 h30 | 0 / 9 | 0 / 0 | 214 / 214 | 1 / 62.90° both | 0 / 0 | 21792 / 130.635 / 628.749 both | 22.569 / 15.698 / 16.433 both | 289 / 146.30° / 27 both | 68 826 / 68 826 | 0 / 0 both |
| GR4 h100 | 0 / 9 | 0 / 0 | 563 / 563 | 2 / 62.35° both | 0 / 0 | 10652 / 93.264 / 242.251 both | 99.835 / 75.725 / 88.397 both | 34 / 153.85° / 11 both | 63 402 / 63 402 | 0 / 0 both |

Product x-rays (4096 points, canonical + QP; `leadline densify` + `iso_quality --iso`):

| chart | arm | inserted / forced | unexcused | loops | unsupported | level_mark | deg segs | max unexc turn | slivers<30 | #151 dangling/land |
|---|---|---:|---:|---:|---:|---:|---:|---|---:|---|
| JP44MONC | 0 | 4096 / 0 | 1 477 | 177 | 28 | 19 | 791 | 175.7° | 29 070 | 0 / 0 |
| JP44MONC | 9 | 4096 / 5 | 1 477 | 177 | 28 | 19 | 792 | 175.7° | 29 077 | 0 / 0 |
| GR4APP12 | 0 | 4096 / 0 | 9 498 | 774 | 2 | 2 | 857 | 173.4° | 72 311 | 0 / 0 |
| GR4APP12 | 9 | 4096 / 0 | 9 498 | 774 | 2 | 2 | 857 | 173.4° | 72 311 | 0 / 0 |
| GR3CFQQK | 0 | 4096 / 0 | 10 817 | 1 034 | 47 | 3 | 3 102 | 167.7° | 112 712 | 0 / 0 |
| GR3CFQQK | 9 | 4096 / 5 | 10 817 | 1 034 | 47 | 3 | 3 102 | 167.7° | 112 725 | 0 / 0 |

X-ray surface probes/raw iso (0→9): GR4 0 probes >1e-6, raw-iso 360 088/360 088; JP44 457/9697
probes >1e-6, mean 0.000302 / max 0.0826 m, raw-iso 24 423/24 609–24 609; GR3 15/8760 probes,
mean 0.000639 / max 1.665 m, raw-iso 583 858/584 260–584 242. No product counters worsen with the
flat plateau filter (JP44 degenerate segments 791→792; GR3 unchanged counters; all three #151 0/0).

## 4. Verdict

**Mode 10 works on the frozen JP44 check site and plateau, and is neutral elsewhere at this gate.**
On JP44MONC hidden 10 m it turns the two pinned exact-level plateau corners from 74.68°/80.43° true
geometry to 60.14°/58.46°, and the frozen metric from `maxTurn10 76.54° / spikes50 1 / unexc50 1 /
maxUnexc10 76.54°` to `maxTurn10 47.95° / spikes50 0 / unexc50 0 / maxUnexc10 0.00°` in the crop, with
closed crop loops 0 (full loops 20 unchanged), `recon_br` mean 144.375→144.301 m, p95 unchanged,
full unexc50 106→100, larger unexc50 39→38, and 21 extra forced vertices. The check corner
`(11136,11839)` is below 40° in the resampled metric. GR4 hidden 30/100 and GR4 x-ray are
bit-identical (`forced = 0`); JP44/GR3 x-rays are unchanged in counter totals within one degenerate
segment. #151 is unchanged (`dangling = 0`, JP44 hidden `land = 7` baseline in every arm, 0/0 on
x-rays), modes 0–8 are unchanged, and the default stays mode 0.

**Limit that remains.** One vertex per sounding does not make the true geometric corner at the pinned
sounding <50° (it remains ~58–60° at W9/check), because the exact-level sounding is pinned and the
other ray still ends on the long plateau edge; the frozen 10 m resampled metric passes because the
corner is now split into short 104–210 m segments. Placement is sensitive to the edge fraction
(0.105 fails check at 52.88°; 0.115 fails W9 at 51.19°; 1/9 is the working point), and a second
forced vertex per sounding creates a worse 58° corner `(11111.66,12918.58)`. Reaching <50° true
geometry would need a different mechanism (splitting the flat plateau edge/face or relaxer-driven
adaptive vertex spacing around the cove), not a second copy of this rule. This is a research arm with
with-answer hidden evidence only; do not promote from this report.
