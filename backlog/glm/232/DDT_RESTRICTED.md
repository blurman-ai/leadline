# DDT_RESTRICTED — #232 restricted DDT trigger for the correction loop

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `f40cb2f`; product default stays `--sched-correction-loop 0`; modes 0/1/2 and all previous
> flags are bit-identical. Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs and temporary diagnostic tools: `/tmp/opencode/ddtr/` (not committed).

## 1. Diagnosis: which swaps move hidden lines

The correction loop (mode 1) applies the existing DDT free-edge pass (`ddtSwap`, ABN criterion,
`minGain=0.01`, `alignWeight=0`, sliver floor 20°, free edges only, `maxPasses=20`) to the chart TIN
before synthesis and to the final TIN after it. Swap counts on the frozen runs:

| site | arm | flips (base + final) | forced |
|---|---|---:|---:|
| GR4APP12 x-ray | mode 1 | 1 141 (1 125 + 16) | 0 |
| JP44MONC x-ray | mode 1 | 10 (8 + 2) | 0 |
| GR3CFQQK x-ray | mode 1 | 559 (509 + 50) | 0 |
| GR4 hidden 30 m | mode 1 | 1 338 (829 + 509) | 0 |
| GR4 hidden 100 m | mode 1 | 1 498 (1 038 + 460) | 0 |
| JP44 hidden 10 m | mode 1 | 8 (6 + 2) | 0 |

**Base and final passes both create the hidden 30 m crop kink.** A temporary lab ablation on GR4
hidden 30 m ran the two passes separately (base only: 829 flips; final only: 1 249 flips; these lab
modes are not the released modes). Both arms reproduce the crop worst `6 / 107.75°` at the same
coordinate `(30118.1, 34710.0)`:

| GR4 hidden 30 m arm | flips | full unexc / max / loops | crop unexc / max | larger unexc / max / loops |
|---|---:|---|---|---|
| mode 0 | 0 | 289 / 146.30 / 27 | 1 / 62.90 | 30 / 103.50 / 2 |
| base-only lab | 829 | 272 / 144.23 / 27 | 6 / 107.75 | 30 / 91.38 / 2 |
| final-only lab | 1 249 | 257 / 120.85 / 27 | 6 / 107.75 | 32 / 91.26 / 2 |
| mode 1 (both) | 1 338 | 254 / 148.60 / 27 | 6 / 107.75 | 30 / 90.88 / 2 |

The shared cause is the original chart free edges: swaps made on the base chart TIN persist as edges
between original chart nodes in the final mesh, and the final pass swaps the same edges. The two
nearest mode 1 swaps to the new crop turn `(30118.1, 34710.0)` are:

| pass | swap midpoint | z (m) | gain | twist (m) | old min / max° | new min / max° | width / gap (m) | contour dist (m) | sounding dist (m) | #199 break ratio | hidden dist (m) |
|---|---|---:|---:|---:|---|---|---:|---:|---:|---:|---:|
| base | (30111.2, 34714.8) | 22.5 | 0.1773 | 17.72 | 38.50 / 99.95 | 25.57 / 118.92 | 94.1 / 30 | 33.2 | 280.7 | 13.50 | 6.6 |
| base | (30095.4, 34731.2) | 22.5 | 0.0334 | 2.90 | 23.30 / 96.25 | 20.29 / 109.92 | 94.1 / 30 | 43.4 | 275.1 | 13.51 | 0.5 |

Both swaps lie in the broad 20–50 m strip created by holding out the 30 m rung, far from any #199
source-break excuse, and change the non-coplanar quad diagonal by up to 17.7 m (twist = height
difference at the diagonal intersection). The hidden 30 m level passes through such quads and acquires
a kink. This is a local surface change, not a metric artefact: mode 0→1 probes move by mean 0.266 m
(p95 0.935, max 86.29), raw level-30 segments share 8 308 of 11 104 / 11 086, and worst raw iso
deviation is 56.106 / 50.615 m (LOOP_DESIGN §4).

**Feature classification of all mode 1 swaps.** Features were logged per flip at swap time from the
current TIN and the chart: edge/face world angles, quad twist (diagonal-intersection height mismatch),
combined local ABN gain, local strip width/gap between bracketing charted rungs, distance to nearest
contour segment and sounding, #199 break ratio (distance to bracketing-rung source break / its derived
near radius; ≤1 is an excused source break), and distance to the hidden reference line (diagnostic
only). Medians:

