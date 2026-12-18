# HYBRID_FIX — #228 hybrid modes 4/5 defects fixed and mode 5 re-measured

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `da9520e`; product default stays `--sched-placement-law 0`; no product surface, #151
> invariant or default changed.
> Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs and temporary diagnostics are under `/tmp/opencode/228fix/` (not committed).

## Commands

Build:

```
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build/debug
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release
```

Product x-ray (4096 points; `N = 0, 5`):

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
  --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --plot-center 29788.2 35392.4 --holdout-plot plot --holdout-records rec --sched-placement-law N
build/release/iso_quality --chart $DATA/GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 --worst 2 plot
```

GR4 hidden 100 m uses `--holdout 100 --plot-center 30807.4357 36365.4212`; crop bbox
`26807.44,32365.42,34807.44,40365.42`. JP44 hidden 10 m (16384 points, frozen #216/#223 command):

```
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot --holdout-records rec \
  --sched-placement-law N
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 2 plot
```

Full plots, fixed-grid surface probes, raw unrounded `contourLevel` segments and mesh dumps were
written by the temporary `mech_lab` program used in MECHANISM_AUDIT (same flags as each frozen
command; probe grids `0 0 37435 54123 100 100` for GR4APP12 and `0 0 46211 27459 100 100` for
JP44MONC). `mech_lab` was relinked against the fixed Release libraries. Owner-sequence checks used a
temporary `compare_owner` program calling `buildCanonicalSurface` with the same scheduler flags on
the held chart and comparing `AuditRow.owner`/payloads of the inserted rows. Fallback/plateau counts
came from a temporary diagnostic build (`build/diag`) that added counters to `proposeCoarseHybrid`
and `InsertScheduler::admit/commit`; it did not change scheduling, and the committed source was
restored afterwards. `scripts/lint.sh` on the changed files, Debug `ctest`, and Release
`leadline_tests` all pass (`581 test(s), 0 failed`).

## 1. Defect fixes and proofs

### 1.1 Law-point failure falls back to the mode-0 centroid

`proposeCoarseHybrid` now builds the mode-0 candidate first with `finishCoarse(ctx, baseNeed, nullptr)`.
If `choosePlacementPoint` returns no usable point, it returns that exact centroid proposal instead of
`Proposal{}`. The centroid then goes through `InsertScheduler::admit/validate` exactly as in mode 0.
The band `priority`, `targetM`, `spacingM`, `benefitM`, `meanEdgeM`, bracket and profile flags are
those measured on `baseNeed` at the selected-face centroid; only `point.p` and its height change.

Test: `insert_scheduler_hybrid_law_point_failure_falls_back_to_centroid` (control chart, spacing =
strip width, so every law candidate fails `lawPointUsable`). For laws 4 and 5 it checks every coarse
proposal equals mode 0 (same point, payload, owner and version), and that running the scheduler produces
the same generated/rejected-spacing counts and identical audit. Before the fix mode 5 dropped those
faces (zero proposals/refusals).

Real-run diagnostic counts (law 5, fixed build):

| site | fallback calls | fallback admitted None | fallback rejected spacing | fallback rejected other (land/etc) | fallback inserted | plateau guard calls | plateau inserted |
|---|---:|---:|---:|---:|---:|---:|---:|
| JP44 hidden 10 m | 56 433 | 0 | 30 377 | 238 | 0 | 2 092 | 278 |
| GR4 hidden 30 m | 7 020 | 0 | 3 032 | 0 | 0 | 87 | 0 |
| GR4 hidden 100 m | 8 917 | 0 | 4 055 | 0 | 0 | 78 | 0 |
| JP44 product x-ray | 18 621 | 0 | 10 968 | 238 | 0 | 600 | 8 |
| GR3 product x-ray | 28 891 | 0 | 19 726 | 31 | 0 | 818 | 28 |
| GR4 product x-ray | 14 024 | 0 | 10 432 | 0 | 0 | 42 | 0 |

The remaining fallback calls are repeat proposals whose centroid identity was already permanently
banned (`admit` returns before `validate`). **No fallback centroid passed scheduler spacing**: every
newly evaluated fallback was rejected by spacing or by another permanent reason, so the fallback does
not add a point mode 0 would have refused. Plateau guard still acts on JP44 hidden 10 m (2 092 guarded
proposals, 278 guarded coarse insertions).

### 1.2 Payload and ordering are centroid-held

`finishCoarse` now splits the calibrated strip-profile height into `spanProfileHeight(ctx, need, p,
zP1)`. `movedCoarseCandidate` copies the mode-0 centroid candidate and substitutes:

- `point.p` = law point;
- `point.z` = barycentric height at the law point, or the strip-profile height evaluated at the law
  point with the centroid-held `baseNeed` when the face spans its rung pair (clamped into the centroid
  candidate's bracket).

`priority`, `meanEdgeM`, `targetM`, `spacingM`, `benefitM`, bracket and profile flags stay identical
to mode 0 at the same topology/face. Moving a point must change `z` because `baryDepth` changes on a
non-coplanar face and the strip profile depends on the point's strip coordinate `u`, world position,
sounding blend and DEPARE; carrying the centroid height would no longer be the surface height at the
inserted point.

Test: `insert_scheduler_hybrid_payload_is_centroid_held_and_point_moves` checks per-face payload
equality with mode 0, that points move, that without profile the moved `z` equals the barycentric
height at the new point, and that the first insertion has the same owner/kind/payload. Mode 0 output
is bit-identical to the previous commit (all N0 numbers below match MECHANISM_AUDIT; Debug/Release
tests green).

Owner/selected-face sequence on real runs (inserted rows compared with mode 0):

| site | inserted rows | same kind | same owner+kind | first point diff (step, owner, payload) | first owner diff | explanation |
|---|---:|---:|---:|---|---:|---|
| GR4 hidden 30 m | 32768 | 32740 | 359 | 356: same owner 72634, same benefit/priority/edge/target; z same | 359 | moved point at 356 changes child-face geometry/topology |
| GR4 hidden 100 m | 32768 | 32759 | 160 | 155: same owner 24038, same payload; z changes 132.33→145.29 | 156 | same: moved split changes children |
| JP44 hidden 10 m | 16384 | 16290 | 10 | 1 | 1 | face 3874 centroid rejected **land** in mode 0; law point is on water and passes |
| GR4 product x-ray | 4096 | 4081 | 13 | 0: same owner 24274, same payload | 2 | moved first split changes children |
| JP44 product x-ray | 4096 | 3924 | 19 | 1 | 1 | face 4763 centroid rejected **land** in mode 0; law point passes |
| GR3 product x-ray | 4096 | 4054 | 26 | 3: same owner 80316, same payload; z changes | 6 | moved split changes children |

So where the first difference is a coarse insertion on the same owner its payload/order matches mode 0
(GR4 hidden 30/100, GR4 x-ray, GR3 x-ray). The JP44 first divergence at step 1 is point-position
eligibility (the centroid is in land while the law point is not), not payload ordering; spacing
eligibility also changes (JP44 hidden spacing rejects 41 269 N0 vs 33 287 N5) because the law point is
filtered away from face corners.

## 2. Hidden-isobath re-measurement

All arms equal budget; constraint vertices and surface flags identical. Local `ref→rec` is 25 m
samples of REF segments inside the box to nearest RECON segment (n in parentheses); frozen crop rows
use the crossband `--holdout-plot` window plot, larger-box/full rows use the full reconstruction.
Worst turn coordinates are `maxUnexc10` coordinates unless noted.

### Implemented-isobath metrics (crop bbox + larger box + full plot)

| site/view | bbox | arm | RECON segs | unexc50 | maxUnexc10 | closed loops | local ref→rec n / mean / p95 / max (m) |
|---|---|---|---:|---:|---:|---:|---|
| GR4 h30 crop A | `28988.20,34592.40,30588.20,36192.40` | N0 | 214 | 1 | 62.90° at (29177.626,36008.627) | 0 | 319 / 15.632 / 34.976 / 132.506 |
| GR4 h30 crop A | same | N5 | 214 | 1 | 62.90° at (29177.626,36008.627) | 0 | 319 / 15.632 / 34.976 / 132.506 |
| GR4 h30 crop B | `30019.563,36471.873,31619.563,38071.873` | N0 | 153 | 3 | 67.30° at (30312.497,37440.030) | 0 | 151 / 12.645 / 34.529 / 49.193 |
| GR4 h30 crop B | same | N5 | 153 | 3 | 67.30° at (30312.497,37440.030) | 0 | 151 / 12.645 / 34.529 / 49.193 |
| GR4 h30 larger | `25788.20,31392.40,33788.20,39392.40` | N0 | 1253 | 30 | 103.50° at (31126.131,33548.034) | 2 | 1341 / 16.418 / 45.973 / 93.948 |
| GR4 h30 larger | same | N5 | 1252 | 25 | 108.15° at (32008.712,38919.408) | 2 | 1341 / 16.124 / 45.973 / 93.948 |
| GR4 h30 full | whole chart | N0 | 11102 | 289 | 146.30° at (17341.775,26253.096) | 27 | 13382 / 22.569 / 72.042 / 286.378 |
| GR4 h30 full | whole chart | N5 | 11091 | 343 | 122.16° at (36621.717,45203.097) | 26 | 13382 / 23.224 / 71.919 / 367.044 |
| GR4 h100 crop | `26807.44,32365.42,34807.44,40365.42` | N0 | 563 | 2 | 62.35° at (28765.388,35853.928) | 0 | 2309 / 75.696 / 204.083 / 285.454 |
| GR4 h100 crop | same | N5 | 553 | 4 | 69.69° at (27908.991,34458.282) | 0 | 2309 / 76.846 / 202.961 / 340.137 |
| GR4 h100 larger | `22807.44,28365.42,38807.44,44365.42` | N0 | 1060 | 7 | 119.29° at (26134.019,36221.019) | 0 | 4562 / 88.296 / 225.028 / 359.894 |
| GR4 h100 larger | same | N5 | 1070 | 7 | 80.38° (worst turn 109.55° at 32535.654,43293.804) | 0 | 4562 / 86.348 / 216.606 / 394.917 |
| GR4 h100 full | whole chart | N0 | 4428 | 34 | 153.85° (worst turn 161.90° at 3350.111,13130.574) | 11 | 18410 / 99.835 / 269.808 / 523.764 |
| GR4 h100 full | whole chart | N5 | 4528 | 48 | 151.22° at (16539.262,10158.420) | 16 | 18410 / 103.975 / 284.365 / 604.874 |
| JP44 h10 crop | `7136.15,7839.27,15136.15,15839.27` | N0 | 13 | 1 | 76.54° at (9023.036,10066.717) | 0 | 819 / 201.472 / 416.993 / 513.315 |
| JP44 h10 crop | same | N5 | 14 | 1 | 59.80° at (9024.535,10065.047) | 0 | 819 / 200.150 / 416.993 / 513.299 |
| JP44 h10 larger | `3136.15,3839.27,19136.15,19839.27` | N0 | 164 | 39 | 142.16° at (4156.301,6159.575) | 9 | 3492 / 135.466 / 384.257 / 513.315 |
| JP44 h10 larger | same | N5 | 178 | 44 | 142.16° at (4156.301,6159.575) | 10 | 3492 / 135.385 / 384.723 / 513.299 |
| JP44 h10 full | whole chart | N0 | 911 | 106 | 160.69° (worst turn 163.88° at 1473.755,27162.873) | 20 | 10586 / 117.063 / 363.301 / 807.780 |
| JP44 h10 full | whole chart | N5 | 958 | 99 | 160.69° (worst turn 167.54° at 1472.795,27164.473) | 22 | 10586 / 117.810 / 374.270 / 807.780 |

The JP44 135° corner at `(10137,14783)` remains gone; the plateau guard inserted 278 coarse points at
centroids. Hidden bench `recon_br` (n / mean / p95 m): GR4 h30 N0 21792 / 130.635 / 628.749 → N5
21831 / 130.651 / 625.728 (unbounded mean 183.635→189.692); GR4 h100 N0 10652 / 93.264 / 242.251 →
N5 10877 / 95.015 / 248.685 (unbounded 126.739→147.295); JP44 h10 N0 3953 / 144.375 / 520.758 → N5
3995 / 138.490 / 508.578 (unbounded 100.501→140.118).

### Surface probes, raw unrounded iso segments, slivers

Fixed 100×100 world grid probes (finite on both arms); raw iso is the exact `contourLevel` segment
set, common = exact normalised world segment match, worst = max sampled distance (endpoints+midpoint)
to the other set in either direction.

| site | probe n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | max Δz coordinate (z N0→N5) | raw iso common / total N0–N5 | worst raw iso (dir; coordinate) | slivers<30° N0→N5 (tris) |
|---|---:|---|---:|---|---:|---|---|
| GR4 h30 | 9592 | 1.760 / 0.380 / 8.027 / 83.281 | 6551 | (31384.90,8200.45): 287.02→370.31 | 8700 / 11104–11092 | 81.55 m N0→N5 at (14688.22,26930.61); N5→N0 78.51 | 68824→92999 (150069) |
| GR4 h100 | 9579 | 1.824 / 0.427 / 8.609 / 77.114 | 6585 | (26469.19,48109.33): 307.11→230.00 | 52 / 4429–4533 | N0→N5 540.09; N5→N0 2190.01 at (15280.90,20106.10) | 63401→85874 (147193) |
| JP44 h10 | 9660 | 0.0804 / 0.0128 / 0.420 / 9.172 | 6515 | (3734.22,9430.36): 3.19→12.36 | 417 / 945–992 | N0→N5 231.30; N5→N0 3123.86 at (3671.70,9492.83) | 22262→25510 (61641) |

The large directed raw-iso maxima are unmatched far segments (loops/components present in one arm and
not the other), not displacement of a shared line; the common/total column shows how many segments
are identical.

## 3. Product x-rays (4096 points, canonical + QP relax)

| chart | arm | inserted | unexcused | loops | unsupported | level_mark | deg segs | max unexc turn | #151 dangling/land |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|---|
| JP44MONC | N0 | 4096 | 1477 | 177 | 28 | 19 | 791 | 175.7° | 0 / 0 |
| JP44MONC | N5 fixed | 4096 | 1441 | 177 | 28 | 19 | 748 | 170.8° | 0 / 0 |
| GR3CFQQK | N0 | 4096 | 10817 | 1034 | 47 | 3 | 3102 | 167.7° | 0 / 0 |
| GR3CFQQK | N5 fixed | 4096 | 11015 | 1025 | 51 | 3 | 3062 | 172.5° | 0 / 0 |
| GR4APP12 | N0 | 4096 | 9498 | 774 | 2 | 2 | 857 | 173.4° | 0 / 0 |
| GR4APP12 | N5 fixed | 4096 | 9491 | 774 | 2 | 2 | 857 | 173.4° | 0 / 0 |

Worst unexcused turns: JP44 N0 175.7° at (39355.2,25024.7), N5 170.8° at (1622.7,14305.2); GR3 N0
167.7° at (72766.0,32889.0), N5 172.5° at (75581.8,30205.9); GR4 both 173.4° at (14630.1,28916.6).
Against the #231 noise floor (−55…+75 breaks): JP44 is −36 (inside), GR4 is −7 (inside), GR3 is
+198 (outside, worse). Fixed N5 improves over the pre-fix hybrid on JP44 (1416→1441, still inside the
floor) and on GR3 (11153→11015, still clearly worse than N0); GR4 is unchanged (9491).

## 4. Verdict

**Still mixed, no promotion.** After fixing both defects the hybrid isolates face ordering correctly,
but mode 5 does not beat mode 0 overall:

- **GR4 h100 loses clearly:** crop `unexc50` 2→4, `maxUnexc10` 62.35→69.69, `recon_br` mean
  93.264→95.015 and p95 242.251→248.685, local ref→rec worse in crop and full, full loops 11→16,
  slivers<30° +35%. The larger box improves its worst turn (119.29→80.38) but not the distance metrics.
- **GR4 h30 is mixed:** crop A/B raw iso segments are identical; the larger box lowers `unexc50`
  30→25 but raises `maxUnexc10` 103.50→108.15; the full chart raises `unexc50` 289→343, lowers
  `maxUnexc10` 146.30→122.16, and worsens local mean (22.569→23.224) while lowering `recon_br` p95
  by 3.0 m (mean +0.016 m). Surface probes and raw iso change well outside noise.
- **JP44 h10 is mixed:** crop max turn improves 76.54→59.80 and `recon_br` mean/p95 improve
  (144.375→138.490, 520.758→508.578); the larger box worsens `unexc50` 39→44 and loops 9→10, the
  full chart improves `unexc50` 106→99 but worsens local mean/p95 and loops 20→22, and slivers rise
  +15%. The plateau guard acts (278 centroid insertions), so the remaining change is not the old
  plateau corner.
- **Product x-rays:** JP44 −36 and GR4 −7 are inside the #231 ±55…75 noise floor; GR3 +198 is
  outside and worse. No product gain.

**Next broken stage (not the face ordering, which is now provably centroid-held).** Two remaining
mechanisms change the mesh: (a) point-position **eligibility** at the scheduler gate — the law point
avoids land and face-corner spacing where the centroid was refused (JP44 hidden/x-ray step 1, GR4
`rej_spacing` etc.), so a subset of faces enters the queue that mode 0 refused; and (b) after the first
moved coarse split, child-face geometry and the local QP relaxation stencil differ (first owner
divergence after the moved step on GR4/GR3). The point criterion itself (Ruppert/cavity shape point
with graded metric ties) is purely geometric and increases `slivers<30°` while not consistently
reducing isobath error; the next experiment on this line should test a height/relaxation-aware point
objective or an admissibility-parity variant that only moves points where the centroid itself passes
the scheduler gate, rather than changing face ranking again. No default change; mode 0 remains the
product scheduler.
