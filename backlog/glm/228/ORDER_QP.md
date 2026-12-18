# ORDER_QP — #228 order dependence of the local QP heights and post-loop stabilization

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `7a09bbc`; product default stays `--sched-placement-law 0` and the new
> `--sched-post-loop-height` field defaults off; modes 0–9 are unchanged.
> Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs, logs and temporary lab sources are under `/tmp/opencode/order/` (not committed).

## Commands

Build:

```
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
```

Product x-ray (4096 inserted; `N = 0, 9`, `--sched-post-loop-height` absent/present):

```
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law N [--sched-post-loop-height]
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

GR4 hidden 100 m (30 m changes only `--holdout` and `--plot-center`; 32768 inserted):

```
build/release/crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart \
  --holdout 100 --sample-step 25 --densify-max-depth 0 --variant canonical --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --plot-center 30807.4357 36365.4212 --holdout-plot plot --holdout-records rec \
  --sched-placement-law N [--sched-post-loop-height]
```

JP44 hidden 10 m (16384 inserted, need-gain 10):

```
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot \
  --holdout-records rec --sched-placement-law N [--sched-post-loop-height]
```

Full instrument (crop + larger box + full plot, `recon_br`, surface probes, raw unrounded
`contourLevel` segments, slivers<30, #151 invariants) used the temporary `mech_order` built from
`/tmp/opencode/order/mech_order.cpp` (copy of `mech_lab_new.cpp` with the post-loop flag argument):

```
c++ -std=c++20 -O3 -DNDEBUG -Isrc /tmp/opencode/order/mech_order.cpp \
  build/release/libleadline_lab.a build/release/libleadline_product.a -o /tmp/opencode/order/mech_order