| run / group | n | gain | twist m | old min° | new min° | old max° | new max° | width m | gap m | contour m | sounding m | break ratio | hidden m |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GR4 x-ray all | 1 141 | 0.03 | 3.28 | 30.59 | 24.08 | 94.90 | 112.98 | 120.8 | 10 | 23.7 | 134.2 | 4.12 | — |
| GR4 hidden 30 m all | 1 338 | 0.02 | 4.02 | 32.21 | 24.79 | 92.82 | 113.51 | 223.4 | 30 | 42.4 | 145.1 | 3.94 | 169.7 |
| GR4 hidden 30 m crop | 16 | 0.02 | 4.94 | 28.78 | 24.18 | 96.03 | 113.52 | 118.5 | 30 | 39.7 | 173.6 | 3.53 | 70.2 |
| GR4 hidden 30 m hidden<50 m | 225 | 0.03 | 4.10 | 30.48 | 24.23 | 93.73 | 111.08 | 102.7 | 30 | 31.8 | 121.9 | 6.90 | 23.5 |
| GR4 hidden 100 m all | 1 498 | 0.02 | 3.86 | 32.48 | 24.74 | 92.31 | 113.65 | 232.1 | 30 | 39.0 | 147.0 | 3.96 | 168.7 |
| JP44 hidden 10 m all | 8 | 0.02 | 1.20 | 24.58 | 23.73 | 119.27 | 114.49 | 20.1 | 3 | 11.5 | 54.0 | 5.55 | — |

The legacy guard admits almost every swap only through its absolute 20° floor, not through the
no-worsening branch: 99.1% of GR4 x-ray swaps and 99.7% of hidden 30 m swaps have `newMin < oldMin`;
median new face min angle is 24.1–24.8°. The diagonal ABN cost itself rises on 99% of swaps (median
0.0154→0.0204 on GR4 x-ray); the ABN gain comes from the four outer quad edges (`dOuter` negative).
On the thinned hidden chart the held-out rung creates broad strips (gap 20–50, gap/link ≈ 0.95)
where such swaps alter the hidden level; mode 1 adds +814 / +930 / +5 slivers on GR4 h30 / h100 /
JP44 h10 and changes hidden h100 loops 11→13.

**Control screens.** A temporary evaluator tested chart-derived criteria and shape guards on the
same six sites (world-angle shape guard; screening instrument differs from the product sliver count
by at most a few faces near 30°). Representative arms (x-ray unexc/loops/max°; hidden crop max° /
full max° / full loops):

| criterion | GR4 x-ray | JP44 x-ray | GR3 x-ray | h30 crop / full / loops | h100 crop / full / loops |
|---|---|---|---|---|
| mode 1 (all swaps) | 8950 / 709 / 176.14 | 1474 / 177 / 170.33 | 10071 / 1021 / 170.33 | 107.75 / 148.60 / 27 | 62.18 / 165.18 / 13 |
| new-face floor 22° | 9145 / 710 / 176.31 | 1467 / 177 / 175.70 | 10244 / 1026 / 170.33 | 61.97 / 140.18 / 27 | 62.29 / 152.43 / 12 |
| new-face floor 24° | 9296 / 743 / 176.31 | 1467 / 177 / 175.70 | 10330 / 1026 / 170.33 | 61.97 / 120.02 / 27 | 62.32 / 152.43 / 11 |
| new-face floor 25° | 9358 / 758 / 176.31 | 1467 / 177 / 175.70 | 10358 / 1026 / 170.33 | 61.97 / 120.44 / 27 | 61.18 / 152.43 / 12 |
| new-face floor 30° | 9446 / 755 / 175.97 | 1477 / 177 / 175.70 | 10651 / 1034 / 167.70 | 62.90 / 147.59 / 27 | 60.78 / 153.85 / 12 |
| gain ≥ 0.05 | 9150 / 709 / 176.16 | 1454 / 177 / 175.70 | 10465 / 1028 / 167.70 | 61.97 / 140.31 / 27 | 69.23 / 151.67 / 12 |
| twist ≤ 10 m | 9042 / 767 / 175.52 | 1474 / 177 / 175.70 | 10570 / 1028 / 170.33 | 61.97 / 146.37 / 27 | 62.49 / 167.70 / 11 |
| gap ≤ 0.5 × local source spacing | 8975 / 709 / 176.14 | 1474 / 177 / 175.70 | 10073 / 1021 / 170.33 | 62.90 / 149.15 / 27 | 53.18 / 167.70 / 13 |
| floor 24° OR gain ≥ 0.2 (selected) | 9222 / 743 / 176.31 | 1467 / 177 / 175.70 | 10320 / 1026 / 170.33 | 61.97 / 120.02 / 27 | 62.11 / 152.43 / 11 |

