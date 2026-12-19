# COMBINED_LAW — #228 near-source placement plus #232 forced plateau poll (mode 13)

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `a71398a`; product default stays `--sched-placement-law 0` and `--sched-post-loop-height` stays
> off. Modes 0–12 are unchanged. Mode 13 is opt-in.
> Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs, temporary lab source and comparisons: `/tmp/opencode/combined/` (not committed).

## What was built

Opt-in `--sched-placement-law 13` combines the two existing arms without changing either:

- the coarse-face path uses every mode-11 decision unchanged: height-evidence gate/order, centroid-held
  payload, centroid fallback, exact-level plateau guard, admission parity, mode-7 child-shape guard,
  mode-9 strip-profile height guard, and the `nearSourceData` test (contour link or sounding spacing),
  keeping the exact mode-0 centroid candidate mid-strip;
- the source list also appends the mode-12 mesh-global `poll` (`pollForcedPlateau`) with the chart-derived
  angle-bisector forced vertex, 50° local exact-level turn trigger, one vertex per sounding, and the
  base-TIN sharp-neighbour guard;
- state construction builds both `initForcedMode11(in)` (base-TIN snapshot, pinned constraint endpoints)
  and `buildPlateauSoundings` for mode 13. The post-loop height solve is independent of the law and
  applies when `--sched-post-loop-height` is enabled.

Changed files: `src/interpolate/insert_generators.cpp`, `src/interpolate/insert_scheduler.h`,
`src/params/param_schema.cpp`, `tests/insert_scheduler_test.cpp`. Parameter schema upper bound 12 → 13;
schema text documents mode 13. Exact predicates, strictly interior insertion, brackets, spacing, land,
deterministic ordering and #151 invariant rules are untouched.

## Commands

Build and gates:

```
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release -j 8
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build/debug -j 8
scripts/lint.sh src/interpolate/insert_generators.cpp src/interpolate/insert_scheduler.h \
  src/params/param_schema.cpp tests/insert_scheduler_test.cpp
(cd build/debug && ctest --output-on-failure)
./build/release/leadline_tests
```

