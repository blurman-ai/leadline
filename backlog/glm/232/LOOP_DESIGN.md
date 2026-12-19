# LOOP_DESIGN — #232 opt-in correction loop: DDT free-edge swaps then localized forced vertex

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `0dabe3f`; product default stays `--sched-correction-loop 0`; modes 0–13 and all
> previous flags are unchanged. Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs, logs and temporary measurement tools: `/tmp/opencode/loop/` (not committed).

## 1. Design implemented

Opt-in `--sched-correction-loop M` (`SchedulerParams::correctionLoopMode`, default 0):

| mode | behaviour |
|---:|---|
| 0 | off; identical path to base commit |
| 1 | flips only: one local DDT free-edge swap pass on the chart TIN before the synthesis loop, and one on the final TIN after it |
| 2 | mode 1 plus the forced phase after the base swap and before synthesis |

Both swap passes call the existing `ddtSwap` with the existing ABN criterion, `minGain = 0.01`,
`alignWeight = 0`, sliver guard `minAngleDeg = 20°`, `maxPasses = 20`, free edges only (constrained
and wall edges never flip). The trigger is the DDT criterion itself: a free edge enters only when the
combined local ABN (normal-jump stress) drops by at least `minGain` and the new face pair does not
violate the shape guard. No vertex moves and no height changes; `DdtResult::flips` is recorded as
`correction.flips` (split into `baseFlips` / `finalFlips`).

Mode 2 forced phase (after the base swap, on the current live mesh):

1. **Site trigger from chart shape.** A face is a remaining constrained thin fan when it has a
   locked constrained edge (wall-adjacent faces are skipped), is not a wall face, and its world angle
   shape has `min < 30°` or `max > 120°` (existing sliver/obtuse bounds, not per-chart constants).
   Its score is the #228 narrowness weight plus excess beyond those two bounds. Sites are ordered by
   descending score, ties by face slot, and deduplicated by the chart's own median constrained-edge
   length (so spatially distinct fans are selected).