No single spatial feature separated the crop swaps from the x-ray gain: crop swaps are a mixture of
weak and strong ABN gains, large and small twists, and both near-contour and interior positions. The
shape-floor screen is the control that fixes both hidden crop regressions and the hidden 100 m loop
count without dropping the x-ray gain to noise. A pure gain threshold fixes h30 but leaves h100 crop
max at 69.23°; twist and local-spacing filters leave other hidden max/loop regressions. Combining a
strict 24° floor with a high-stress exception (ABN gain ≥ 0.2) keeps significantly more x-ray gain
than the floor alone while retaining the clean hidden crop/full/loop behaviour.

## 2. Implemented opt-in variant (mode 3)

`--sched-correction-loop 3` (schema range extended 0..3; existing 0/1/2 unchanged, default 0):

- Same two free-edge DDT passes as mode 1 (base chart before synthesis, final TIN after synthesis),
  same `minGain=0.01`, `alignWeight=0`, exact convexity, constrained/wall edges never flipped,
  touched-guard, monotonic functional decrease, `maxPasses=20`, and stop at zero flips in a pass.
  No forced phase in mode 3.
- Restricted criterion: a new face pair whose **world** minimum angle is below `24°` is accepted only
  if its combined local ABN gain is at least `0.2` (dimensionless normal-jump cost, 20× the pass
  `minGain`). Otherwise the swap is skipped before `applyFlip`; the touched guard is not marked.
  World angles use the chart's per-axis scales (`unitsPerMeterY = chart.scaleY`), so anisotropic grids
  do not silently change the threshold. Constants are universal geometry/stress thresholds, not
  per-chart values; the chosen floor is stricter than the legacy 20° DDT floor and below the 30° #232
  thin-face bound.
- Mode 3 uses the same `CorrectionStats` (`flips`, `baseFlips`, `finalFlips`, zero `forced/added/removed/sites`)
  and the same budget/insertion paths.
- Code: `DdtLimits::{restrictedMinAngleDeg, restrictedStressGain, unitsPerMeterY}` and
  `restrictedGuardOk` in `src/interpolate/ddt.*`; `correctionDdtLimits` and mode-3 call sites in
  `src/interpolate/insert_scheduler.cpp`; schema entry `correctionLoopMode` in `src/params/param_schema.cpp`.