Full instrument (crop + larger box + full plot, `recon_br`, local 25 m REF→RECON, 100×100 world-grid
probes, raw unrounded `contourLevel` segments, slivers<30, #151 invariants, JP44 true turns). The lab is
`/tmp/opencode/order/mech_order.cpp` extended with `forced` count and `trueTurnAt`; compiled against the
Release libraries:

```
c++ -std=c++20 -O3 -DNDEBUG -Isrc /tmp/opencode/combined/combined_lab.cpp \
  build/release/libleadline_lab.a build/release/libleadline_product.a \
  -o /tmp/opencode/combined/lab_new
/tmp/opencode/combined/lab_new hidden <gr4_h30|gr4_h100|jp44_h10> N <post 0|1> prefix
/tmp/opencode/combined/lab_new xray <JP44MONC|GR3CFQQK|GR4APP12> N <post 0|1> prefix
/tmp/opencode/combined/lab_new compare prefixA prefixB
```

The baseline lab used the same source linked against libraries built from `HEAD` (`a71398a`) archived
in `/tmp/opencode/combined/base_src` (`-DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON`).

Product x-rays (4096 points; `leadline densify ... --sched-placement-law N [--sched-post-loop-height]`
followed by `iso_quality --iso out.iso --chart <chart>.chart --worst 0`):

```
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law N [--sched-post-loop-height]
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

JP44MONC hidden 10 m official gate (16384 points, need-gain 10):

```
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot \
  --holdout-records rec --sched-placement-law N [--sched-post-loop-height]
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 2 plot
```

The fixed lab options are the frozen #216/#223 commands: GR4 h30/h100 budget 32768 with
`--sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile`; JP44 h10 budget 16384 with
`--sched-need-gain 10`; all arms canonical + local QP relax + chart bracket, identical constraint
vertices. Crop boxes: GR4 h30 `28988.20,34592.40,30588.20,36192.40`, GR4 h100
`26807.44,32365.42,34807.44,40365.42`, JP44 `7136.15,7839.27,15136.15,15839.27`; larger boxes are
the same centres ±4000 m.

## Proofs, tests and unchanged modes 0–12

- **Modes 0–12 unchanged (real outputs, baseline vs new).** The baseline and new labs were run on the same
  inputs. Hidden GR4 h30, GR4 h100 and JP44 h10 at post=1 for modes 0, 11 and 12 have byte-identical
  probe and raw-iso files (SHA-256 equal). On GR4APP12 product x-ray at post=1 all thirteen modes 0–12 have
  byte-identical probe and raw-iso files against the baseline. The code diff only extends guards to 13;
  no branch executed by modes 0–12 changes.
- **Combined correctness and invariants.** New test
  `insert_scheduler_mode13_combined_near_source_and_forced_poll` checks: mode 13 has four sources including
  a poll; on the near-source/mid-strip synthetic faces its coarse proposal equals mode 11 point, height,
  priority, target, spacing, benefit and bracket (moves near source, centroid mid-strip); on the forced
  plateau chart its poll returns the same forced point/owner as mode 12 with `spacingM == targetM`; the
  combined scheduler run twice has identical audit/mesh/depth, originals exact, brackets, topology,
  `insertedForced >= 1`, and #151 `dangling_interior_ends == 0`, `isobath_on_land == 0`; the all-below
  negative control poll proposes nothing.
  `insert_scheduler_placement_laws_deterministic_and_invariant` now runs modes 1–13.
- **Gates.** `scripts/lint.sh` on the four changed files: clang-format OK, cppcheck OK, lizard OK.
  Release `leadline_tests`: **595 test(s), 0 failed, 0 check failure(s)**. Debug `ctest`: **3/3 passed**
  (160.66 s).
- **#151 on measurements.** Every product x-ray reports `dangling_interior_ends=0, isobath_on_land=0`.
  GR4 hidden 30/100 report 0/0. JP44 hidden 10 m reports dangling=0 and land=7 (the unchanged baseline
  present before any placement law).
- **All arms insert the full budget:** 32 768 (GR4 hidden), 16 384 (JP44 hidden), 4 096 (x-ray). Forced
  counts: JP44 hidden mode 12/13 = 14/14 at both post settings; JP44MONC x-ray = 4/4; GR3CFQQK x-ray = 3/3;
  all GR4 sites = 0.

## Hidden-isobath measurements

All local `ref→rec` numbers are 25 m REF sampling to nearest RECON segment (n per view is in the
#223/#228 convention: FULL 13 382 / 18 410 / 10 586, CROP 322 / 2 313 / 819, LARGER 1 337 / 4 559 / 3 478
for GR4 h30 / GR4 h100 / JP44 h10). `forced` is `insertedForced`; `#151` is dangling / land.

### GR4APP12 hidden 30 m (32768 inserted, 150069 triangles)

**GR4APP12 hidden 30 m, post-loop height = 1**

| arm | forced | `recon_br` n / mean / p95 (m) | FULL u50 / max° / loops | CROP u50 / max° / loops | LARGE u50 / max° / loops | slivers<30 | #151 |
|---:|---:|---|---|---|---|---:|---|
| 0 | 0 | 21787 / 130.659 / 628.749 | 288 / 174.34° / 28 | 1 / 62.90° / 0 | 27 / 103.77° / 2 | 68826 | 0 / 0 |
| 11 | 0 | 21784 / 130.686 / 628.749 | 290 / 174.34° / 28 | 1 / 62.90° / 0 | 27 / 103.73° / 2 | 68827 | 0 / 0 |
| 12 | 0 | 21787 / 130.659 / 628.749 | 288 / 174.34° / 28 | 1 / 62.90° / 0 | 27 / 103.77° / 2 | 68826 | 0 / 0 |
| 13 | 0 | 21784 / 130.686 / 628.749 | 290 / 174.34° / 28 | 1 / 62.90° / 0 | 27 / 103.73° / 2 | 68827 | 0 / 0 |

**GR4APP12 hidden 30 m, post-loop height = 0**

| arm | forced | `recon_br` n / mean / p95 (m) | FULL u50 / max° / loops | CROP u50 / max° / loops | LARGE u50 / max° / loops | slivers<30 | #151 |
|---:|---:|---|---|---|---|---:|---|
| 0 | 0 | 21792 / 130.635 / 628.749 | 289 / 146.30° / 27 | 1 / 62.90° / 0 | 30 / 103.50° / 2 | 68826 | 0 / 0 |
| 11 | 0 | 21780 / 130.700 / 628.749 | 290 / 146.32° / 27 | 1 / 62.90° / 0 | 30 / 103.50° / 2 | 68827 | 0 / 0 |
| 12 | 0 | 21792 / 130.635 / 628.749 | 289 / 146.30° / 27 | 1 / 62.90° / 0 | 30 / 103.50° / 2 | 68826 | 0 / 0 |
| 13 | 0 | 21780 / 130.700 / 628.749 | 290 / 146.32° / 27 | 1 / 62.90° / 0 | 30 / 103.50° / 2 | 68827 | 0 / 0 |

**GR4APP12 hidden 30 m, post-loop height = 1**

| arm | FULL mean / p95 / max (m) | CROP mean / p95 / max (m) | LARGER mean / p95 / max (m) |
|---:|---|---|---|
| 0 | 22.145 / 69.589 / 274.342 | 15.698 / 34.274 / 132.506 | 16.435 / 46.072 / 93.948 |
| 11 | 22.113 / 69.689 / 274.342 | 15.698 / 34.274 / 132.506 | 16.435 / 46.072 / 93.948 |
| 12 | 22.145 / 69.589 / 274.342 | 15.698 / 34.274 / 132.506 | 16.435 / 46.072 / 93.948 |
| 13 | 22.113 / 69.689 / 274.342 | 15.698 / 34.274 / 132.506 | 16.435 / 46.072 / 93.948 |

**GR4APP12 hidden 30 m, post-loop height = 0**

| arm | FULL mean / p95 / max (m) | CROP mean / p95 / max (m) | LARGER mean / p95 / max (m) |
|---:|---|---|---|
| 0 | 22.569 / 72.042 / 286.378 | 15.698 / 34.274 / 132.506 | 16.433 / 46.072 / 93.948 |
| 11 | 22.540 / 71.933 / 286.378 | 15.698 / 34.274 / 132.506 | 16.433 / 46.072 / 93.948 |
| 12 | 22.569 / 72.042 / 286.378 | 15.698 / 34.274 / 132.506 | 16.433 / 46.072 / 93.948 |
| 13 | 22.540 / 71.933 / 286.378 | 15.698 / 34.274 / 132.506 | 16.433 / 46.072 / 93.948 |

Mode 13 equals mode 11 bit-identically (forced=0, probe/rawiso hashes equal) and mode 12 equals mode 0
bit-identically. Relative to mode 0, mode 13 is neutral-to-mixed: `recon_br` mean +0.027 m at both post
settings with p95 equal; full unexc50 290 vs 288 (+2); crop/larger unexc50 and loops unchanged; slivers
+1; local FULL mean slightly lower (22.113 vs 22.145 at post=1) and p95 +0.10 m, crop/larger local
unchanged.

### GR4APP12 hidden 100 m (32768 inserted, 147193 triangles)

**GR4APP12 hidden 100 m, post-loop height = 1**

| arm | forced | `recon_br` n / mean / p95 (m) | FULL u50 / max° / loops | CROP u50 / max° / loops | LARGE u50 / max° / loops | slivers<30 | #151 |
|---:|---:|---|---|---|---|---:|---|
| 0 | 0 | 10609 / 93.368 / 243.518 | 41 / 160.31° / 12 | 2 / 105.06° / 0 | 5 / 109.46° / 0 | 63402 | 0 / 0 |
| 11 | 0 | 10653 / 93.538 / 243.875 | 38 / 133.66° / 11 | 4 / 72.67° / 0 | 4 / 125.96° / 1 | 63426 | 0 / 0 |
| 12 | 0 | 10609 / 93.368 / 243.518 | 41 / 160.31° / 12 | 2 / 105.06° / 0 | 5 / 109.46° / 0 | 63402 | 0 / 0 |
| 13 | 0 | 10653 / 93.538 / 243.875 | 38 / 133.66° / 11 | 4 / 72.67° / 0 | 4 / 125.96° / 1 | 63426 | 0 / 0 |

**GR4APP12 hidden 100 m, post-loop height = 0**

| arm | forced | `recon_br` n / mean / p95 (m) | FULL u50 / max° / loops | CROP u50 / max° / loops | LARGE u50 / max° / loops | slivers<30 | #151 |
|---:|---:|---|---|---|---|---:|---|
| 0 | 0 | 10652 / 93.264 / 242.251 | 34 / 153.85° / 11 | 2 / 62.35° / 0 | 7 / 119.29° / 0 | 63402 | 0 / 0 |
| 11 | 0 | 10663 / 93.215 / 242.306 | 30 / 154.34° / 12 | 3 / 58.99° / 0 | 5 / 104.84° / 1 | 63426 | 0 / 0 |
| 12 | 0 | 10652 / 93.264 / 242.251 | 34 / 153.85° / 11 | 2 / 62.35° / 0 | 7 / 119.29° / 0 | 63402 | 0 / 0 |
| 13 | 0 | 10663 / 93.215 / 242.306 | 30 / 154.34° / 12 | 3 / 58.99° / 0 | 5 / 104.84° / 1 | 63426 | 0 / 0 |

**GR4APP12 hidden 100 m, post-loop height = 1**

| arm | FULL mean / p95 / max (m) | CROP mean / p95 / max (m) | LARGER mean / p95 / max (m) |
|---:|---|---|---|
| 0 | 104.876 / 277.254 / 594.540 | 83.294 / 219.072 / 311.286 | 94.404 / 231.017 / 371.464 |
| 11 | 104.823 / 276.820 / 594.672 | 83.085 / 216.931 / 311.354 | 94.088 / 228.912 / 371.409 |
| 12 | 104.876 / 277.254 / 594.540 | 83.294 / 219.072 / 311.286 | 94.404 / 231.017 / 371.464 |
| 13 | 104.823 / 276.820 / 594.672 | 83.085 / 216.931 / 311.354 | 94.088 / 228.912 / 371.409 |

**GR4APP12 hidden 100 m, post-loop height = 0**

| arm | FULL mean / p95 / max (m) | CROP mean / p95 / max (m) | LARGER mean / p95 / max (m) |
|---:|---|---|---|
| 0 | 99.835 / 269.808 / 523.764 | 75.725 / 204.083 / 285.454 | 88.397 / 225.454 / 359.894 |
| 11 | 100.254 / 270.083 / 523.786 | 77.212 / 201.742 / 286.926 | 89.290 / 224.331 / 360.008 |
| 12 | 99.835 / 269.808 / 523.764 | 75.725 / 204.083 / 285.454 | 88.397 / 225.454 / 359.894 |
| 13 | 100.254 / 270.083 / 523.786 | 77.212 / 201.742 / 286.926 | 89.290 / 224.331 / 360.008 |

Mode 13 equals mode 11 bit-identically; mode 12 equals mode 0 bit-identically (no forced plateaus on GR4).
Mode 13 therefore preserves mode-11's recovery on GR4 h100 exactly (`recon_br` mean/p95 10653 /
93.538 / 243.875 at post=1 vs mode 0 10609 / 93.368 / 243.518; post=0 93.215 vs 93.264), and its
trade-off remains: full unexc50 38 vs mode 0 41, full loops 11 vs 12, crop worst turn 72.67° vs
105.06°, larger unexc50 4 vs 5 and local crop/larger means lower, while crop unexc50 is 4 vs 2, larger
loops 1 vs 0, and `recon_br` mean is +0.170 m (post=1) / −0.049 m (post=0), slivers +24.