2. **Placement criterion (#228/#232 cavity overlap).** Inside the owner face, a barycentric lattice
   (`n = 10`, points rounded to the integer grid and checked with exact `strictlyInsideTriangle`)
   maximises the sum of narrowness weights of thin circumcircles in the two-hop face neighbourhood
   containing the candidate (`orient2d` + exact `inCircle`), breaking ties by child worst max/min
   angle then lexicographic point. Spacing is `max(5% of the owner's shortest edge, 1e-3 m)`; height
   is P1 barycentric `baryDepth` clamped to the owner face corner-depth bracket.
3. **Stop rule.** The split is admissible only when all hold: the owner face has at least one local
   neighbour; the candidate destroys positive thin-circumcircle weight; at most two of the three
   children are slivers (`min < 30°`); and neither child worst max angle exceeds the local neighbour
   worst max nor child worst min falls below the local neighbour worst min. A failed site is counted
   in `correction.rejected` and left unchanged; the owner is not retried indefinitely.
4. **Budget and count accounting.** One forced vertex per selected site, total forced sites bounded
   by `min(32, max(1, budget / 256))` (16 at 4 096, 32 at 16 384/32 768). A forced vertex uses the
   normal scheduler `insert` path and counts in `budget`, so `inserted` (synthesis + forced) equals
   the budget in both mode 1 and mode 2. `correction` records `flips`, `baseFlips`, `finalFlips`,
   `forced`, `added`, `removed`, `sites`, `rejected` separately; this design has `added == forced`
   and `removed == 0`.
5. **Unchanged invariants.** Forced candidates pass the existing scheduler `validate` gate (strict
   interior exact predicate, duplicate, spacing grid, LNDARE land, bracket). Original nodes, depths
   and constraints are untouched; the final surface uses the existing relaxation and slicing paths.

## 2. Commands and build

```
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release -j 12
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug -j 12
```

Product x-ray (`M = 0, 1, 2`):

```
build/release/leadline densify $DATA/<chart>.chart out_M.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-correction-loop M
build/release/iso_quality --iso out_M.iso --chart $DATA/<chart>.chart --worst 20000
```

Hidden GR4APP12 30 m / 100 m (`--holdout` and `--plot-center` only change):

```
build/release/crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart \
  --holdout 30 --sample-step 25 --densify-max-depth 0 --variant canonical --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --plot-center 29788.2 35392.4 --holdout-plot plot --holdout-records rec \
  --sched-correction-loop M
```

GR4 hidden 100 m uses `--holdout 100 --plot-center 30807.4357 36365.4212`. JP44MONC hidden 10 m
(16 384 points, frozen #216/#223 command; official crop gate uses the `iso_quality --bbox` tail):

```
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot \
  --holdout-records rec --sched-correction-loop M
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 2 plot
```

The full hidden/crop/larger/`recon_br`/probe/raw-iso/sliver/#151 rows used a temporary copy of the
previous `mech_lab_new.cpp` instrument (`/tmp/opencode/loop/mech_loop.cpp`) that adds
`correctionLoopMode` to the frozen scheduler flags and prints the `CORR` counters; it was not
committed. X-ray per-site matching uses the same level/300 m (break) and 400 m (loop) rules as
`WRINKLE_SEPARATING.md`.

## 3. X-ray results (#207 frozen sites, budget 4 096)

Correction counters first:

| chart | arm | flips (base+final) | forced | added | removed | sites | rejected |
|---|---|---:|---:|---:|---:|---:|---:|
| GR4APP12 | flips | 1 141 (1 125+16) | 0 | 0 | 0 | 0 | 0 |
| GR4APP12 | flips+forced | 1 141 (1 125+16) | 16 | 16 | 0 | 16 | 0 |
| JP44MONC | flips | 10 (8+2) | 0 | 0 | 0 | 0 | 0 |
| JP44MONC | flips+forced | 10 (8+2) | 15 | 15 | 0 | 16 | 1 |
| GR3CFQQK | flips | 559 (509+50) | 0 | 0 | 0 | 0 | 0 |
| GR3CFQQK | flips+forced | 561 (509+52) | 16 | 16 | 0 | 16 | 0 |

Every arm inserted 4 096 vertices (forced inside the budget) and reported
`dangling_interior_ends=0 isobath_on_land=0`.

| chart | arm | segs | unexc | max turn° | loops | unsup | mark | open | pinched | deg segs | slivers<30 |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GR4APP12 | base | 360 088 | 9 498 | 173.4 | 774 | 2 | 2 | 5 983 | 0 | 857 | 72 311 |
| GR4APP12 | flips | 360 232 | 8 950 | 176.1 | 709 | 2 | 2 | 5 955 | 0 | 875 | 73 024 |
| GR4APP12 | flips+forced | 360 232 | 8 950 | 176.1 | 709 | 2 | 2 | 5 955 | 0 | 875 | 73 035 |
| JP44MONC | base | 24 607 | 1 477 | 175.7 | 177 | 28 | 19 | 218 | 1 | 791 | 29 070 |
| JP44MONC | flips | 24 604 | 1 474 | 175.7 | 177 | 28 | 19 | 218 | 1 | 791 | 29 076 |
| JP44MONC | flips+forced | 24 586 | 1 459 | 175.7 | 177 | 28 | 19 | 218 | 1 | 782 | 29 070 |
| GR3CFQQK | base | 584 260 | 10 817 | 167.7 | 1 034 | 47 | 3 | 6 319 | 3 | 3 102 | 112 712 |
| GR3CFQQK | flips | 584 027 | 10 071 | 170.3 | 1 021 | 41 | 3 | 6 324 | 3 | 3 105 | 113 057 |
| GR3CFQQK | flips+forced | 583 900 | 10 064 | 170.3 | 1 021 | 41 | 3 | 6 322 | 3 | 3 073 | 113 063 |

Global reading: the loop reproduces the DDT gain on all three x-rays (GR4 −548 unexc/−65 loops,
JP44 −3/−0, GR3 −746/−13), and the forced phase adds a small further JP44 −15 and GR3 −7 unexcused
break reduction, no loop change and no max-turn change. It also raises GR4 max turn 173.4→176.1
and GR3 max turn 167.7→170.3 (new worst sites, not the frozen coordinates below); these are real
regressions to weigh before any promotion.

### Frozen-site table (nearest same-level break turn° / offset m, or loop per/area/support)

| chart | site | base | flips | flips+forced |
|---|---|---|---:|---:|
| GR4APP12 | W1 | 173.4(0) | 173.2(1) | 173.2(1) |
| GR4APP12 | W2 | 172.6(0) | 172.6(0) | 172.6(0) |
| GR4APP12 | W3 | 172.5(0) | 168.6(1) | 168.6(1) |
| GR4APP12 | L1 | 5.9/2/n(0) | 5.9/2/n(0) | 5.9/2/n(0) |
| GR4APP12 | C1 | 6.4/3/s(0) | 6.4/3/s(0) | 6.4/3/s(0) |
| JP44MONC | W1 | 175.7(0) | 175.7(0) | 175.7(0) |
| JP44MONC | W2 | 170.8(0) | 170.8(0) | 170.8(0) |
| JP44MONC | W3 | 166.6(0) | 166.6(0) | 166.6(0) |
| JP44MONC | L1 | 27.3/47/n(0) | 27.3/47/n(0) | 27.3/47/n(0) |
| JP44MONC | C1 | 38.6/87/s(0) | 38.6/87/s(0) | 38.6/87/s(0) |
| GR3CFQQK | W1 | 167.7(0) | 167.7(0) | 167.7(0) |
| GR3CFQQK | W2 | 165.3(0) | 165.3(0) | 165.3(0) |
| GR3CFQQK | W3 | 162.4(0) | 162.4(0) | 162.4(0) |
| GR3CFQQK | L1 | 4.2/1/s(0) | 4.2/1/s(0) | 4.2/1/s(0) |
| GR3CFQQK | C1 | 14.4/15/s(0) | 14.4/15/s(0) | 14.4/15/s(0) |

The arm is not a no-op on the frozen table: GR4APP12 W1 and W3 change on both correction arms
(173.4→173.2 and 172.5→168.6). The forced phase itself did not select any of the 15 frozen sites on
this run: its shape-ranked constrained-thin sites are different places (the frozen high-angle turns
come from local contour-slice geometry, not from the largest face-angle violation). This is a
limitation of the shape trigger, not of the swap step.

## 4. Hidden-isobath results (equal vertex count / budget)

All arms insert exactly the budget (32 768 or 16 384); `local` is 25 m REF→RECON sampling; `slivers`
is whole-surface min angle <30°; #151 is unchanged on every row (`dangling=0`, GR4 `land=0`, JP44
hidden baseline `land=7`).

| site | arm | `recon_br` n / mean / p95 (m) | unbounded n / mean | FULL uexc50 / max° / loops | CROP uexc50 / max° / loops | LARGER uexc50 / max° / loops | local FULL mean/p95 | local CROP mean/p95 | slivers<30 | #151 |
|---|---|---|---:|---:|---|---|---|---:|---:|---:|---|
| GR4 h30 | base | 21 792 / 130.635 / 628.749 | 5 368 / 183.635 | 289 / 146.30 / 27 | 1 / 62.90 / 0 | 30 / 103.50 / 2 | 22.569 / 72.042 | 15.698 / 34.274 | 68 826 | 0 / 0 |
| GR4 h30 | flips | 21 766 / 130.547 / 628.749 | 5 357 / 182.122 | 254 / 148.60 / 27 | 6 / 107.75 / 0 | 30 / 90.88 / 2 | 22.446 / 71.735 | 15.386 / 34.274 | 69 640 | 0 / 0 |
| GR4 h30 | flips+forced | 21 758 / 130.585 / 628.749 | 5 355 / 182.188 | 250 / 148.59 / 27 | 6 / 107.75 / 0 | 30 / 90.88 / 2 | 22.458 / 71.735 | 15.386 / 34.274 | 69 650 | 0 / 0 |
| GR4 h100 | base | 10 652 / 93.264 / 242.251 | 6 103 / 126.739 | 34 / 153.85 / 11 | 2 / 62.35 / 0 | 7 / 119.29 / 0 | 99.835 / 269.808 | 75.725 / 204.083 | 63 402 | 0 / 0 |
| GR4 h100 | flips | 10 673 / 92.450 / 239.239 | 6 108 / 135.791 | 34 / 165.18 / 13 | 2 / 62.18 / 0 | 7 / 114.02 / 0 | 99.776 / 267.990 | 76.360 / 198.070 | 64 332 | 0 / 0 |
| GR4 h100 | flips+forced | 10 693 / 92.634 / 240.466 | 6 104 / 135.669 | 30 / 165.18 / 13 | 3 / 64.25 / 0 | 7 / 112.34 / 0 | 99.724 / 267.904 | 75.921 / 198.199 | 64 350 | 0 / 0 |
| JP44 h10 | base | 3 953 / 144.375 / 520.758 | 2 796 / 100.501 | 106 / 160.69 / 20 | 1 / 76.54 / 0 | 39 / 142.16 / 9 | 117.063 / 363.301 | 201.472 / 416.993 | 22 265 | 0 / 7 |
| JP44 h10 | flips | 3 952 / 144.377 / 520.758 | 2 797 / 100.517 | 101 / 160.69 / 20 | 1 / 76.54 / 0 | 39 / 142.16 / 9 | 117.063 / 363.301 | 201.472 / 416.993 | 22 270 | 0 / 7 |
| JP44 h10 | flips+forced | 3 948 / 144.444 / 520.758 | 2 817 / 107.361 | 103 / 160.69 / 21 | 1 / 76.54 / 0 | 39 / 142.16 / 9 | 117.096 / 363.301 | 201.472 / 416.993 | 22 268 | 0 / 7 |

Correction counters on hidden sites:

| site | arm | flips (base+final) | forced | added | removed | sites | rejected |
|---|---|---:|---:|---:|---:|---:|---:|
| GR4 h30 | flips | 1 338 (829+509) | 0 | 0 | 0 | 0 | 0 |
| GR4 h30 | flips+forced | 1 336 (829+507) | 32 | 32 | 0 | 32 | 0 |
| GR4 h100 | flips | 1 498 (1 038+460) | 0 | 0 | 0 | 0 | 0 |
| GR4 h100 | flips+forced | 1 507 (1 038+469) | 32 | 32 | 0 | 32 | 0 |
| JP44 h10 | flips | 8 (6+2) | 0 | 0 | 0 | 0 | 0 |
| JP44 h10 | flips+forced | 8 (6+2) | 29 | 29 | 0 | 32 | 3 |

Hidden reading: the DDT x-ray gain is **not uniformly preserved**. On GR4 h30 flips improve full
unexcused 289→254 and `recon_br` mean 130.635→130.547, but the frozen crop regresses from
`1 / 62.90°` to `6 / 107.75°` and slivers rise +814. On GR4 h100 flips improve `recon_br`
93.264→92.450 and local full p95, but full max turn 153.85→165.18, full loops 11→13 and slivers
+930; the crop stays `2 / 62.18°`. JP44 h10 flips are the cleanest hidden arm: full unexcused
106→101, crop unchanged `1 / 76.54°`, local unchanged, `recon_br` within 0.002 m, slivers +5. The
forced phase is mixed to slightly negative on hidden sites: it takes JP44 full unexcused 101→103
and unbracketed `recon_br` mean 100.517→107.361 (loops 20→21), slightly worsens GR4 h100
`recon_br` vs flips (92.450→92.634) and crop `2/62.18→3/64.25`, while GR4 h30 full unexcused
254→250 and GR4 h100 full 34→30.

Worst-site coordinates on the hidden crops (same instrument):
- GR4 h30 full worst `(17341.8,26253.1)` 146.30° base → `(16866.3,7611.1)` 148.60°/148.59° on
  both correction arms; crop `(29177.6,36008.6)` 62.90° base → `(30118.1,34710.0)` 107.75° on
  both correction arms; larger `(31126.1,33548.0)` 103.50° → `(31351.0,38192.9)` 90.88°.
- GR4 h100 full `(10988.2,23596.2)` 153.85° → `(15241.9,20004.1)` 165.18°; crop
  `(28765.4,35853.9)` 62.35° → `(28766.3,35854.5)` 62.18° (flips) and `(31572.0,34847.6)` 64.25°
  (flips+forced); larger `(26134.0,36221.0)` 119.29° → `(33431.4,44212.0)` 114.02° (flips) /
  `(33431.2,44211.5)` 112.34° (flips+forced).
- JP44 h10 full worst `(1645.7,4789.9)` 160.69° in all three arms; crop `(9023.0,10066.7)` 76.54°
  in all three; larger `(4156.3,6159.6)` 142.16° in all three.

Surface probes / unrounded raw isos (same fixed 100×100 world grids as the #228 instrument; probes
finite, `raw common/total` exact unrounded `contourLevel` segment set, worst max sampled distance):

| site | comparison | probe n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | max Δz coord (z0→z1) | raw common / total | worst raw iso N0→N / N→N0 (m) |
|---|---|---:|---|---:|---|---|---|
| GR4 h30 | 0→1 | 9 592 | 0.266 / 0.000039 / 0.935 / 86.29 | 5 734 | (31384.90,8200.45): 287.02→373.31 | 8 308 / 11 104–11 086 | 56.106 / 50.615 |
| GR4 h30 | 0→2 | 9 592 | 0.348 / 0.001681 / 1.462 / 86.29 | 6 384 | same | 8 298 / 11 104–11 082 | 56.106 / 50.615 |
| GR4 h100 | 0→1 | 9 579 | 0.326 / 0.000172 / 1.494 / 76.98 | 5 952 | (31384.90,8200.45): 299.24→376.22 | 72 / 4 429–4 434 | 120.081 / 2 242.555 |
| GR4 h100 | 0→2 | 9 579 | 0.431 / 0.007088 / 2.184 / 76.98 | 6 423 | same | 72 / 4 429–4 437 | 120.081 / 2 242.555 |
| JP44 h10 | 0→1 | 9 660 | 0.000014 / 0 / 0 / 0.085 | 62 | (2333.89,23298.55): 16.17→16.09 | 769 / 945–945 | 1.228 / 1.228 |
| JP44 h10 | 0→2 | 9 660 | 0.000794 / 0 / 0.001059 / 0.966 | 2 041 | (466.78,24962.73): 14.08→13.12 | 540 / 945–953 | 15.904 / 877.078 |

The GR4 probe max is at `(31384.90,8200.45)` for both hidden GR4 sites (a slope/corner far from the
crop); JP44 flips change the surface only at the 1e-5 m mean level (62 probes >1e-6, max 8.5 cm),
which is why its hidden metrics are nearly unchanged, while JP44 forced changes 2 041 probes and
moves raw iso by up to 877 m on an unbracketed segment despite the frozen crop counts staying equal.

Slope / ODT / order controls from `WRINKLE_SEPARATING.md` are not replaced by this loop: the loop
does not touch `slopeWeight`, `slopeTargetMode`, `postLoopOdtIters` or `postLoopHeightSolve`, and it
leaves their verdict (slope target not the cause, ODT mixed, order-dependent heights real but not the
source of the frozen high-angle turns) in force. Its only controls are the opt-in swap pass and the
forced phase; the product defaults keep all those controls off.

### JP44 hidden check corner / official crop gate

The official `crossband_bench` + `iso_quality --bbox ... --worst 2 plot` gate was run for all three
modes with the commands above. All three produce the same crop row: `RECON 13` segments,
`maxTurn10 76.54`, `spikes50 1`, `unexc50 1`, `maxUnexc10 76.54`, closed loops 0, worst at the
W9 crossing `(9023.036,10066.717)`; the check-sounding neighbourhood near `(11132.585,11837.626)`
stays at `46.64°` (<50°, unchanged), and the gate remains `files=1 failures=1
FAIL(maxTurn10,maxTurn3,maxStickTurn)`. Thus the loop neither breaks nor fixes the JP44 check
corner or the baseline W9 crop failure; it is neutral there.

## 5. Proofs and focused tests

- **Default/modes bit-identical.** `correctionLoopMode` defaults to 0; the constructor only enters
  `applyInitialCorrectionSwap`, the forced phase only runs in mode 2, and the final swap only runs
  when mode > 0. Mode-0 `.iso` bodies and hidden mode-0 numbers reproduce the frozen #216/#228
  reference checks (`GR4 h30 21792/130.635/628.749`, `GR4 h100 10652/93.264/242.251`,
  `JP44 h10 3953/144.375/520.758`; x-ray counters as above). The canonical schema hash moves only
  because the declared off-by-default field was added: `203bb39bc809049b` (tension hash stays
  `1ca5e29abb91d0cf`).
- **New tests** (`tests/insert_scheduler_test.cpp`, plus param-schema parse in
  `tests/param_schema_test.cpp`):
  - `correction_loop_regular_mesh_negative_control` — regular planar square + constrained diagonal:
    no DDT flip, no site, `flips=forced=added=removed=sites=0` in modes 1 and 2.
  - `correction_loop_forced_trigger_determinism_and_stop_rule` — synthetic constrained thin fan:
    site selection deterministic, forced point strictly inside with exact predicates, spacing and
    bracket valid; the extreme all-sliver neighbour returns no candidate; two full scheduler runs
    have identical audit/input/TIN, one forced vertex, `added=forced=1`, `removed=0`, originals and
    constraints exact.
  - `correction_loop_flips_deterministic_constraints_and_vertex_count` — non-coplanar grid with a
    locked chain: mode 1 flips >0, zero forced, same vertex count, all faces CCW, exact originals,
    constraints unchanged, deterministic.
  - `correction_loop_real_fixture_budget_brackets_and_invariants` — real ENC fixture budget 80:
    modes keep equal vertex count (forced counted in the 80), forced ≥1, identical rerun,
    `added=forced`, `removed=0`, originals exact, every inserted height in its audit bracket,
    constraint edges present, #151 `dangling_interior_ends=0 isobath_on_land=0`.
- **Gates.** `scripts/lint.sh` on all changed C++ files: clang-format OK, cppcheck OK, lizard OK.
  `scripts/archcheck_gate.sh`: physical-design GREEN (only existing non-gating advisories).
  Release `leadline_tests`: **603 test(s), 0 failed, 0 check failure(s)**. Debug `ctest`: **3/3
  passed** (178.64 s).

## 6. Verdict and limits

**No product promotion; keep this opt-in.** The correction loop architecture (local free-edge DDT
swap pass with the existing ABN/sliver criteria, followed by at most one budget-counted forced
vertex only at a remaining constrained thin fan, with explicit `flips/forced/added/removed` counters)
is implemented, deterministic, preserves all #151 invariants and exact-original/constraint rules,
and keeps the budget vertex count equal between flips-only and forced arms. But:

1. **The DDT swap step is a real zero-vertex-count correction, not a universal fix.** On the
   #207 x-rays it reproduces the earlier DDT gain (GR4 −548 unexc/−65 loops, GR3 −746/−13, JP44
   −3/0), yet it raises the global x-ray max turn on GR4 (173.4→176.1°) and GR3 (167.7→170.3°),
   raises GR4 h30 hidden crop from `1 / 62.90°` to `6 / 107.75°`, raises GR4 h100 hidden full max
   turn/loops (153.85→165.18°, 11→13) and adds ~800–900 slivers on GR4 hidden sites. Only JP44 h10
   hidden is clean (full unexcused 106→101, crop unchanged). Therefore the GR4/GR3 x-ray gain does
   **not** survive hidden-isobath checks cleanly; if mode 1 is ever considered further it needs a
   hidden-validated trigger/scope, not a global free-edge pass.