/tmp/opencode/order/mech_order hidden <gr4_h30|gr4_h100|jp44_h10> N post prefix
/tmp/opencode/order/mech_order xray <JP44MONC|GR3CFQQK|GR4APP12> N post prefix
/tmp/opencode/order/mech_order compare prefixA prefixB
```

Order controls rebuilt the final vertex/constraint set, reset free depths, ran forward/reverse local
QP sweeps, repeated sweeps and global solves with the temporary `/tmp/opencode/order/order_lab.cpp`.

## 1. Order and accumulation controls

### 1.1 Rebuild and control variants

For each site and arm the final `CanonicalSurface` vertices/constraints were replayed into a fresh
`LiveCdt` in the original insertion order. The rebuilt triangle set was identical to the run
(GR4 h100 `147 193/147 193`, JP44 h10 `61 641/61 641`). Brackets and proposal heights came from the
inserted audit rows; `baseP1` is the original chart TIN P1 at the same vertices.

Variants on that fixed final mesh:

- `accumulated`: the scheduler's in-loop local QP heights.
- `proposal`: reset to the insertion proposal heights, no relaxation.
- `baseP1`: reset to the original chart TIN P1 at the final vertices.
- `qp_1_fwd` / `qp_1_rev`: reset to `proposal`, one full local QP sweep over all free vertices in
  forward/reverse vertex order (same warmed chart context); `qp_2_*`, `qp_4_*` repeat the sweep.
- `tension_ref_prop`: one global tensioned-spline solve from proposal heights (default tension params).
- `product_globalqp`: the new `--sched-post-loop-height` arm (Section 2).

### 1.2 Height differences on the same final mesh (free vertices only)

GR4 hidden 100 m (`n = 32 768` free vertices):

| pair | mean (m) | p50 | p95 | max | >1 m |
|---|---:|---:|---:|---:|---:|
| L0 accumulated vs proposal | 3.252 | 1.447 | 12.007 | 156.715 | 19 613 |
| L0 accumulated vs baseP1 | 10.890 | 6.005 | 37.328 | 262.396 | 28 296 |
| L0 accumulated vs qp_1_fwd | 1.846 | 0.894 | 6.788 | 46.353 | 15 485 |
| L0 accumulated vs qp_1_rev | 1.936 | 0.930 | 6.982 | 102.930 | 15 780 |
| L0 qp_1_fwd vs qp_1_rev | 0.404 | 0.082 | 1.301 | 133.036 | 2 145 |
| L0 qp_1_fwd vs qp_2_fwd | 0.043 | 0.0003 | 0.209 | 3.402 | 180 |
| L0 qp_1_rev vs qp_4_fwd | 0.192 | 0.0003 | 0.622 | 133.868 | 2 311 |
| L0 accumulated vs product_globalqp | 1.949 | 0.593 | 7.902 | 133.136 | 12 216 |
| L9 qp_1_fwd vs qp_1_rev | 0.415 | 0.083 | 1.317 | 133.026 | 2 146 |
| L9 accumulated vs product_globalqp | 2.135 | 0.581 | 8.172 | 145.206 | 12 191 |

JP44 hidden 10 m (`n = 16 384` free vertices):

| pair | mean (m) | p50 | p95 | max | >1 m |
|---|---:|---:|---:|---:|---:|
| L0 accumulated vs proposal | 0.129 | 0.048 | 0.567 | 5.100 | 166 |
| L0 accumulated vs baseP1 | 0.265 | 0.123 | 1.070 | 5.100 | 935 |
| L0 accumulated vs qp_1_fwd | 0.043 | 0.006 | 0.227 | 0.997 | 0 |
| L0 accumulated vs qp_1_rev | 0.045 | 0.007 | 0.245 | 3.593 | 9 |
| L0 qp_1_fwd vs qp_1_rev | 0.013 | 0.002 | 0.056 | 4.019 | 8 |
| L0 qp_1_fwd vs qp_2_fwd | 0.004 | 0.000 | 0.023 | 0.241 | 0 |
| L0 qp_1_rev vs qp_4_fwd | 0.009 | 0.000 | 0.039 | 4.019 | 8 |
| L0 accumulated vs product_globalqp | 0.051 | 0.010 | 0.215 | 3.815 | 72 |
| L9 qp_1_fwd vs qp_1_rev | 0.012 | 0.002 | 0.052 | 3.079 | 8 |
| L9 accumulated vs product_globalqp | 0.051 | 0.010 | 0.212 | 3.811 | 72 |

The local QP is **not** insensitive to order on the same final mesh. Forward and reverse one-sweep
fixed points differ by 0.40 m mean / 1.30 m p95 / up to 133 m on GR4 h100 and 0.013 m mean / 0.056 m
p95 / up to 4.0 m on JP44 h10; repeated sweeps converge to the order-specific fixed point (by 2–4
sweeps the change is only 0.02–0.04 m mean) rather than to a common one. The cause is structural:
each local QP solves a ball with halo Dirichlet values fixed and local submesh cotan/mass weights,
so overlapping balls impose slightly inconsistent energies and the overlap order selects the fixed
point. The global tension solve is order-independent but uses a different operator.

### 1.3 Hidden control metrics (lab replica `BR`, fixed reach)

`BR` here is the fixed-reach lab replica used in `ho_exp`; the official bench `recon_br` is in
Section 3. `LOC` is 25 m REF→RECON nearest distance.

GR4 h100 mode 0:

| variant | FULL u50 / max° / loops | CROP u50 / max° | LARGE u50 | BR mean / p95 (m) | LOC full mean / p95 | LOC crop mean / p95 |
|---|---|---|---:|---|---|---|
| accumulated | 34 / 153.85 / 11 | 2 / 62.35 | 7 | 94.35 / 243.44 | 99.84 / 269.81 | 75.73 / 204.08 |
| proposal | 186 / 167.11 / 26 | 5 / 65.80 | 11 | 93.21 / 240.21 | 107.11 / 273.19 | 94.75 / 234.78 |
| baseP1 | 63 / 172.02 / 10 | 8 / 109.10 | 12 | 141.56 / 358.92 | 146.06 / 368.26 | 172.20 / 526.15 |
| qp_1_fwd | 39 / 152.77 / 12 | 3 / 60.72 | 10 | 96.23 / 245.80 | 98.83 / 265.62 | 76.80 / 202.40 |
| qp_1_rev | 33 / 157.87 / 13 | 4 / 66.30 | 9 | 95.59 / 243.89 | 97.83 / 266.99 | 74.12 / 196.48 |
| qp_4_rev | 35 / 157.87 / 13 | 4 / 66.33 | 9 | 95.58 / 243.89 | 97.75 / 265.93 | 74.12 / 196.48 |
| tension_ref_prop | 57 / 179.99 / 14 | 2 / 60.01 | 4 | 113.31 / 417.87 | 106.93 / 286.10 | 85.15 / 213.19 |
| product_globalqp | 41 / 160.31 / 12 | 2 / 105.06 | 5 | 93.48 / 245.84 | 104.88 / 277.25 | 83.29 / 219.07 |

GR4 h100 mode 9:

| variant | FULL u50 / max° / loops | CROP u50 / max° | LARGE u50 | BR mean / p95 (m) | LOC full mean / p95 | LOC crop mean / p95 |
|---|---|---|---:|---|---|---|
| accumulated | 34 / 168.76 / 11 | 5 / 70.39 | 8 | 94.27 / 244.93 | 100.45 / 269.91 | 76.91 / 196.08 |
| proposal | 212 / 167.10 / 27 | 8 / 84.65 | 13 | 92.91 / 240.36 | 107.26 / 274.16 | 94.65 / 233.94 |
| baseP1 | 59 / 161.68 / 10 | 6 / 108.05 | 13 | 141.67 / 358.92 | 146.07 / 368.26 | 172.18 / 522.35 |
| qp_1_fwd | 36 / 168.57 / 12 | 4 / 71.32 | 8 | 96.46 / 245.59 | 99.51 / 265.79 | 78.27 / 197.61 |
| qp_1_rev | 40 / 158.11 / 11 | 2 / 61.53 | 3 | 95.17 / 241.61 | 98.16 / 266.61 | 74.24 / 194.88 |
| qp_4_rev | 39 / 158.11 / 11 | 2 / 61.52 | 3 | 95.17 / 241.63 | 98.08 / 265.51 | 74.24 / 194.88 |
| tension_ref_prop | 53 / 180.00 / 13 | 3 / 65.99 | 7 | 114.41 / 422.54 | 106.70 / 286.94 | 84.90 / 209.59 |
| product_globalqp | 37 / 135.69 / 11 | 3 / 79.64 | 6 | 95.84 / 248.85 | 105.12 / 277.73 | 83.21 / 217.64 |

JP44 h10 mode 0:

| variant | FULL u50 / max° / loops | CROP u50 / max° | LARGE u50 | BR mean / p95 (m) | LOC full mean / p95 | LOC crop mean / p95 |
|---|---|---|---:|---|---|---|
| accumulated | 106 / 160.69 / 20 | 1 / 76.54 | 39 | 147.80 / 520.54 | 117.06 / 363.30 | 201.47 / 416.99 |
| proposal | 98 / 160.69 / 20 | 1 / 64.95 | 42 | 133.51 / 475.30 | 123.21 / 384.72 | 281.04 / 874.78 |
| baseP1 | 102 / 168.52 / 20 | 1 / 64.95 | 41 | 134.47 / 476.78 | 124.30 / 384.72 | 281.04 / 874.78 |
| qp_1_fwd | 97 / 160.69 / 20 | 1 / 76.71 | 38 | 144.19 / 514.11 | 116.96 / 363.23 | 201.46 / 416.99 |
| qp_1_rev | 99 / 160.69 / 21 | 2 / 78.29 | 40 | 144.37 / 516.18 | 116.50 / 365.77 | 201.18 / 416.99 |
| qp_4_rev | 99 / 160.69 / 21 | 2 / 78.29 | 40 | 144.37 / 516.18 | 116.50 / 365.77 | 201.18 / 416.99 |
| tension_ref_prop | 130 / 176.85 / 22 | 5 / 108.60 | 45 | 163.80 / 623.74 | 118.05 / 372.21 | 213.56 / 440.38 |
| product_globalqp | 96 / 160.69 / 19 | 1 / 50.09 | 37 | 132.63 / 473.95 | 117.60 / 363.79 | 204.91 / 416.91 |

JP44 h10 mode 9:

| variant | FULL u50 / max° / loops | CROP u50 / max° | LARGE u50 | BR mean / p95 (m) | LOC full mean / p95 | LOC crop mean / p95 |
|---|---|---|---:|---|---|---|
| accumulated | 100 / 160.69 / 20 | 1 / 72.99 | 42 | 146.63 / 518.50 | 117.12 / 363.30 | 201.64 / 416.99 |
| proposal | 101 / 160.69 / 20 | 1 / 64.95 | 42 | 133.84 / 476.78 | 123.20 / 384.72 | 281.04 / 874.78 |
| baseP1 | 104 / 169.50 / 20 | 1 / 64.95 | 41 | 134.56 / 476.78 | 124.31 / 384.72 | 281.04 / 874.78 |
| qp_1_fwd | 94 / 160.69 / 19 | 1 / 73.18 | 38 | 140.00 / 505.18 | 117.02 / 363.23 | 201.63 / 416.99 |
| qp_1_rev | 97 / 160.69 / 20 | 2 / 78.27 | 40 | 139.55 / 505.18 | 116.48 / 365.76 | 201.18 / 416.99 |
| qp_4_rev | 96 / 160.69 / 20 | 2 / 78.27 | 40 | 139.55 / 505.18 | 116.48 / 365.76 | 201.18 / 416.99 |
| tension_ref_prop | 114 / 174.96 / 22 | 5 / 108.89 | 45 | 163.89 / 623.74 | 117.91 / 372.24 | 213.55 / 440.37 |
| product_globalqp | 96 / 160.69 / 19 | 1 / 50.14 | 37 | 132.54 / 473.95 | 117.63 / 363.79 | 204.91 / 416.91 |

Probe/raw-iso controls (same final mesh, order test; 100×100 probe grid; raw unrounded level):

| site/law | comparison | probe n | Δz mean / p95 / max (m) | probes >1e-6 | raw common / total | worst raw iso (m) |
|---|---|---:|---|---:|---|---|
| GR4 h100 L0 | accumulated→qp_1_fwd | 9 579 | 1.444 / 6.881 / 32.16 | 6 453 | 77 / 4 429–4 442 | 187.57 / 188.88 |
| GR4 h100 L0 | qp_1_fwd→qp_1_rev | 9 579 | 0.692 / 2.457 / 112.49 | 6 461 | 77 / 4 442–4 483 | 309.95 / 533.67 |
| JP44 h10 L0 | accumulated→qp_1_fwd | 9 660 | 0.028 / 0.151 / 0.762 | 6 220 | 505 / 945–944 | 101.13 / 96.46 |
| JP44 h10 L0 | qp_1_fwd→qp_1_rev | 9 660 | 0.008 / 0.029 / 3.277 | 6 084 | 502 / 944–935 | 138.73 / 181.88 |

### 1.4 What the controls separate

- **Height history alone (same mesh)** changes hidden metrics materially. On GR4 h100 L0 the local
  full mean ranges 97.83–106.93 m (accumulated 99.84) and crop `unexc50` 2–8 across proposal/baseP1/
  sweep-order/tension controls; on JP44 h10 local full mean 116.50–124.31 m and `unexc50` 97–130.
  With the order-independent global QP replacing the in-loop heights, accumulated→globalQP moves
  32 768 free vertices by 1.949 m mean / 7.902 m p95 / 133 m max on GR4 h100 L0 and 0.051 m mean /
  0.215 m p95 / 3.815 m max on JP44 h10 L0.
- **Vertex set remains** after heights are made independent. Comparing S0 vs S9 (both with the same
  global QP solver, Section 3) leaves a GR4 h100 `recon_br` gap of +1.943 m mean / +2.327 m p95,
  local full mean +0.240 m, crop `unexc50` 2→3, larger loops 0→1, while full `unexc50` improves
  41→37. On JP44 h10 S9 vs S0 `recon_br` is −0.113 m mean (p95 equal), local full mean +0.035 m and
  other metrics equal within rounding. So the GR4 h100 residual is intrinsic to the mode-9 vertex set/
  triangulation, not a remaining relaxation-order artefact; JP44 is already at parity.
- **How much of the pre-stabilization gap disappears:** GR4 h100 N0→N9 `recon_br` mean +0.109 m was
  not removed (S0→S9 +1.943 m); local full mean gap +0.617 m shrinks to +0.240 m, crop local mean
  +1.185 m becomes −0.080 m, crop `unexc50` gap 3 becomes 1, full `unexc50` 0 becomes −4 (mode 9
  better). On JP44 h10 N0→N9 `recon_br` mean −1.046 m becomes S0→S9 −0.113 m; local full gap
  +0.054 m becomes +0.035 m; larger-box `unexc50` gap +3 becomes 0. Thus roughly half or more of the
  JP44 and GR4 local-position gap was accumulated height history, but the GR4 h100 hidden-isobath
  `recon_br` loss is not.

## 2. Implementation: opt-in post-loop global QP height arm

`--sched-post-loop-height` sets `SchedulerParams::postLoopHeightSolve` (off by default). It is a
separate height switch from `--sched-placement-law`, so it applies to mode 0 and mode 9 vertex sets
identically. After `InsertScheduler::run()` finishes the budget loop, if the flag is set the
scheduler builds the #216 chart context if needed and calls `relaxBiharmonicQpGlobal` on the final
live mesh (`src/interpolate/local_relax_qp_global.cpp`; declaration in `local_relax_qp.h`). Stats
land in `SchedulerStats::postLoop`; no topology, constraints, audit, or insertion order changes.

Algorithm (deterministic, one global solve, no sweep order):

1. Build the final mesh cotangent graph over water faces (same cotangent merge as #216: positive clamp
   only on one-sided boundary edges, two-sided interior edges keep exact sum; approximate water sign
   for free vertices from the original chart TIN P1, original vertices from pinned chart depth, so
   the barrier graph does not depend on accumulated free heights).
2. Deterministic tension length field `L_t`: original vertices from `origStripWidthM` (`c·w` or
   `4·medianEdgeM` fallback), free vertices by 80 synchronous graph-average diffusion layers, clamp
   `[2.5 h, 30 h]`, flat-sounding attenuation from the chart context. `h = sqrt(medianArea·2.3094)`.
3. Assemble one symmetric positive-definite quadratic problem over all bracketed free vertices:
   cotan rows from all free vertices plus smooth original vertices (same row scaling and linear-
   precision guard as the local QP), original vertices pinned as fixed rows/terms, Fritsch-Carlson
   contour-normal slope penalties on original contour endpoints (`slopeWeight`), and free-vertex
   bracket limits.
4. Start free depths at the deterministic bracket midpoint (not the accumulated in-loop heights) and
   solve with Primal-Dual Active Set (≤20 outer iterations) + Jacobi-preconditioned CG (≤2000
   iterations, relative tolerance `1e-10`), then clamp to brackets and write only free depths via
   `LiveCdt::setDepth` (original vertices untouched). No topology or exact-predicate operation runs
   in the solver.

Proofs and focused tests:

- Modes 0–9 unchanged: default field false means the new code path is not entered; N0/N9 tables in
  Section 3 reproduce the previous `HEIGHT_OBJECTIVE` numbers exactly (including hashes of hidden
  metrics and x-ray unexcused/loops/slivers). `--sched-placement-law` 0–9 and the canonical sample
  paths use the same code when the new flag is absent.
- Determinism of the global solve independent of height history: on the same rebuilt final mesh
  (GR4 h100 L0/L9, JP44 h10 L0/L9), solving from accumulated, proposal and baseP1 starting depths
  gives **identical final heights** (`max |Δz| = 0` over all free vertices, identical CG counts
  `11031/11031/11031` and `11111/11111/11111` on GR4, `15694` and `11725` on JP44, identical KKT
  and metrics). This caught and fixed an earlier implementation that read free depths through
  `edgeBlendsThrough` at zero-crossing vertices: that version moved results by up to 5.39 m
  (GR4 vertex 40926) / 5.00 m (JP44 vertex 21469) when baseP1 depths were used as the start.
- Brackets: final free depths are clamped to the scheduler's `NodeBracket` per vertex; new test checks
  every inserted node's final depth lies in its inserted audit bracket.
- #151 invariants: original prefix exact, topology/constraints unchanged, `dangling_interior_ends ==
  0`, `isobath_on_land == 0` on the adaptive sliced surface in the new test.
- New test `insert_scheduler_post_loop_height_solve_deterministic_brackets_and_invariants`
  (real ENC fixture, laws 0 and 9): two runs identical nodes/depths/TIN, `postLoop.calls == 1`,
  `written >= 1`, resulting heights differ from accumulated (`max Δ > 1e-6`), originals exact,
  every free depth in bracket, #151 invariants 0/0.
- `tests/param_schema_test.cpp` now parses `--sched-post-loop-height` and records the canonical hash
  change `d28a17f12a4048f5 → fd3d759cf45d9854` (caused solely by the new off-by-default schema field;
  tension hash stays `1ca5e29abb91d0cf`).
- Gates: `scripts/lint.sh` on changed C++ files passes (clang-format, cppcheck, lizard); Release
  `leadline_tests` 589 tests, 0 failed; Debug `ctest` 3/3 passed.

## 3. Full re-measurement: mode 0 / mode 9 / stabilized mode 0 / stabilized mode 9

Arms: `N0` = placement law 0 no post-loop; `N9` = law 9 no post-loop; `S0` = law 0 + post-loop;
`S9` = law 9 + post-loop. All arms insert exactly the budget with identical constraint vertices and
surface flags; `local` is 25 m REF→RECON sampling; `slivers<30` and #151 are on the whole final
surface.

### 3.1 Hidden-isobath sites

GR4APP12 hidden 30 m (32 768 inserted; 150 069 triangles):

| arm | `recon_br` n / mean / p95 (m) | FULL uexc50 / max° / loops (worst) | CROP uexc50 / max° (worst) | LARGE uexc50 / max° / loops | local FULL mean / p95 | local CROP mean / p95 | slivers<30 | #151 |
|---|---|---|---:|---|---|---|---:|---|
| N0 | 21 792 / 130.635 / 628.749 | 289 / 146.30 / 27 (17341.8,26253.1) | 1 / 62.90 (29177.6,36008.6) | 30 / 103.50 / 2 | 22.569 / 72.042 | 15.698 / 34.274 | 68 826 | 0 / 0 |
| N9 | 21 772 / 130.750 / 628.749 | 291 / 146.33 / 27 (17341.8,26253.1) | 1 / 62.90 (29177.6,36008.6) | 30 / 103.50 / 2 | 22.569 / 71.921 | 15.698 / 34.274 | 68 860 | 0 / 0 |
| S0 | 21 787 / 130.659 / 628.749 | 288 / 174.34 / 28 (17554.5,17452.8) | 1 / 62.90 (29177.6,36008.6) | 27 / 103.77 / 2 | 22.145 / 69.589 | 15.698 / 34.274 | 68 826 | 0 / 0 |
| S9 | 21 775 / 130.738 / 628.749 | 288 / 174.35 / 28 (17554.5,17452.8) | 1 / 62.90 (29177.6,36008.6) | 27 / 103.73 / 2 | 22.141 / 69.688 | 15.698 / 34.274 | 68 860 | 0 / 0 |

GR4APP12 hidden 100 m (32 768 inserted; 147 193 triangles):

| arm | `recon_br` n / mean / p95 (m) | FULL uexc50 / max° / loops (worst) | CROP uexc50 / max° (worst) | LARGE uexc50 / max° / loops | local FULL mean / p95 | local CROP mean / p95 | slivers<30 | #151 |
|---|---|---|---:|---|---|---|---:|---|
| N0 | 10 652 / 93.264 / 242.251 | 34 / 153.85 / 11 (10988.2,23596.2) | 2 / 62.35 (28765.4,35853.9) | 7 / 119.29 / 0 | 99.835 / 269.808 | 75.725 / 204.083 | 63 402 | 0 / 0 |
| N9 | 10 651 / 93.373 / 243.910 | 34 / 168.76 / 11 (10960.0,23556.8) | 5 / 70.39 (31565.1,34852.4) | 8 / 109.54 / 1 | 100.452 / 269.910 | 76.910 / 196.077 | 63 488 | 0 / 0 |
| S0 | 10 609 / 93.368 / 243.518 | 41 / 160.31 / 12 (16169.7,9044.3) | 2 / 105.06 (27580.6,34788.4) | 5 / 109.46 / 0 | 104.876 / 277.254 | 83.294 / 219.072 | 63 402 | 0 / 0 |
| S9 | 10 640 / 95.311 / 245.845 | 37 / 135.69 / 11 (26133.5,36218.7) | 3 / 79.64 (27578.6,34790.4) | 6 / 131.50 / 1 | 105.116 / 277.731 | 83.214 / 217.636 | 63 488 | 0 / 0 |

JP44MONC hidden 10 m (16 384 inserted; 61 641 triangles):

| arm | `recon_br` n / mean / p95 (m) | FULL uexc50 / max° / loops (worst) | CROP uexc50 / max° (worst) | LARGE uexc50 / max° / loops | local FULL mean / p95 | local CROP mean / p95 | slivers<30 | #151 |
|---|---|---|---:|---|---|---|---:|---|
| N0 | 3 953 / 144.375 / 520.758 | 106 / 160.69 / 20 (1645.7,4789.9) | 1 / 76.54 (9023.0,10066.7) | 39 / 142.16 / 9 | 117.063 / 363.301 | 201.472 / 416.993 | 22 265 | 0 / 7 |
| N9 | 3 955 / 143.329 / 517.718 | 100 / 160.69 / 20 (1645.7,4789.9) | 1 / 72.99 (9023.4,10066.3) | 42 / 142.16 / 9 | 117.117 / 363.301 | 201.639 / 416.993 | 22 296 | 0 / 7 |
| S0 | 3 901 / 128.328 / 469.087 | 96 / 160.69 / 19 (1645.7,4789.9) | 1 / 50.09 (9025.3,10064.2) | 37 / 142.16 / 9 | 117.595 / 363.786 | 204.905 / 416.908 | 22 265 | 0 / 7 |
| S9 | 3 905 / 128.215 / 469.087 | 96 / 160.69 / 19 (1645.7,4789.9) | 1 / 50.14 (9025.2,10064.3) | 37 / 142.16 / 9 | 117.630 / 363.786 | 204.907 / 416.908 | 22 296 | 0 / 7 |

Unbounded `recon_br` means (context): GR4 h30 N0/N9/S0/S9 183.635/183.507/183.293/183.498;
GR4 h100 126.739/130.628/134.630/135.997; JP44 h10 100.501/100.602/99.942/100.031.

### 3.2 Product x-rays (4096 inserted, canonical + QP relax)

| chart | arm | segments | unexcused | loops | unsupported | level_mark | deg segs | max unexc turn (worst site) | slivers<30 | #151 |
|---|---|---:|---:|---:|---:|---:|---:|---|---:|---|
| JP44MONC | N0 | 24 607 | 1 477 | 177 | 28 | 19 | 791 | 175.7° (39355.2,25024.7) | 29 070 | 0 / 0 |
| JP44MONC | N9 | 24 616 | 1 474 (−3) | 177 | 28 | 19 | 791 | 175.7° (39355.3,25024.8) | 29 075 | 0 / 0 |
| JP44MONC | S0 | 24 184 | 1 460 (−17) | 170 | 22 | 20 | 762 | 170.8° (1622.7,14305.2) | 29 070 | 0 / 0 |
| JP44MONC | S9 | 24 195 | 1 432 (−45) | 170 | 22 | 20 | 761 | 170.8° (1622.7,14305.2) | 29 075 | 0 / 0 |
| GR3CFQQK | N0 | 584 260 | 10 817 | 1 034 | 47 | 3 | 3 102 | 167.7° (72766.0,32889.0) | 112 712 | 0 / 0 |
| GR3CFQQK | N9 | 584 267 | 10 774 (−43) | 1 034 | 47 | 3 | 3 108 | 167.7° (72766.0,32889.0) | 112 724 | 0 / 0 |
| GR3CFQQK | S0 | 583 358 | 10 744 (−73) | 1 033 | 39 | 3 | 3 072 | 170.7° (72973.4,32410.2) | 112 712 | 0 / 0 |
| GR3CFQQK | S9 | 583 346 | 10 752 (−65) | 1 033 | 39 | 3 | 3 074 | 170.7° (72973.4,32410.2) | 112 724 | 0 / 0 |
| GR4APP12 | N0 | 360 088 | 9 498 | 774 | 2 | 2 | 857 | 173.4° (14630.1,28916.6) | 72 311 | 0 / 0 |
| GR4APP12 | N9 | 360 088 | 9 498 (0) | 774 | 2 | 2 | 857 | 173.4° (14630.1,28916.6) | 72 310 | 0 / 0 |
| GR4APP12 | S0 | 360 088 | 9 492 (−6) | 774 | 2 | 2 | 857 | 173.4° (14630.1,28916.6) | 72 311 | 0 / 0 |
| GR4APP12 | S9 | 360 088 | 9 492 (−6) | 774 | 2 | 2 | 857 | 173.4° (14630.1,28916.6) | 72 310 | 0 / 0 |

Inserted-kind splits are unchanged across arms: JP44 3964/32/100, GR3 4069/23/4, GR4 4087/9/0.
Relative to the #231 chord noise floor (−55 … +75 unexcused breaks): N9 deltas −3 / −43 / 0;
S0 deltas −17 / −73 / −6; S9 deltas −45 / −65 / −6. GR3 S0/S9 are 18/10 breaks below the lower
floor bound; all others are inside the floor. The x-ray loop counts move −7 on JP44 S0/S9 and −1 on
GR3 S0/S9; max unexcused turn changes by −4.9° (JP44 S0/S9), +3.0° (GR3 S0/S9), 0 (GR4).

### 3.3 Surface probes and raw unrounded iso segments

Fixed 100×100 world probe grids; `raw common/total` is exact unrounded `contourLevel` segment-set
equality; worst is max sampled distance in either direction.

| site | comparison | probe n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | raw common / total | worst raw iso (m) |
|---|---|---:|---|---:|---|---|
| GR4 h30 | N0→N9 | 9 592 | 0.253 / 0.014 / 0.950 / 51.66 | 6 422 | 8 874 / 11 104–11 097 | 38.43 / 38.69 |
| GR4 h30 | N0→S0 | 9 592 | 1.943 / 0.183 / 8.240 / 167.97 | 6 448 | 8 797 / 11 104–11 119 | 10.08 / 137.69 |
| GR4 h30 | S0→S9 | 9 592 | 0.188 / 0.008 / 0.684 / 58.68 | 6 425 | 8 795 / 11 119–11 111 | 37.59 / 37.81 |
| GR4 h30 | N9→S9 | 9 592 | 2.140 / 0.188 / 8.948 / 167.51 | 6 449 | 8 803 / 11 097–11 111 | 10.08 / 137.69 |
| GR4 h100 | N0→N9 | 9 579 | 0.337 / 0.028 / 1.356 / 49.49 | 6 435 | 76 / 4 429–4 442 | 111.13 / 261.31 |
| GR4 h100 | N0→S0 | 9 579 | 1.927 / 0.240 / 8.337 / 130.26 | 6 468 | 77 / 4 429–4 388 | 587.29 / 448.42 |
| GR4 h100 | S0→S9 | 9 579 | 0.253 / 0.017 / 1.170 / 44.70 | 6 460 | 76 / 4 388–4 396 | 307.51 / 272.18 |
| GR4 h100 | N9→S9 | 9 579 | 2.016 / 0.249 / 8.181 / 131.44 | 6 467 | 79 / 4 442–4 396 | 587.25 / 448.13 |
| JP44 h10 | N0→N9 | 9 660 | 0.006 / 0.00003 / 0.028 / 0.477 | 5 372 | 512 / 945–944 | 28.02 / 29.16 |
| JP44 h10 | N0→S0 | 9 660 | 0.042 / 0.003 / 0.197 / 1.879 | 5 807 | 504 / 945–932 | 1110.95 / 244.34 |
| JP44 h10 | S0→S9 | 9 660 | 0.004 / 0.00005 / 0.022 / 0.441 | 5 676 | 503 / 932–933 | 20.47 / 22.80 |
| JP44 h10 | N9→S9 | 9 660 | 0.042 / 0.003 / 0.187 / 1.880 | 5 803 | 505 / 944–933 | 1112.57 / 234.17 |
| JP44MONC x-ray | N0→N9 | 9 697 | 0.00089 / 0 / 0.00283 / 0.156 | 1 172 | 20 549 / 24 607–24 616 | 78.63 / 54.33 |
| JP44MONC x-ray | N0→S0 | 9 697 | 0.0140 / 0 / 0.0493 / 2.798 | 1 751 | 19 334 / 24 607–24 184 | 4361.04 / 548.34 |
| JP44MONC x-ray | S0→S9 | 9 697 | 0.00022 / 0 / 0.00010 / 0.101 | 1 247 | 19 365 / 24 184–24 195 | 39.55 / 33.60 |
| JP44MONC x-ray | N9→S9 | 9 697 | 0.0133 / 0 / 0.0417 / 2.763 | 1 751 | 19 336 / 24 616–24 195 | 4361.04 / 549.09 |
| GR3CFQQK x-ray | N0→N9 | 8 760 | 0.00465 / 0 / 0 / 4.11 | 353 | 565 045 / 584 260–584 267 | 75.12 / 91.26 |
| GR3CFQQK x-ray | N0→S0 | 8 760 | 0.117 / 0 / 0.202 / 21.09 | 715 | 550 243 / 584 260–583 358 | 241.82 / 399.15 |
| GR3CFQQK x-ray | S0→S9 | 8 760 | 0.003 / 0 / 0.00003 / 2.71 | 639 | 550 236 / 583 358–583 346 | 79.06 / 96.96 |
| GR3CFQQK x-ray | N9→S9 | 8 760 | 0.118 / 0 / 0.205 / 20.60 | 714 | 550 230 / 584 267–583 346 | 241.82 / 399.16 |
| GR4APP12 x-ray | N0→N9 | 9 592 | 0.0957 / 0 / 0.284 / 13.68 | 2 683 | 360 088 / 360 088–360 088 | 0 / 0 |
| GR4APP12 x-ray | N0→S0 | 9 592 | 1.593 / 0 / 7.901 / 145.59 | 2 897 | 360 030 / 360 088–360 088 | 34.10 / 31.51 |
| GR4APP12 x-ray | S0→S9 | 9 592 | 0.0649 / 0 / 0.234 / 10.04 | 2 642 | 360 088 / 360 088–360 088 | 0 / 0 |
| GR4APP12 x-ray | N9→S9 | 9 592 | 1.575 / 0 / 7.661 / 142.90 | 2 894 | 360 030 / 360 088–360 088 | 34.10 / 31.51 |

## 4. Verdict

1. **The step-by-step local QP heights are order-dependent and accumulate.** On the same final mesh
   forward/reverse sweeps reach different fixed points (height mean 0.404 m / p95 1.30 m / max 133 m
   on GR4 h100, 0.013 / 0.056 / 4.0 m on JP44 h10), with different hidden metrics; repeated sweeps
   converge to the order-specific point, and each sweep moves ~1.8 m mean (GR4) / 0.04 m mean (JP44)
   from the in-loop result. The local QP's overlapping ball energies (local cotan/mass with halo
   Dirichlet) are not a single global quadratic, and its free-vertex sign barrier can change at
   zero-crossing depths.
2. **The new opt-in `--sched-post-loop-height` removes the height history.** It solves one
   deterministic global tensioned-biharmonic QP on the final mesh (same chart context, pins,
   brackets, contour slope targets; base-TIN sign barrier; deterministic midpoint start). Solving
   from accumulated vs proposal vs baseP1 starting heights gives identical final heights (`max Δz =
   0`) and identical statistics on both sites and modes. It changes the accumulated result
   (`Δz` mean 1.95 m GR4 h100 L0 / 0.051 m JP44 h10 L0), keeps all brackets, originals exact and
   #151 0/0 (JP44 hidden land=7 is the unchanged baseline), and modes 0–9 remain unchanged.
3. **Once height history is independent, placement law 9 does not win; the GR4 h100 loss is
   intrinsic.** S9 vs S0:
   - GR4 h100: `recon_br` mean/p95 95.311/245.845 vs 93.368/243.518 (+1.94 / +2.33 m worse), local
     full mean 105.116 vs 104.876 (+0.24 m), crop `unexc50` 3 vs 2, larger loops 1 vs 0; only full
     `unexc50` improves 37 vs 41 and full max turn 135.69° vs 160.31°. Mode 9's final moved vertex
     set/triangulation causes it, not the relaxer history.
   - GR4 h30: S9 vs S0 `recon_br` mean +0.079 m (130.738 vs 130.659), p95 equal; local full mean
     −0.004 m; full/crop `unexc50` equal 288/1, larger `unexc50` equal 27; essentially a tie.
   - JP44 h10: S9 vs S0 `recon_br` mean 128.215 vs 128.328 (−0.113 m, p95 equal 469.087), local full
     mean +0.035 m, full/crop `unexc50` equal 96/1, larger equal 37; parity/slight `recon_br` edge.
4. **The global post-loop height arm itself is not a product promotion.** It removes the history but
   changes height quality: it helps JP44 h10 `recon_br` (144.375/520.758 → 128.328/469.087) and GR4
   h30 full/local p95 and `unexc50`, yet worsens GR4 h100 local ref→rec (99.835→104.876 full,
   75.725→83.294 crop) and crop max turn (62.35→105.06°), and on x-rays leaves unexcused breaks inside
   the #231 floor except GR3 (−73/−65, just outside) with max turn +3°. Default stays placement law 0
   and post-loop off; next lever for the remaining GR4 h100 vertex-set loss is the #232 mesh-changing
   relaxer/trigger, not more point-choice constants.

Test/gate summary: `scripts/lint.sh` on changed C++ files clean; Release `leadline_tests` **589
test(s), 0 failed, 0 check failure(s)**; Debug `ctest` **3/3 passed**.