### JP44MONC hidden 10 m (16384 inserted, 61641 triangles)

**JP44MONC hidden 10 m, post-loop height = 1**

| arm | forced | `recon_br` n / mean / p95 (m) | FULL u50 / max° / loops | CROP u50 / max° / loops | LARGE u50 / max° / loops | slivers<30 | #151 |
|---:|---:|---|---|---|---|---:|---|
| 0 | 0 | 3901 / 128.328 / 469.087 | 96 / 160.69° / 19 | 1 / 50.09° / 0 | 37 / 142.16° / 9 | 22265 | 0 / 7 |
| 11 | 0 | 3907 / 128.156 / 469.087 | 94 / 160.69° / 19 | 1 / 50.13° / 0 | 37 / 142.16° / 9 | 22299 | 0 / 7 |
| 12 | 14 | 3908 / 128.155 / 469.087 | 95 / 160.69° / 19 | 0 / 0.00° / 0 | 39 / 142.16° / 9 | 22280 | 0 / 7 |
| 13 | 14 | 3914 / 127.985 / 469.087 | 96 / 160.69° / 19 | 0 / 0.00° / 0 | 39 / 142.16° / 9 | 22323 | 0 / 7 |

**JP44MONC hidden 10 m, post-loop height = 0**

| arm | forced | `recon_br` n / mean / p95 (m) | FULL u50 / max° / loops | CROP u50 / max° / loops | LARGE u50 / max° / loops | slivers<30 | #151 |
|---:|---:|---|---|---|---|---:|---|
| 0 | 0 | 3953 / 144.375 / 520.758 | 106 / 160.69° / 20 | 1 / 76.54° / 0 | 39 / 142.16° / 9 | 22265 | 0 / 7 |
| 11 | 0 | 3955 / 144.307 / 520.758 | 104 / 160.69° / 20 | 1 / 76.54° / 0 | 39 / 142.16° / 9 | 22299 | 0 / 7 |
| 12 | 14 | 3961 / 144.221 / 519.584 | 96 / 160.69° / 20 | 0 / 0.00° / 0 | 40 / 145.81° / 9 | 22280 | 0 / 7 |
| 13 | 14 | 3963 / 144.153 / 519.584 | 101 / 160.69° / 20 | 0 / 0.00° / 0 | 40 / 145.81° / 9 | 22323 | 0 / 7 |