2. **The forced phase as implemented is localized in count but not effective on the frozen A
   sites.** It selects 16/16/16 x-ray and 32/32/29 hidden constrained-thin shape sites under the
   stop rule, including two or three rejected sites where validation/stop fails, and it changes the
   frozen JP44/GR3 sites by zero and GR4 W1/W3 only through the flips. Ranking by face-angle
   narrowness does not locate the #207 high-turn slices; on hidden sites the forced vertices are
   mixed/slightly negative (JP44 unbracketed `recon_br` mean +6.8 m, full unexcused 101→103, loops
   20→21; GR4 h100 crop `2/62.18→3/64.25`). The forced phase remains a lab probe, not a cure for
   #207 A cases.
3. **What remains for the #232 loop.** (a) Replace the face-shape site ranking with a turn/stress
   trigger tied to the post-relax surface, using the #199 source-break excuse and/or a local
   stress/residual field, so only unexcused remaining turns request a forced vertex and the trigger
   can run inside the loop rather than only on the base chart. (b) Test the C1/#229 surface before
   judging forced placement, since the current P1-only shape score does not measure the surface the
   product default will use. (c) Bound/guard forced placement against hidden regressions (the
   #228/#232 cavity-overlap point and the stage-1 stop rule are not enough; height/bracket anchored
   to the local slice and a hidden-blind hold-out test are needed). (d) The slope target (#227) is
   not the issue for these sites, and the global order-independent post-loop solve remains a
   separate height-quality control, not a wrinkle fix.