- Focused tests: `ddt_restricted_guard_negative_and_stress_positive_controls` (floor blocks; stress
  exception restores legacy when below pass gain; determinism, CCW, originals/constraints, ABN
  monotonicity); existing `correction_loop_*` tests extended to mode 3 for regular-square negative
  control and non-coplanar grid positive control (determinism, equal count, CCW, originals, constraints);
  `correction_loop_restricted_real_fixture_budget_brackets_and_invariants` (80-vertex budget,
  deterministic rerun, brackets, #151); `param_schema_test` parsing of mode 3. All pass.

## 3. Commands and build

```
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release -j 10
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug -j 10

# Product x-ray (M = 0, 1, 2, 3)
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-correction-loop M
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 20000

# GR4 hidden 30 m; 100 m uses --holdout 100 --plot-center 30807.4357 36365.4212
build/release/crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart \
  --holdout 30 --sample-step 25 --densify-max-depth 0 --variant canonical --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --plot-center 29788.2 35392.4 --holdout-plot plot --holdout-records rec \
  --sched-correction-loop M

# JP44 hidden 10 m and official crop gate tail
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot \
  --holdout-records rec --sched-correction-loop M
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 2 plot

# Full instrument (crop + larger box + full, recon_br, local ref->rec, probes, raw unrounded iso)
c++ -std=c++20 -O3 -DNDEBUG -Isrc /tmp/opencode/loop/mech_loop.cpp \
  build/release/libleadline_lab.a build/release/libleadline_product.a -o /tmp/opencode/ddtr/mech_clean2
/tmp/opencode/ddtr/mech_clean2 hidden <gr4_h30|gr4_h100|jp44_h10> 0 <prefix> M
/tmp/opencode/ddtr/mech_clean2 xray <GR4APP12|JP44MONC|GR3CFQQK> 0 <prefix> M
/tmp/opencode/ddtr/mech_clean2 compare <prefix0> <prefixM>
```

Diagnostic tracing/screening used temporary copies of ddt/insert-scheduler hooks and
`/tmp/opencode/ddtr/eval.cpp` + `run_batch.py` (not committed); they did not change the released
modes 0/1/2.

## 4. Re-measured full instrument (mode 0 vs mode 3 = restricted)

### X-ray (#207 frozen sites, budget 4 096)

Every arm inserts 4 096 vertices; #151 `dangling=0 land=0` on all charts. Mode 3 flips are
GR4APP12 607 (597+10), JP44MONC 5 (5+0), GR3CFQQK 298 (266+32), forced 0.

| chart | arm | flips | segs | unexc | max turn° | loops | unsup | open | pinched | deg | slivers <30° | #151 |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| GR4APP12 | mode 0 | 0 | 360 088 | 9 498 | 173.4 | 774 | 2 | 5 983 | 0 | 857 | 72 311 | 0 / 0 |
| GR4APP12 | mode 1 | 1 141 | 360 232 | 8 950 | 176.1 | 709 | 2 | 5 955 | 0 | 875 | 73 024 | 0 / 0 |
| GR4APP12 | mode 2 | 1 141 | 360 232 | 8 950 | 176.1 | 709 | 2 | 5 955 | 0 | 875 | 73 035 | 0 / 0 |
| GR4APP12 | mode 3 | 607 | 360 403 | 9 222 | 176.3 | 743 | 2 | 5 955 | 0 | 868 | 72 685 | 0 / 0 |
| JP44MONC | mode 0 | 0 | 24 607 | 1 477 | 175.7 | 177 | 28 | 218 | 1 | 791 | 29 070 | 0 / 0 |
| JP44MONC | mode 1 | 10 | 24 604 | 1 474 | 175.7 | 177 | 28 | 218 | 1 | 791 | 29 076 | 0 / 0 |
| JP44MONC | mode 2 | 10 | 24 586 | 1 459 | 175.7 | 177 | 28 | 218 | 1 | 782 | 29 070 | 0 / 0 |
| JP44MONC | mode 3 | 5 | 24 602 | 1 467 | 175.7 | 177 | 28 | 218 | 1 | 791 | 29 073 | 0 / 0 |
| GR3CFQQK | mode 0 | 0 | 584 260 | 10 817 | 167.7 | 1 034 | 47 | 6 319 | 3 | 3 102 | 112 712 | 0 / 0 |
| GR3CFQQK | mode 1 | 559 | 584 027 | 10 071 | 170.3 | 1 021 | 41 | 6 324 | 3 | 3 105 | 113 057 | 0 / 0 |
| GR3CFQQK | mode 2 | 561 | 583 900 | 10 064 | 170.3 | 1 021 | 41 | 6 322 | 3 | 3 073 | 113 063 | 0 / 0 |
| GR3CFQQK | mode 3 | 298 | 584 034 | 10 320 | 170.3 | 1 026 | 40 | 6 286 | 3 | 3 103 | 112 897 | 0 / 0 |

Mode 3 keeps 50% / 67% of the mode-1 unexcused-break gain on GR4 / GR3 (−276 / −497), keeps the
JP44 gain (−10, better than mode-1 flips −3 and mode-2 forced −18), and lowers loops on all three
charts (−31 / 0 / −8). It still inherits the mode-1 x-ray max-turn regression: GR4 new worst
176.3° at level 31 `(6619.4, 10619.8)` (base worst 173.4° at level 49 `(14630.1, 28916.6)`, which is
173.2° in mode 3); GR3 new worst 170.3° at level 28 `(28000.5, 20043.0)` (base worst 167.7° at level
38 `(72766.0, 32889.0)`, still present in mode 3). Slivers still rise +374 / +3 / +185 over baseline
but are below the mode-1 rises (+713 / +6 / +345 on these evals).

### Hidden GR4 30/100 m and JP44 10 m (equal budget)

Mode 3 inserts exactly the budget (32 768 or 16 384); forced = added = removed = 0; #151 is unchanged
(h30 0 / 0, h100 0 / 0, JP44 baseline `land=7`). Mode 3 flips: h30 787 (433+354), h100 876 (555+321),
JP44 h10 5 (3+2).

| site | arm | `recon_br` n / mean / p95 (m) | unbound n / mean | FULL uexc50 / max° / loops | CROP uexc50 / max° / loops | LARGER uexc50 / max° / loops | local FULL mean/p95 | local CROP mean/p95 | slivers <30 |
|---|---|---|---:|---|---|---|---:|---:|---:|
| GR4 h30 | mode 0 | 21 792 / 130.635 / 628.749 | 5 368 / 183.635 | 289 / 146.30 / 27 | 1 / 62.90 / 0 | 30 / 103.50 / 2 | 22.569 / 72.042 | 15.698 / 34.274 | 68 826 |
| GR4 h30 | mode 1 | 21 766 / 130.547 / 628.749 | 5 357 / 182.122 | 254 / 148.60 / 27 | 6 / 107.75 / 0 | 30 / 90.88 / 2 | 22.446 / 71.735 | 15.386 / 34.274 | 69 640 |
| GR4 h30 | mode 2 | 21 758 / 130.585 / 628.749 | 5 355 / 182.188 | 250 / 148.59 / 27 | 6 / 107.75 / 0 | 30 / 90.88 / 2 | 22.458 / 71.735 | 15.386 / 34.274 | 69 650 |
| GR4 h30 | mode 3 | 21 765 / 130.650 / 628.749 | 5 355 / 182.272 | 272 / 120.02 / 27 | 1 / 61.97 / 0 | 25 / 103.58 / 2 | 22.465 / 71.098 | 15.680 / 34.274 | 69 293 |
| GR4 h100 | mode 0 | 10 652 / 93.264 / 242.251 | 6 103 / 126.739 | 34 / 153.85 / 11 | 2 / 62.35 / 0 | 7 / 119.29 / 0 | 99.835 / 269.808 | 75.725 / 204.083 | 63 402 |
| GR4 h100 | mode 1 | 10 673 / 92.450 / 239.239 | 6 108 / 135.791 | 34 / 165.18 / 13 | 2 / 62.18 / 0 | 7 / 114.02 / 0 | 99.776 / 267.990 | 76.360 / 198.070 | 64 332 |
| GR4 h100 | mode 2 | 10 693 / 92.634 / 240.466 | 6 104 / 135.669 | 30 / 165.18 / 13 | 3 / 64.25 / 0 | 7 / 112.34 / 0 | 99.724 / 267.904 | 75.921 / 198.199 | 64 350 |
| GR4 h100 | mode 3 | 10 610 / 93.080 / 241.099 | 6 080 / 127.521 | 29 / 152.43 / 11 | 1 / 62.11 / 0 | 7 / 92.33 / 0 | 99.985 / 270.176 | 74.229 / 197.236 | 63 943 |
| JP44 h10 | mode 0 | 3 953 / 144.375 / 520.758 | 2 796 / 100.501 | 106 / 160.69 / 20 | 1 / 76.54 / 0 | 39 / 142.16 / 9 | 117.063 / 363.301 | 201.472 / 416.993 | 22 265 |
| JP44 h10 | mode 1 | 3 952 / 144.377 / 520.758 | 2 797 / 100.517 | 101 / 160.69 / 20 | 1 / 76.54 / 0 | 39 / 142.16 / 9 | 117.063 / 363.301 | 201.472 / 416.993 | 22 270 |
| JP44 h10 | mode 2 | 3 948 / 144.444 / 520.758 | 2 817 / 107.361 | 103 / 160.69 / 21 | 1 / 76.54 / 0 | 39 / 142.16 / 9 | 117.096 / 363.301 | 201.472 / 416.993 | 22 268 |
| JP44 h10 | mode 3 | 3 953 / 144.379 / 520.758 | 2 796 / 100.501 | 106 / 160.69 / 20 | 1 / 76.54 / 0 | 39 / 142.16 / 9 | 117.064 / 363.301 | 201.472 / 416.993 | 22 268 |

Mode 3 hidden reading: both targeted crop regressions are gone and improved relative to mode 0
(h30 `1 / 61.97°` vs `1 / 62.90°`; h100 `1 / 62.11°` vs `2 / 62.35°`), h30 full max falls 26.3° with
loops unchanged, h100 full improves unexcused/max and keeps loops 11, larger boxes improve, and JP44
hidden is neutral (identical counts, recon within 0.004 m). Residual small differences versus mode 0:
h30 `recon_br` mean +0.015 m, larger max +0.08° at the base worst `(31126.1, 33548.0)`, local larger
mean +0.079 m; h100 unbounded `recon_br` mean +0.782 m and local FULL mean +0.150 m / p95 +0.368 m;
slivers +467 / +541 / +3; x-ray max turn +2.9° / +2.6° on GR4 / GR3.

### Probes and raw unrounded isos (fixed 100×100 world grids, mode 0 → mode 3)

`PROBE_DIFF` is finite probe height difference; `RAWISO` is exact unrounded `contourLevel` segment
sets (hidden single held-out level; x-ray all 43/25/42 levels).

| site | comparison | probes n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | max Δz at | raw common / total | worst raw iso N0→N / N→N0 (m) |
|---|---|---:|---|---:|---|---:|---|
| GR4 h30 | 0→3 | 9 592 | 0.188 / 0.000013 / 0.506 / 20.14 | 5 562 | (29494.24,12574.03) 299.76→279.62 | 8 597 / 11 104–11 085 | 56.106 / 50.615 |
| GR4 h100 | 0→3 | 9 579 | 0.225 / 0.000062 / 1.027 / 22.85 | 5 813 | (29494.24,12574.03) 302.03→279.17 | 73 / 4 429–4 390 | 118.741 / 553.420 |
| JP44 h10 | 0→3 | 9 660 | 0.000013 / 0 / 0 / 0.085 | 47 | (2333.89,23298.55) 16.17→16.09 | 785 / 945–945 | 1.228 / 1.228 |
| GR4 x-ray | 0→3 | 9 592 | 0.104 / 0 / 0.000016 / 95.67 | 718 | (29494.24,12574.03) 250.63→346.31 | 349 558 / 360 088–360 403 | 63.537 / 182.899 |
| JP44 x-ray | 0→3 | 9 697 | 0.000000 / 0 / 0 / 0.001 | 4 | (35941.89,24962.73) 7.97→7.98 | 24 538 / 24 607–24 602 | 9.642 / 8.060 |
| GR3 x-ray | 0→3 | 8 760 | 0.025 / 0 / 0 / 73.10 | 269 | (54050.53,16866.67) 180.75→253.85 | 573 188 / 584 260–584 034 | 169.824 / 117.174 |

For the hidden 30 m site the mode 3 probe max is 20.14 m (mode 1: 86.29 m) and raw common is
8 597 (mode 1: 8 308); hidden 100 m raw common is 73 (mode 1: 72) with worst opposite-direction raw
deviation 553.420 m (mode 1: 2 242.555 m). JP44 hidden probes change at 47 samples >1e-6 (mode 1: 62).

### Worst sites (mode 3)

- GR4 x-ray: worst unexcused break level 31 176.3° at `(6619.4, 10619.8)`; base worst level 49
  173.4° at `(14630.1, 28916.6)` moves to level 49 173.2° at `(14630.0, 28917.3)`.
- JP44 x-ray: unchanged worst level 8 175.7° at `(39355.2, 25024.7)`.
- GR3 x-ray: worst unexcused break level 28 170.3° at `(28000.5, 20043.0)`; base worst level 38
  167.7° at `(72766.0, 32889.0)` remains as second.
- GR4 hidden 30 m: full worst `(914.4, 9964.2)` 120.02° (base `(17341.8, 26253.1)` 146.30°);
  crop worst `(29178.5, 36008.2)` 61.97° (base `(29177.6, 36008.6)` 62.90°; mode 1
  `(30118.1, 34710.0)` 107.75°); larger worst `(31126.1, 33548.0)` 103.58° (base same coordinate
  103.50°).
- GR4 hidden 100 m: full worst `(11053.2, 23621.4)` 152.43° (base `(10988.2, 23596.2)` 153.85°);
  crop worst `(28766.1, 35854.1)` 62.11° (base `(28765.4, 35853.9)` 62.35°); larger worst
  `(33523.3, 44231.7)` 92.33° (base `(26134.0, 36221.0)` 119.29°).
- JP44 hidden 10 m: full `(1645.7, 4789.9)` 160.69°, crop `(9023.0, 10066.7)` 76.54°, larger
  `(4156.3, 6159.6)` 142.16°, all unchanged from base; official crop gate row is unchanged
  (`RECON 13 segs, maxTurn10 76.54°, spikes50 1, unexc50 1, loops 0`, gate FAIL).

## 5. Proofs and gates

- **Modes 0/1/2 bit-identical.** `DdtLimits` restricted fields default 0, so `restrictedGuardOk`
  returns true before any geometry; mode 0/1/2 paths execute the original code. ISO bodies (all lines
  except META) of freshly built mode 0/1/2 outputs are byte-identical to the frozen f40cb2f outputs:
  GR4APP12 `e1cb46f128f6e238` / `c8cbb36f3dfd6d74` / `c8cbb36f3dfd6d74`; JP44MONC
  `49266e75c70fe3c1` / `b05a454093c340f1` / `290162a97bdd11ec`; GR3CFQQK
  `9ea1d6374862adb6` / `15583177067b6c72` / `ab186f69a3427c7a` (old and new bodies equal on every
  row). Hidden GR4 30 m mode 0/1/2 instrument outputs and counters match the frozen logs exactly.
  Canonical schema hash remains `203bb39bc809049b`; tension hash remains `1ca5e29abb91d0cf`.
- **#151 invariants.** Mode 3 `dangling_interior_ends=0` and `isobath_on_land=0` on all x-ray and
  GR4 hidden arms; JP44 hidden baseline `land=7` is unchanged; all forced/added/removed columns zero
  and budgets equal across modes.
- **Determinism/constraints/stop rule.** Focused tests cover restricted floor block, impossible floor
  (zero flips, mesh unchanged), stress-exception positive control (gain threshold below pass minGain
  restores legacy flips), deterministic reruns, convex CCW faces, originals and constrained edges
  unchanged, equal budget counts, brackets and #151.
- **Gates.** `scripts/lint.sh` on changed C++ files: clang-format OK, cppcheck OK, lizard OK.
  `scripts/archcheck_gate.sh`: physical-design GREEN (only non-gating cognitive-complexity advisories).
  Release `leadline_tests`: **608 test(s), 0 failed, 0 check failure(s)**. Debug `ctest`: **3/3
  passed** (188.64 s).

## 6. Verdict

`--sched-correction-loop 3` is a deterministic opt-in restricted DDT variant: same free-edge swaps and
stop rule, plus a 24° world-angle new-face floor with a 0.2 ABN-gain high-stress exception. It keeps
the main #207 x-ray gain (GR4 unexc 9 498→9 222, loops 774→743; JP44 1 477→1 467; GR3 10 817→10 320,
loops 1 034→1 026) and removes the hidden crop regressions that mode 1/2 introduced (GR4 h30
`1/62.90°→1/61.97°`, h100 `2/62.35°→1/62.11°`), improves hidden h100 full max/loops and both hidden
full max turns, and keeps JP44 hidden neutral. It does not fully remove every side effect: x-ray max
turn remains 176.3° on GR4 and 170.3° on GR3 (the mode-1 regression, +2.9°/+2.6°), GR4 hidden slivers
rise +467/+541 (less than mode 1's +814/+930), and small non-crop metric changes remain (GR4 h30
`recon_br` mean +0.015 m, local larger mean +0.079 m; h100 local full mean +0.150 m/p95 +0.368 m,
unbounded `recon_br` mean +0.782 m). Product default remains mode 0; no incoming promotion or #151
relaxation is made. Next work, if pursued, is the x-ray max-turn site at `(6619.4, 10619.8)` and
sliver-count neutrality of the restricted guard.