**JP44MONC hidden 10 m, post-loop height = 1**

| arm | FULL mean / p95 / max (m) | CROP mean / p95 / max (m) | LARGER mean / p95 / max (m) |
|---:|---|---|---|
| 0 | 117.595 / 363.786 / 807.780 | 204.905 / 416.908 / 497.541 | 172.319 / 416.484 / 1899.316 |
| 11 | 117.612 / 363.786 / 807.780 | 204.907 / 416.908 / 497.488 | 172.317 / 416.484 / 1899.316 |
| 12 | 117.629 / 367.660 / 807.780 | 205.502 / 426.605 / 495.040 | 172.391 / 425.029 / 1899.316 |
| 13 | 117.647 / 367.660 / 807.780 | 205.500 / 426.605 / 495.002 | 172.390 / 425.029 / 1899.316 |

**JP44MONC hidden 10 m, post-loop height = 0**

| arm | FULL mean / p95 / max (m) | CROP mean / p95 / max (m) | LARGER mean / p95 / max (m) |
|---:|---|---|---|
| 0 | 117.063 / 363.301 / 807.780 | 201.472 / 416.993 / 513.315 | 171.731 / 416.738 / 1899.316 |
| 11 | 117.076 / 363.301 / 807.780 | 201.472 / 416.993 / 513.315 | 171.731 / 416.738 / 1899.316 |
| 12 | 117.079 / 367.780 / 807.780 | 202.829 / 426.670 / 511.570 | 171.750 / 425.376 / 1899.316 |
| 13 | 117.093 / 367.777 / 807.780 | 202.829 / 426.670 / 511.570 | 171.750 / 425.376 / 1899.316 |

True geometric level-10 corner at the check sounding `(11136.15,11839.27)` (CHK), W9
`(9022.60,10067.20)` and plateau sounding `(10138.24,14785.27)` (PL):

| post | arm | true CHK° | true W9° | true PL° |
|---:|---:|---:|---:|---:|
| 1 | 0 | 66.05 | 80.43 | 0.00 |
| 1 | 11 | 66.05 | 80.43 | 0.00 |
| 1 | 12 | 23.25 | 39.10 | 0.00 |
| 1 | 13 | 23.22 | 39.10 | 0.00 |
| 0 | 0 | 74.68 | 80.43 | 0.00 |
| 0 | 11 | 74.68 | 80.43 | 0.00 |
| 0 | 12 | 47.73 | 39.78 | 0.00 |
| 0 | 13 | 47.73 | 39.78 | 0.00 |

Mode 13 preserves mode 12's check corner exactly at post=0 (**47.73° CHK / 39.78° W9 / 0.00° PL**), and
at post=1 improves it slightly over mode 12 (**23.22° vs 23.25° CHK**, 39.10° both W9). Mode 11 alone
does not fix the corner (74.68°/66.05° CHK). Crop `unexc50 / maxUnexc10 / loops` is 0 / 0.00° / 0 for
modes 12 and 13 at both post settings, versus 1 / 76.54° (post=0) and 1 / 50.13° (post=1) for mode 11
and 1 / 76.54°, 1 / 50.09° for mode 0. Official CLI gate:

| arm | post | RECON segs | maxTurn10 | spikes50 | unexc50 | maxUnexc10 | gate |
|---|---:|---:|---:|---:|---:|---:|---|
| 12 | 1 | 18 | 37.72° | 0 | 0 | 0.00 | PASS |
| 13 | 1 | 18 | 37.68° | 0 | 0 | 0.00 | PASS |
| 12 | 0 | 18 | 42.05° | 0 | 0 | 0.00 | PASS |
| 13 | 0 | 18 | 42.05° | 0 | 0 | 0.00 | PASS |

Both post settings pass; mode 13 keeps mode 12's PASS and matches its worst-turn value at post=0,
improving it slightly at post=1. Interaction on JP44 hidden: mode 13 keeps forced=14. Versus mode 12,
mode 13's `recon_br` mean improves by 0.068 m (post=0: 144.153 vs 144.221, p95 equal) and 0.170 m
(post=1: 127.985 vs 128.155, p95 equal); full unexc50 is +5 (101 vs 96) at post=0 and +1 (96 vs 95) at
post=1; loops equal (20/20 post=0, 19/19 post=1); larger unchanged; crop/larger local distances equal;
local FULL mean is +0.014 m (post=0) and +0.018 m (post=1); slivers are 22323 vs 22280 (+43). Versus
mode 0, full unexc50 is still better at post=0 (101 vs 106) and equal at post=1 (96 vs 96), loops equal,
and `recon_br` mean is −0.222 m (post=0) and −0.343 m (post=1). No new >50° corner or loop appears.

## Product x-ray measurements

`unexcused`, `max unexc turn`, loops/unsupported/level_mark/degenerate segments are from the official
`leadline densify` + `iso_quality --iso` command. `forced` and `slivers<30` are from the same lab
surface. #151 is `dangling / land` on the adaptive slices (0 / 0 everywhere).

### Post-loop height = 1

| chart | arm | forced | segs | unexcused | max unexc turn | loops | unsupported | level_mark | deg segs | slivers<30 | #151 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| JP44MONC | 0 | 0 | 24184 | 1460 | 170.8° | 170 | 22 | 20 | 762 | 29070 | 0 / 0 |
| JP44MONC | 11 | 0 | 24192 | 1433 | 170.8° | 170 | 22 | 20 | 760 | 29065 | 0 / 0 |
| JP44MONC | 12 | 4 | 24185 | 1454 | 170.8° | 170 | 22 | 20 | 763 | 29076 | 0 / 0 |
| JP44MONC | 13 | 4 | 24193 | 1430 | 170.8° | 170 | 22 | 20 | 761 | 29071 | 0 / 0 |
| GR3CFQQK | 0 | 0 | 583358 | 10744 | 170.7° | 1033 | 39 | 3 | 3072 | 112712 | 0 / 0 |
| GR3CFQQK | 11 | 0 | 583346 | 10747 | 170.7° | 1033 | 39 | 3 | 3074 | 112719 | 0 / 0 |
| GR3CFQQK | 12 | 3 | 583335 | 10736 | 170.7° | 1033 | 39 | 3 | 3072 | 112720 | 0 / 0 |
| GR3CFQQK | 13 | 3 | 583346 | 10747 | 170.7° | 1033 | 39 | 3 | 3074 | 112726 | 0 / 0 |
| GR4APP12 | 0 | 0 | 360088 | 9492 | 173.4° | 774 | 2 | 2 | 857 | 72311 | 0 / 0 |
| GR4APP12 | 11 | 0 | 360088 | 9492 | 173.4° | 774 | 2 | 2 | 857 | 72311 | 0 / 0 |
| GR4APP12 | 12 | 0 | 360088 | 9492 | 173.4° | 774 | 2 | 2 | 857 | 72311 | 0 / 0 |
| GR4APP12 | 13 | 0 | 360088 | 9492 | 173.4° | 774 | 2 | 2 | 857 | 72311 | 0 / 0 |

### Post-loop height = 0

| chart | arm | forced | segs | unexcused | max unexc turn | loops | unsupported | level_mark | deg segs | slivers<30 | #151 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| JP44MONC | 0 | 0 | 24607 | 1477 | 175.7° | 177 | 28 | 19 | 791 | 29070 | 0 / 0 |
| JP44MONC | 11 | 0 | 24617 | 1471 | 175.7° | 177 | 28 | 19 | 791 | 29065 | 0 / 0 |
| JP44MONC | 12 | 4 | 24608 | 1470 | 175.7° | 177 | 28 | 19 | 792 | 29076 | 0 / 0 |
| JP44MONC | 13 | 4 | 24618 | 1465 | 175.7° | 177 | 28 | 19 | 792 | 29071 | 0 / 0 |
| GR3CFQQK | 0 | 0 | 584260 | 10817 | 167.7° | 1034 | 47 | 3 | 3102 | 112712 | 0 / 0 |
| GR3CFQQK | 11 | 0 | 584258 | 10770 | 167.7° | 1034 | 47 | 3 | 3103 | 112719 | 0 / 0 |
| GR3CFQQK | 12 | 3 | 584237 | 10812 | 167.7° | 1034 | 47 | 3 | 3102 | 112720 | 0 / 0 |
| GR3CFQQK | 13 | 3 | 584258 | 10770 | 167.7° | 1034 | 47 | 3 | 3103 | 112726 | 0 / 0 |
| GR4APP12 | 0 | 0 | 360088 | 9498 | 173.4° | 774 | 2 | 2 | 857 | 72311 | 0 / 0 |
| GR4APP12 | 11 | 0 | 360088 | 9498 | 173.4° | 774 | 2 | 2 | 857 | 72311 | 0 / 0 |
| GR4APP12 | 12 | 0 | 360088 | 9498 | 173.4° | 774 | 2 | 2 | 857 | 72311 | 0 / 0 |
| GR4APP12 | 13 | 0 | 360088 | 9498 | 173.4° | 774 | 2 | 2 | 857 | 72311 | 0 / 0 |

Against the #231 collinear-vertex chord noise floor (−55 … +75 unexcused product breaks per chart):
mode 13 is JP44MONC **−30** (post=1; best arm, mode 11 −27, mode 12 −6) and **−12** (post=0; best arm,
mode 12 −7, mode 11 −6); GR3CFQQK **+3** (post=1; mode 12 −8, mode 11 +3) and **−47** (post=0; mode 12
−5, mode 11 −47); GR4APP12 **0** at both (all four arms byte-identical). Loops, unsupported, level_mark
and max unexcused turn are unchanged by mode 13 on all three charts at both settings; degenerate
segments change by at most 3 vs mode 0. Slivers are +1 / +14 / 0 on JP44 / GR3 / GR4 at post=1 and post=0.

## Surface probes and raw unrounded iso-segment diffs

Probes are the fixed 100×100 world grid (9 579 / 9 592 / 9 660 finite probes on GR4 h100 / GR4 h30 /
JP44 hidden; 9 697 / 8 760 / 9 592 on JP44MONC / GR3CFQQK / GR4APP12 x-rays). Raw iso is the exact
unrounded `contourLevel` segment multiset; worst is the maximum sampled distance to the other set in
either direction (unmatched far segments dominate the large maxima, as in prior reports). Pairs absent
from a table are byte-identical (e.g. GR4 hidden 11↔13 and 0↔12; all GR4APP12 x-ray pairs).

### Post-loop height = 1

| site | pair | probe mean / p50 / p95 / max (m) | probes >1e-6 | raw common / total | worst raw iso N0→N / N→N0 (m) |
|---|---|---|---:|---|---|
| gr4_h30 | 0→11 | 0.075316 / 0.000215 / 0.140437 / 39.6253 | 6380 | 8795 / 11119–11115 | 37.593 / 37.813 |
| gr4_h30 | 0→13 | 0.075316 / 0.000215 / 0.140437 / 39.6253 | 6380 | 8795 / 11119–11115 | 37.593 / 37.813 |
| gr4_h30 | 12→13 | 0.075316 / 0.000215 / 0.140437 / 39.6253 | 6380 | 8795 / 11119–11115 | 37.593 / 37.813 |
| gr4_h100 | 0→11 | 0.073536 / 0.001273 / 0.190428 / 31.2136 | 6444 | 76 / 4388–4408 | 288.089 / 272.199 |
| gr4_h100 | 0→13 | 0.073536 / 0.001273 / 0.190428 / 31.2136 | 6444 | 76 / 4388–4408 | 288.089 / 272.199 |
| gr4_h100 | 12→13 | 0.073536 / 0.001273 / 0.190428 / 31.2136 | 6444 | 76 / 4388–4408 | 288.089 / 272.199 |
| jp44_h10 | 0→11 | 0.000884 / 0.000009 / 0.002007 / 0.4411 | 5565 | 503 / 932–933 | 20.475 / 22.801 |
| jp44_h10 | 0→12 | 0.000336 / 0.000004 / 0.000310 / 0.5258 | 5354 | 498 / 932–937 | 24.939 / 46.491 |
| jp44_h10 | 0→13 | 0.001115 / 0.000002 / 0.003028 / 0.5260 | 5159 | 496 / 932–938 | 24.939 / 46.491 |
| jp44_h10 | 11→13 | 0.000349 / 0.000005 / 0.000446 / 0.5258 | 5451 | 499 / 933–938 | 24.939 / 46.491 |
| jp44_h10 | 12→13 | 0.000859 / 0.000008 / 0.001999 / 0.4408 | 5537 | 500 / 937–938 | 20.466 / 22.793 |
| JP44MONC | 0→11 | 0.000099 / 0.000000 / 0.000043 / 0.1007 | 1105 | 19370 / 24184–24192 | 39.499 / 33.595 |
| JP44MONC | 0→12 | 0.000053 / 0.000000 / 0.000021 / 0.1306 | 1027 | 19365 / 24184–24185 | 122.789 / 93.956 |
| JP44MONC | 0→13 | 0.000145 / 0.000000 / 0.000042 / 0.1306 | 1118 | 19363 / 24184–24193 | 122.789 / 93.956 |
| JP44MONC | 11→13 | 0.000048 / 0.000000 / 0.000000 / 0.1306 | 424 | 23556 / 24192–24193 | 122.789 / 93.956 |
| JP44MONC | 12→13 | 0.000095 / 0.000000 / 0.000012 / 0.1007 | 666 | 20571 / 24185–24193 | 39.545 / 33.600 |
| GR3CFQQK | 0→11 | 0.001318 / 0.000000 / 0.000014 / 2.7113 | 599 | 550236 / 583358–583346 | 79.057 / 96.968 |
| GR3CFQQK | 0→12 | 0.000039 / 0.000000 / 0.000001 / 0.0936 | 461 | 550266 / 583358–583335 | 79.057 / 18.944 |
| GR3CFQQK | 0→13 | 0.001355 / 0.000000 / 0.000028 / 2.7128 | 632 | 550236 / 583358–583346 | 79.057 / 96.970 |
| GR3CFQQK | 11→13 | 0.000039 / 0.000000 / 0.000004 / 0.0636 | 539 | 550253 / 583346–583346 | 0.147 / 0.151 |
| GR3CFQQK | 12→13 | 0.001319 / 0.000000 / 0.000029 / 2.7133 | 636 | 550236 / 583335–583346 | 56.459 / 96.971 |

### Post-loop height = 0

| site | pair | probe mean / p50 / p95 / max (m) | probes >1e-6 | raw common / total | worst raw iso N0→N / N→N0 (m) |
|---|---|---|---:|---|---|
| gr4_h30 | 0→11 | 0.048270 / 0.000144 / 0.157517 / 29.3516 | 6254 | 8885 / 11104–11101 | 38.420 / 38.677 |
| gr4_h30 | 0→13 | 0.048270 / 0.000144 / 0.157517 / 29.3516 | 6254 | 8885 / 11104–11101 | 38.420 / 38.677 |
| gr4_h30 | 12→13 | 0.048270 / 0.000144 / 0.157517 / 29.3516 | 6254 | 8885 / 11104–11101 | 38.420 / 38.677 |
| gr4_h100 | 0→11 | 0.096447 / 0.000139 / 0.298993 / 42.9844 | 6257 | 76 / 4429–4458 | 110.670 / 262.152 |
| gr4_h100 | 0→13 | 0.096447 / 0.000139 / 0.298993 / 42.9844 | 6257 | 76 / 4429–4458 | 110.670 / 262.152 |
| gr4_h100 | 12→13 | 0.096447 / 0.000139 / 0.298993 / 42.9844 | 6257 | 76 / 4429–4458 | 110.670 / 262.152 |
| jp44_h10 | 0→11 | 0.000833 / 0.000000 / 0.002316 / 0.4487 | 3625 | 514 / 945–944 | 28.023 / 29.156 |
| jp44_h10 | 0→12 | 0.000280 / 0.000000 / 0.000053 / 0.3918 | 944 | 613 / 945–950 | 25.370 / 45.876 |
| jp44_h10 | 0→13 | 0.001101 / 0.000000 / 0.003534 / 0.4487 | 4072 | 503 / 945–949 | 28.023 / 45.876 |
| jp44_h10 | 11→13 | 0.000276 / 0.000000 / 0.000049 / 0.3918 | 899 | 621 / 944–949 | 25.370 / 45.876 |
| jp44_h10 | 12→13 | 0.000828 / 0.000000 / 0.002314 / 0.4487 | 3646 | 519 / 950–949 | 28.023 / 29.156 |
| JP44MONC | 0→11 | 0.000205 / 0.000000 / 0.000081 / 0.1561 | 752 | 21061 / 24607–24617 | 48.464 / 54.333 |
| JP44MONC | 0→12 | 0.000054 / 0.000000 / 0.000000 / 0.1306 | 32 | 24501 / 24607–24608 | 122.790 / 93.956 |
| JP44MONC | 0→13 | 0.000803 / 0.000000 / 0.001789 / 0.1561 | 769 | 21023 / 24607–24618 | 122.790 / 93.956 |
| JP44MONC | 11→13 | 0.000599 / 0.000000 / 0.000000 / 0.1306 | 440 | 24477 / 24617–24618 | 122.790 / 93.956 |
| JP44MONC | 12→13 | 0.000749 / 0.000000 / 0.001426 / 0.1561 | 753 | 21062 / 24608–24618 | 54.675 / 54.333 |
| GR3CFQQK | 0→11 | 0.002382 / 0.000000 / 0.000000 / 2.3220 | 280 | 567347 / 584260–584258 | 75.121 / 91.256 |
| GR3CFQQK | 0→12 | 0.000080 / 0.000000 / 0.000000 / 0.1903 | 11 | 583885 / 584260–584237 | 75.121 / 17.746 |
| GR3CFQQK | 0→13 | 0.002490 / 0.000000 / 0.000000 / 2.3220 | 290 | 567347 / 584260–584258 | 75.121 / 91.256 |
| GR3CFQQK | 11→13 | 0.000108 / 0.000000 / 0.000000 / 0.1854 | 13 | 584154 / 584258–584258 | 0.836 / 0.908 |
| GR3CFQQK | 12→13 | 0.002410 / 0.000000 / 0.000000 / 2.3220 | 279 | 567699 / 584237–584258 | 51.538 / 91.256 |

Mechanism check from the probe columns: on JP44 hidden post=1, 12→13 probe mean is 0.000859 m ≈ 0→11
0.000884 m, and 11→13 is 0.000349 m ≈ 0→12 0.000336 m; on JP44MONC x-ray post=1, 12→13 is 0.000095 m ≈
0→11 0.000099 m and 11→13 is 0.000048 m ≈ 0→12 0.000053 m. The combined arm behaves as the sum of the two
component surface changes with no positive synergy and only small local mesh interaction at the forced
JP44 sites (notably slivers +43 vs mode 12 and full unexc50 +5 at post=0).

## Worst sites

- **JP44 hidden check corner** `(11136.15,11839.27)`: true turn 74.68° / 66.05° (mode 0, post 0/1),
  47.73° / 23.22° (mode 13, post 0/1); W9 `(9022.60,10067.20)` 80.43° → 39.78° / 39.10°; PL
  `(10138.24,14785.27)` 0°. CLI worst crop turn10 42.05° (post=0, matches mode 12) and 37.68° (post=1,
  mode 12 37.72°).
- **GR4 h30 worst turns** (post=1): full 174.34° at `(17554.5,17452.8)` unchanged all arms; crop 62.90° at
  `(29177.6,36008.6)` unchanged; larger 103.73° at `(31126.2,33547.9)` (mode 0 103.77° at same).
- **GR4 h100 worst turns** (post=1): mode 13 full 133.66° at `(26133.9,36218.9)` vs mode 0/12 160.31° at
  `(16169.7,9044.3)`; crop 72.67° at `(28747.1,35856.7)` vs mode 0/12 105.06° at `(27580.6,34788.4)`;
  larger 125.96° at `(26133.8,36220.4)` with one loop vs mode 0/12 109.46° at `(26134.2,36221.7)` with
  zero loops. (Post=0: full 154.34° at `(10990.2,23599.1)`, crop 58.99° at `(27588.1,34839.8)`, larger
  104.84° at `(26136.3,36220.3)`.)
- **JP44 hidden full/larger** (post=1, mode 13): full 160.69° at `(1645.7,4789.9)` (baseline site);
  larger 142.16° at `(4156.3,6159.6)` (baseline site); crop has no unexcused turn. Post=0 larger
  145.81° at `(9592.6,17191.5)` (same as mode 12; baseline 142.16° at `(4156.3,6159.6)`).
- **Product x-ray worst unexcused sites** (mode 13, post=1): JP44MONC 170.8° at `(1622.7,14305.2)`;
  GR3CFQQK 170.7° at `(72973.3,32410.2)`; GR4APP12 173.4° at `(14630.1,28916.6)` — unchanged baseline
  sites.

## Verdict and next step

**The combined law works, but it should not be the #228 proposed law; drop the near-source shape
placement component (mode 11) and keep the #232 forced plateau poll (mode 12).**

Mechanism with numbers:

1. **Both headline fixes survive.** On GR4 hidden sites `forced == 0`, so mode 13 is byte-identical to
   mode 11: it keeps the mode-11 GR4 h100 recovery (`recon_br` mean/p95 93.538 / 243.875 m vs mode 11
   identical and mode 0 93.368 / 243.518 m at post=1) and GR4 h30 neutrality (BR 130.686 vs 130.659 m,
   p95 equal). On JP44 hidden mode 13 has forced=14 and keeps the check-corner PASS: true CHK/W9
   47.73° / 39.78° and CLI maxTurn10 42.05° at post=0 (identical to mode 12), and 23.22° / 39.10° with
   CLI maxTurn10 37.68° at post=1 (mode 12 23.25° / 39.10° / 37.72°). #151 stays 0/0 on x-rays and GR4;
   JP44 keeps baseline land=7, dangling=0.
2. **The components add, they do not compound.** Probe changes are almost exactly additive (JP44 hidden
   post=1: 12→13 mean 0.000859 m ≈ 0→11 0.000884 m; 11→13 0.000349 m ≈ 0→12 0.000336 m), and GR3
   x-ray mode 13 equals mode 11 on unexcused breaks (+3 at post=1, −47 at post=0), losing mode 12's −8 /
   −5. On JP44 hidden mode 13 gives up 5 full-`unexc50` breaks at post=0 and adds 43 slivers over mode 12
   (22323 vs 22280; mode 11 22299), with only a 0.068–0.170 m `recon_br` mean gain and equal p95.
3. **Mode 12 alone is the cleaner proposal.** Mode 12 is bit-identical to mode 0 everywhere no forced
   plateau triggers (all GR4 hidden sites and GR4APP12 x-ray), preserves the JP44 check-corner fix and
   CLI PASS with or without post-loop height, and has fewer JP44 hidden slivers and lower full
   `unexc50` than mode 13. Mode 11 adds a residual GR4 h100 cost (crop `unexc50` 4 vs 2, `recon_br` mean
   +0.170 m / p95 +0.357 m at post=1, larger-box loop 1 vs 0) and no consistent product-xray gain inside
   the #231 noise floor (JP44MONC −30 vs −6 at post=1 but GR3 +3 vs −8; GR4 0). Mode 13's JP44MONC
   x-ray improvement and JP44 `recon_br` mean gain are too small to justify carrying the second
   mesh-changing criterion.

**Next step.** No default change and no promotion of mode 13. Keep mode 13 opt-in as the combined control
and take mode 12 (forced plateau poll only) to a blind hold-out against mode 0. If a placement law between
source data is still wanted (#228), develop it against the remaining GR4 h100 crop `unexc50` / `recon_br`
gap rather than stacking it on the plateau trigger.
