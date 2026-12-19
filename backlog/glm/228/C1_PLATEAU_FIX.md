# C1_PLATEAU_FIX — #229 exact-level C1 contour halo for the #232 forced plateau vertex

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `f40cb2f`; frozen data `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Product default stays `--surface tension` and `--sched-placement-law 0`; C1 stays opt-in
> (`--surface clough-tocher` / `--variant clough-tocher`) and the new contour flag
> `--c1-exact-halo 0|1` defaults to `0`. Existing placement laws 0–13 and P1 behaviour are unchanged.
> Temporary lab source and raw outputs: `/tmp/opencode/c1fix/` (not committed).

## 1. Reproduction and diagnosis

### 1.1 Baseline failure

Frozen JP44MONC hidden 10 m (`--sched-budget 16384 --sched-need-gain 10`; commands in §3):

| arm | forced | crop RECON segs | crop maxTurn10 / unexc50 / maxUnexc10 | crop loops | crop worst turn site |
|---|---:|---:|---|---:|---|
| P1 mode 0 | 0 | 13 | 76.54° / 1 / 76.54° | 0 | 76.54° at (9023.036, 10066.717) |
| P1 mode 12 | 14 | 18 | 42.05° / 0 / 0.00° | 0 | 42.05° at (9518.495, 9514.559) |
| C1 mode 0 | 0 | 22 | 98.03° / 3 / 98.03° | 0 | 98.03° at (11079.344, 14340.421) |
| C1 mode 12 | 14 | 30 | **166.87° / 5 / 166.87°** | 0 | **166.87° at (11126.602, 11792.809)** |
| C1 mode 13 | 14 | 30 | **166.87° / 5 / 166.87°** | 0 | same |

The C1 mode 12/13 failure is not a changed mesh or a changed forced placement: the P1 and C1
arms call the same `buildCanonicalSurface` with the same scheduler parameters and insert the same
16384 nodes (14 forced). The forced vertex is `v21568` at `(11116.291, 11818.361)` (grid
`(52921977, 56267799)`), `z = 9.992480935`, 28.838 m from the exact 10 m sounding
`B = (11136.150, 11839.272)`, in the above-side plateau-adjacent face along the chart-scale
`h_base = 28.838 m` bisector. P1 mode 12 passes on that exact placement (`true corner 47.73°`,
crop maxTurn10 `42.05°`). The C1-only defect is introduced by contouring.

### 1.2 Local mesh, gradient and root mismatch

The local mesh around `B` and `v21568` has 8 faces within 80 m; `v21568` is incident to 6 of them.
Five of those six touch a plateau exact-level TIN vertex (`B`/`v2065`/`v1248`) and are
P1-symbolically contoured; the only non-exact incident face is
`f43062 = [v21568 9.992481, v708 11.2, v577 11.7]`. Its corner gradients (grid units, range
restricted) are `v21568 ≈ (-1.67e-19, -3.65e-19)`, `v708 = (0, 0)`,
`v577 = (4.92e-7, -1.76e-7)`; the initial least-squares normal gradient at `v21568` before
contour/range processing was `(3.40e-8, -1.70e-7)` (`8.24e-4` m/m in world units), so the
near-level vertex is a flat basin in the final range-restricted C1 patch. Its control span is
`[9.992480935, 11.700000]`, inside the face corner range; no range overshoot or crease exists
in this face (all incident edges at `v21568` are free; no constrained source isobath crosses it).

The direct failure is the hybrid contour rule in `c1_contour.cpp`:

- `buildExactFaces` marks every face touching an exact-level vertex as P1 and inserts all its
  edges into the global `p1Edges` set. That includes `P–v708` (shared with exact face
  `f43061 [v1248 10, v708 11.2, P]`) and `P–v577` (shared with exact face
  `f11578 [v577 11.7, B 10, P]`).
- In non-exact `f43062`, `macroEdgeRoots` therefore uses P1 linear roots on both macro edges,
  while the two internal micro-patches use cubic roots on the shared spoke `P–split C`
  (incenter split).

| curve in `f43062` | controls along edge | root t | distance from P | P1/cubic geometry |
|---|---|---:|---:|---|
| P–v708 (880.267 m) | `[9.99248093, 9.99248093, 11.2, 11.2]` | P1 `0.006227` / cubic `0.046279` | 5.481 m / 40.737 m | P1 root forced by exact halo edge |
| P–v577 (514.538 m) | `[9.99248093, 9.99248093, 11.2755122, 11.7]` | P1 `0.004404` / cubic `0.044759` | 2.266 m / 23.030 m | P1 root forced by exact halo edge |
| P–split C spoke (277.955 m) | `[9.99248093, 9.99248093, 10.2371573, 10.6359336]` | cubic `0.101853` | 28.310 m | internal cubic root |

P1 puts one segment across `f43062`: `A=(11114.315, 11813.248)` to
`Bc=(11118.342, 11817.399)`, length `5.784 m`. Default C1 puts the same two macro-edge
crossings but connects each to the cubic spoke root `S=(11126.843, 11792.091)`:
`A–S` length `24.588 m` and `S–Bc` length `26.698 m`. The two C1 segments meet at `S` with raw
turn `167.93°` (iso_quality 10 m resampling reports `166.87°` at `(11126.602, 11792.809)`).
The exact-face segments in `f11575` and `f11578` are byte-identical between P1 and C1, so the
new spike is entirely an interior spoke artefact of mixing P1 boundary roots with cubic interior
roots. The normal-derivative crease and placement are not the cause; the exact-level P1 tie rule
was extended into a non-exact neighbour without also using the P1 contour there.

### 1.3 Fix rule

`--c1-exact-halo 1` marks, in `buildExactFaces`, every face in the first face-edge ring around
an exact-level face as P1-symbolic too, and adds its edges to `p1Edges`. In JP44 mode 12 this
marks `f43062`; its contour becomes the single P1 segment `A–Bc`, joining the exact faces, and
the V-turn at `S` disappears. The surface gradients, range restriction, creases, exact source
contour edges and exact predicates are untouched; only the contour rule for one non-exact ring
changes. Default `0` executes exactly the old code path.

## 2. Implementation and invariants

- `src/interpolate/c1_surface.h` / `c1_surface.cpp`: `C1Surface::exactHaloDepth` (default `0`);
  `buildC1Surface(tin, exactHaloDepth = 0)` stores the contour policy; gradients and surface
  construction are unchanged.
- `src/interpolate/c1_contour.cpp`: `markExactFaces`, `expandExactHalo` (deterministic
  face-index-order edge adjacency BFS in `std::map`), `collectP1Edges` and `buildExactFaces`.
  With depth `0` the marked faces and `p1Edges` are identical to the old implementation.
- `src/densify.h` / `densify.cpp`: opt-in `DensifyParams::c1ExactHaloDepth` (default `0`), wired
  into the C1 product entry. `src/validate/strip_bench.{h,cpp}` and `tools/crossband_bench.cpp`
  carry the same option into the hidden bench (`StripBenchOptions::c1ExactHaloDepth`).
- `src/params/param_schema.cpp`: `--c1-exact-halo` (Densify group, int, default `0`, accepted
  range `0..1`). The declared parameter set grew as in prior #229/#231/#232 additions, so the
  schema-only hashes moved: canonical `203bb39bc809049b → cbc346a2f314f411`, tension
  `1ca5e29abb91d0cf → ffeb76baf926b115` (`tests/param_schema_test.cpp`). Geometry defaults did
  not change.
- Exact exact-level symbolic ties, P1 contouring, `contourExactFace` source contour reproduction,
  and `#151` invariants are untouched for depth `0`; depth `1` only replaces cubic micro contours
  by the same P1 symbolic contour on the adjacent ring, keeping shared macro-edge roots
  canonical and byte-identical between adjacent faces.

## 3. Commands

Build and gates:

```sh
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release -j 8 --target leadline leadline_tests crossband_bench iso_quality
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug -j 8
./build/release/leadline_tests
(cd build/debug && ctest --output-on-failure)
scripts/lint.sh src/densify.cpp src/densify.h src/interpolate/c1_contour.cpp \
  src/interpolate/c1_surface.cpp src/interpolate/c1_surface.h src/params/param_schema.cpp \
  src/validate/strip_bench.cpp src/validate/strip_bench.h tests/c1_surface_test.cpp \
  tests/param_schema_test.cpp tools/crossband_bench.cpp
scripts/archcheck_gate.sh
```

JP44MONC hidden 10 m (`N = 0,11,12,13`; add `--c1-exact-halo 1` for C1-new):

```sh
DATA=/home/localadm/projects/leadline/data-local/crossband_typed_194
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant {canonical|clough-tocher} \
  --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --holdout-plot plot --holdout-records rec --sched-placement-law N [--c1-exact-halo 1]
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 3 plot
build/release/iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --loops plot
```

GR4APP12 hidden 30 m / 100 m (`N = 0,11,12,13`; same `--variant` and `--c1-exact-halo` swap):

```sh
build/release/crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart \
  --holdout 30 --sample-step 25 --densify-max-depth 0 --variant {canonical|clough-tocher} \
  --sched-budget 32768 --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile \
  --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --plot-center 29788.2 35392.4 --holdout-plot plot --holdout-records rec \
  --sched-placement-law N
build/release/iso_quality --chart $DATA/GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 --worst 3 plot
build/release/iso_quality --chart $DATA/GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 --loops plot
```

For hidden 100 m use `--holdout 100 --plot-center 30807.4357 36365.4212` and bbox
`26807.44,32365.42,34807.44,40365.42`; the x-ray command is the same with each chart and
`--sched-budget 4096` (no holdout flag).

Product x-rays (4096 points):

```sh
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 \
  --surface {canonical|clough-tocher} --sched-budget 4096 --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --sched-placement-law N \
  [--c1-exact-halo 1]
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

Full-chart reconstruction counts, `trueTurnAt`, raw hidden `#151` and source-contour error were
measured with a temporary `fix_lab` linked to the same frozen options; crop local `ref→rec` is
every 25 m along REF in the bbox to nearest plot-window RECON, and full local is the fixed
`--holdout-records` dir=1 population (`n = 10 586` JP44, `13 382` GR4 h30, `18 410` GR4 h100).

## 4. Measurements

`C1h1` in the tables is C1-new: `--variant clough-tocher --c1-exact-halo 1`. Distances are world
metres; crop local is the plot-window REF→RECON sample (bbox stated per site), full local is the
fixed `--holdout-records` dir=1 population. `n/a` in the true-corner column means the GR4 crop
centre is not a pinned exact-level TIN vertex.

### 4.1 JP44MONC hidden 10 m

| arm | forced | true CHK / W9 | crop segs | crop maxT10 | crop unexc50 | crop spikes50 | crop maxUnexc10 | crop loops | full segs | full unexc50 | full spikes50 | full maxUnexc10 | full maxT10 | full loops | raw #151 d/land | source err (m) | worst crop turn site |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|---|
| P1 mode 0 | 0 | 74.68° / 80.43° | 13 | 76.54° | 1 | 1 | 76.54° | 0 | 911 | 106 | 128 | 160.69° | 163.88° | 20 | 0 / 7 | 0 | 76.54°@(9023.036,10066.717); 46.64°@(11132.585,11837.626) |
| P1 mode 11 | 0 | 74.68° / 80.43° | 13 | 76.54° | 1 | 1 | 76.54° | 0 | 910 | 104 | 127 | 160.69° | 163.44° | 20 | 0 / 7 | 0 | 76.54°@(9023.036,10066.717); 46.64°@(11132.585,11837.626) |
| P1 mode 12 | 14 | 47.73° / 39.78° | 18 | 42.05° | 0 | 0 | 0.00° | 0 | 916 | 96 | 119 | 160.69° | 160.69° | 20 | 0 / 7 | 0 | 42.05°@(9518.495,9514.559) |
| P1 mode 13 | 14 | 47.73° / 39.78° | 18 | 42.05° | 0 | 0 | 0.00° | 0 | 915 | 101 | 124 | 160.69° | 160.69° | 20 | 0 / 7 | 0 | 42.05°@(9518.495,9514.559) |
| C1 mode 0 | 0 | 74.68° / 80.43° | 22 | 98.03° | 3 | 3 | 98.03° | 0 | 1908 | 72 | 97 | 169.70° | 169.70° | 20 | 0 / 14 | 1.62e-12 | 98.03°@(11079.344,14340.421); 78.41°@(10979.491,14340.515) |
| C1 mode 11 | 0 | 74.68° / 80.43° | 22 | 98.03° | 3 | 3 | 98.03° | 0 | 1907 | 71 | 94 | 170.20° | 170.20° | 20 | 0 / 14 | 1.62e-12 | 98.03°@(11079.344,14340.421); 78.41°@(10979.491,14340.515) |
| C1 mode 12 | 14 | 47.73° / 39.78° | 30 | 166.87° | 5 | 5 | 166.87° | 0 | 1916 | 76 | 100 | 170.22° | 170.22° | 20 | 0 / 14 | 1.62e-12 | 166.87°@(11126.602,11792.809); 145.14°@(8987.127,10252.312) |
| C1 mode 13 | 14 | 47.73° / 39.78° | 30 | 166.87° | 5 | 5 | 166.87° | 0 | 1915 | 79 | 102 | 171.03° | 171.03° | 20 | 0 / 14 | 1.62e-12 | 166.87°@(11126.602,11792.809); 145.14°@(8987.127,10252.312) |
| C1h1 mode 0 | 0 | 74.68° / 80.43° | 20 | 74.84° | 1 | 1 | 74.84° | 0 | 1881 | 74 | 94 | 171.26° | 171.26° | 20 | 0 / 11 | 1.62e-12 | 74.84°@(9023.213,10066.520); 44.37°@(11132.345,11837.515) |
| C1h1 mode 11 | 0 | 74.68° / 80.43° | 20 | 74.84° | 1 | 1 | 74.84° | 0 | 1880 | 72 | 93 | 168.13° | 168.13° | 20 | 0 / 11 | 1.62e-12 | 74.84°@(9023.213,10066.520); 44.37°@(11132.345,11837.515) |
| C1h1 mode 12 | 14 | 47.73° / 39.78° | 26 | 29.49° | 0 | 0 | 0.00° | 0 | 1887 | 72 | 89 | 170.64° | 170.64° | 20 | 0 / 11 | 1.62e-12 | none >40° |
| C1h1 mode 13 | 14 | 47.73° / 39.78° | 26 | 29.49° | 0 | 0 | 0.00° | 0 | 1886 | 69 | 90 | 169.06° | 169.06° | 20 | 0 / 11 | 1.62e-12 | none >40° |

| arm | forced | `recon_br` n / mean / p95 (m) | crop local mean / p95 / max (m), n | full local mean / p95 / max (m), n |
|---|---:|---|---|---|
| P1 mode 0 | 0 | 3953 / 144.375 / 520.758 | 201.472 / 416.993 / 513.315, 819 | 117.063 / 363.301 / 807.780, 10586 |
| P1 mode 11 | 0 | 3955 / 144.307 / 520.758 | 201.472 / 416.993 / 513.315, 819 | 117.076 / 363.301 / 807.780, 10586 |
| P1 mode 12 | 14 | 3961 / 144.221 / 519.584 | 202.829 / 426.670 / 511.570, 819 | 117.079 / 367.780 / 807.780, 10586 |
| P1 mode 13 | 14 | 3963 / 144.153 / 519.584 | 202.829 / 426.670 / 511.570, 819 | 117.093 / 367.777 / 807.780, 10586 |
| C1 mode 0 | 0 | 4867 / 132.980 / 504.767 | 202.177 / 417.162 / 513.315, 819 | 112.386 / 352.949 / 808.471, 10586 |
| C1 mode 11 | 0 | 4878 / 132.856 / 504.767 | 202.177 / 417.162 / 513.315, 819 | 112.497 / 352.949 / 808.471, 10586 |
| C1 mode 12 | 14 | 4877 / 132.509 / 504.767 | 203.489 / 426.300 / 511.570, 819 | 112.171 / 359.756 / 808.471, 10586 |
| C1 mode 13 | 14 | 4888 / 132.386 / 500.827 | 203.489 / 426.300 / 511.570, 819 | 112.282 / 359.756 / 808.471, 10586 |
| C1h1 mode 0 | 0 | 4842 / 134.083 / 507.886 | 202.759 / 417.162 / 513.315, 819 | 112.953 / 357.549 / 808.471, 10586 |
| C1h1 mode 11 | 0 | 4853 / 133.956 / 507.886 | 202.759 / 417.162 / 513.315, 819 | 113.063 / 357.549 / 808.471, 10586 |
| C1h1 mode 12 | 14 | 4850 / 133.640 / 507.886 | 206.499 / 426.300 / 511.570, 819 | 112.931 / 362.094 / 808.471, 10586 |
| C1h1 mode 13 | 14 | 4861 / 133.514 / 507.471 | 206.499 / 426.300 / 511.570, 819 | 113.041 / 362.094 / 808.471, 10586 |

### 4.2 GR4APP12 hidden 30 m and 100 m

The GR4 hidden sites insert `forced = 0` for every mode, so on both surfaces mode 12 is
mode 0 and mode 13 matches mode 11; C1 halo depth 1 is bit-identical to C1 on h30 and on the
h100 crop, and on full h100 differs only slightly (C1-new m0/12 9480 segments, unexc50=26 vs
C1 9482/23; loops and distances unchanged).

### GR4APP12 hidden 30 m

| arm | forced | true CHK / W9 | crop segs | crop maxT10 | crop unexc50 | crop spikes50 | crop maxUnexc10 | crop loops | full segs | full unexc50 | full spikes50 | full maxUnexc10 | full maxT10 | full loops | raw #151 d/land | source err (m) | worst crop turn site |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|---|
| P1 mode 0 | 0 | n/a | 214 | 62.90° | 1 | 1 | 62.90° | 0 | 11102 | 289 | 313 | 146.30° | 146.30° | 27 | 0 / 0 | 0 | 62.90°@(29177.626,36008.627); 49.73°@(29475.531,35542.406) |
| P1 mode 12 | 0 | n/a | 214 | 62.90° | 1 | 1 | 62.90° | 0 | 11102 | 289 | 313 | 146.30° | 146.30° | 27 | 0 / 0 | 0 | 62.90°@(29177.626,36008.627); 49.73°@(29475.531,35542.406) |
| P1 mode 13 | 0 | n/a | 214 | 62.90° | 1 | 1 | 62.90° | 0 | 11099 | 290 | 318 | 146.32° | 146.32° | 27 | 0 / 0 | 0 | 62.90°@(29177.626,36008.627); 49.73°@(29475.531,35542.406) |
| C1 mode 0 | 0 | n/a | 428 | 58.65° | 1 | 1 | 58.65° | 0 | 22772 | 252 | 275 | 180.00° | 180.00° | 27 | 0 / 0 | 2.05e-07 | 58.65°@(29822.705,35320.397); 49.87°@(30352.718,35003.160) |
| C1 mode 12 | 0 | n/a | 428 | 58.65° | 1 | 1 | 58.65° | 0 | 22772 | 252 | 275 | 180.00° | 180.00° | 27 | 0 / 0 | 2.05e-07 | 58.65°@(29822.705,35320.397); 49.87°@(30352.718,35003.160) |
| C1 mode 13 | 0 | n/a | 428 | 58.65° | 1 | 1 | 58.65° | 0 | 22769 | 237 | 260 | 180.00° | 180.00° | 27 | 0 / 0 | 2.05e-07 | 58.65°@(29822.705,35320.397); 49.87°@(30352.718,35003.160) |
| C1h1 mode 0 | 0 | n/a | 428 | 58.65° | 1 | 1 | 58.65° | 0 | 22772 | 252 | 275 | 180.00° | 180.00° | 27 | 0 / 0 | 2.05e-07 | 58.65°@(29822.705,35320.397); 49.87°@(30352.718,35003.160) |
| C1h1 mode 12 | 0 | n/a | 428 | 58.65° | 1 | 1 | 58.65° | 0 | 22772 | 252 | 275 | 180.00° | 180.00° | 27 | 0 / 0 | 2.05e-07 | 58.65°@(29822.705,35320.397); 49.87°@(30352.718,35003.160) |
| C1h1 mode 13 | 0 | n/a | 428 | 58.65° | 1 | 1 | 58.65° | 0 | 22769 | 237 | 260 | 180.00° | 180.00° | 27 | 0 / 0 | 2.05e-07 | 58.65°@(29822.705,35320.397); 49.87°@(30352.718,35003.160) |

| arm | forced | `recon_br` n / mean / p95 (m) | crop local mean / p95 / max (m), n | full local mean / p95 / max (m), n |
|---|---:|---|---|---|
| P1 mode 0 | 0 | 21792 / 130.635 / 628.749 | 15.698 / 34.274 / 132.506, 322 | 22.569 / 72.042 / 286.378, 13382 |
| P1 mode 12 | 0 | 21792 / 130.635 / 628.749 | 15.698 / 34.274 / 132.506, 322 | 22.569 / 72.042 / 286.378, 13382 |
| P1 mode 13 | 0 | 21780 / 130.700 / 628.749 | 15.698 / 34.274 / 132.506, 322 | 22.540 / 71.933 / 286.378, 13382 |
| C1 mode 0 | 0 | 38327 / 137.125 / 695.152 | 14.988 / 37.015 / 149.678, 322 | 22.425 / 71.013 / 279.718, 13382 |
| C1 mode 12 | 0 | 38327 / 137.125 / 695.152 | 14.988 / 37.015 / 149.678, 322 | 22.425 / 71.013 / 279.718, 13382 |
| C1 mode 13 | 0 | 38301 / 137.209 / 695.896 | 14.988 / 37.015 / 149.678, 322 | 22.382 / 70.948 / 279.718, 13382 |
| C1h1 mode 0 | 0 | 38327 / 137.125 / 695.152 | 14.988 / 37.015 / 149.678, 322 | 22.425 / 71.013 / 279.718, 13382 |
| C1h1 mode 12 | 0 | 38327 / 137.125 / 695.152 | 14.988 / 37.015 / 149.678, 322 | 22.425 / 71.013 / 279.718, 13382 |
| C1h1 mode 13 | 0 | 38301 / 137.209 / 695.896 | 14.988 / 37.015 / 149.678, 322 | 22.382 / 70.948 / 279.718, 13382 |

### GR4APP12 hidden 100 m

| arm | forced | true CHK / W9 | crop segs | crop maxT10 | crop unexc50 | crop spikes50 | crop maxUnexc10 | crop loops | full segs | full unexc50 | full spikes50 | full maxUnexc10 | full maxT10 | full loops | raw #151 d/land | source err (m) | worst crop turn site |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|---|
| P1 mode 0 | 0 | n/a | 563 | 71.14° | 2 | 4 | 62.35° | 0 | 4428 | 34 | 76 | 153.85° | 161.90° | 11 | 0 / 0 | 0 | 71.14°@(31654.874,36270.201); 62.71°@(31052.208,38227.604) |
| P1 mode 12 | 0 | n/a | 563 | 71.14° | 2 | 4 | 62.35° | 0 | 4428 | 34 | 76 | 153.85° | 161.90° | 11 | 0 / 0 | 0 | 71.14°@(31654.874,36270.201); 62.71°@(31052.208,38227.604) |
| P1 mode 13 | 0 | n/a | 565 | 63.93° | 3 | 5 | 58.99° | 0 | 4457 | 30 | 73 | 154.34° | 161.91° | 12 | 0 / 0 | 0 | 63.93°@(31052.289,38227.413); 58.99°@(27588.132,34839.768) |
| C1 mode 0 | 0 | n/a | 1199 | 60.45° | 2 | 2 | 60.45° | 0 | 9482 | 23 | 43 | 179.98° | 179.98° | 11 | 0 / 0 | 2.05e-07 | 60.45°@(27605.468,34868.058); 52.85°@(28751.956,35852.013) |
| C1 mode 12 | 0 | n/a | 1199 | 60.45° | 2 | 2 | 60.45° | 0 | 9482 | 23 | 43 | 179.98° | 179.98° | 11 | 0 / 0 | 2.05e-07 | 60.45°@(27605.468,34868.058); 52.85°@(28751.956,35852.013) |
| C1 mode 13 | 0 | n/a | 1208 | 82.08° | 4 | 4 | 82.08° | 0 | 9577 | 23 | 38 | 179.98° | 179.98° | 12 | 0 / 0 | 2.05e-07 | 82.08°@(28907.441,35278.344); 73.08°@(27608.198,34869.083) |
| C1h1 mode 0 | 0 | n/a | 1199 | 60.45° | 2 | 2 | 60.45° | 0 | 9480 | 26 | 45 | 179.98° | 179.98° | 11 | 0 / 0 | 2.05e-07 | 60.45°@(27605.468,34868.058); 52.85°@(28751.956,35852.013) |
| C1h1 mode 12 | 0 | n/a | 1199 | 60.45° | 2 | 2 | 60.45° | 0 | 9480 | 26 | 45 | 179.98° | 179.98° | 11 | 0 / 0 | 2.05e-07 | 60.45°@(27605.468,34868.058); 52.85°@(28751.956,35852.013) |
| C1h1 mode 13 | 0 | n/a | 1208 | 82.08° | 4 | 4 | 82.08° | 0 | 9575 | 23 | 40 | 179.98° | 179.98° | 12 | 0 / 0 | 2.05e-07 | 82.08°@(28907.441,35278.344); 73.08°@(27608.198,34869.083) |

| arm | forced | `recon_br` n / mean / p95 (m) | crop local mean / p95 / max (m), n | full local mean / p95 / max (m), n |
|---|---:|---|---|---|
| P1 mode 0 | 0 | 10652 / 93.264 / 242.251 | 75.725 / 204.083 / 285.454, 2313 | 99.835 / 269.808 / 523.764, 18410 |
| P1 mode 12 | 0 | 10652 / 93.264 / 242.251 | 75.725 / 204.083 / 285.454, 2313 | 99.835 / 269.808 / 523.764, 18410 |
| P1 mode 13 | 0 | 10663 / 93.215 / 242.306 | 77.212 / 201.742 / 286.926, 2313 | 100.254 / 270.083 / 523.786, 18410 |
| C1 mode 0 | 0 | 16297 / 93.094 / 243.019 | 78.185 / 207.958 / 295.115, 2313 | 99.669 / 271.115 / 522.566, 18410 |
| C1 mode 12 | 0 | 16297 / 93.094 / 243.019 | 78.185 / 207.958 / 295.115, 2313 | 99.669 / 271.115 / 522.566, 18410 |
| C1 mode 13 | 0 | 16361 / 92.741 / 240.221 | 79.599 / 202.852 / 295.888, 2313 | 99.921 / 270.450 / 522.678, 18410 |
| C1h1 mode 0 | 0 | 16297 / 93.094 / 243.019 | 78.185 / 207.958 / 295.115, 2313 | 99.724 / 271.115 / 522.566, 18410 |
| C1h1 mode 12 | 0 | 16297 / 93.094 / 243.019 | 78.185 / 207.958 / 295.115, 2313 | 99.724 / 271.115 / 522.566, 18410 |
| C1h1 mode 13 | 0 | 16361 / 92.741 / 240.221 | 79.599 / 202.852 / 295.888, 2313 | 99.978 / 270.450 / 522.678, 18410 |

### 4.3 Product x-rays

| chart | surface | mode | segs | unexcused | max unexc turn | closed loops | unsupported | level_mark | deg segs | #151 dangling/land |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| JP44MONC | P1 | 0 | 24607 | 1477 | 175.7° | 177 | 28 | 19 | 791 | 0/0 |
| JP44MONC | P1 | 12 | 24608 | 1470 | 175.7° | 177 | 28 | 19 | 792 | 0/0 |
| JP44MONC | P1 | 13 | 24618 | 1465 | 175.7° | 177 | 28 | 19 | 792 | 0/0 |
| JP44MONC | C1 | 0 | 49925 | 1258 | 171.9° | 177 | 28 | 19 | 795 | 0/0 |
| JP44MONC | C1 | 12 | 49926 | 1253 | 171.9° | 177 | 28 | 19 | 796 | 0/0 |
| JP44MONC | C1 | 13 | 49939 | 1273 | 171.9° | 177 | 28 | 19 | 796 | 0/0 |
| JP44MONC | C1-new | 0 | 49494 | 1283 | 171.9° | 177 | 28 | 19 | 795 | 0/0 |
| JP44MONC | C1-new | 12 | 49496 | 1282 | 171.9° | 177 | 28 | 19 | 796 | 0/0 |
| JP44MONC | C1-new | 13 | 49509 | 1284 | 171.9° | 177 | 28 | 19 | 796 | 0/0 |
| GR4APP12 | P1 | 0 | 360088 | 9498 | 173.4° | 774 | 2 | 2 | 857 | 0/0 |
| GR4APP12 | P1 | 12 | 360088 | 9498 | 173.4° | 774 | 2 | 2 | 857 | 0/0 |
| GR4APP12 | P1 | 13 | 360088 | 9498 | 173.4° | 774 | 2 | 2 | 857 | 0/0 |
| GR4APP12 | C1 | 0 | 775242 | 9680 | 174.9° | 774 | 2 | 2 | 980 | 0/0 |
| GR4APP12 | C1 | 12 | 775242 | 9680 | 174.9° | 774 | 2 | 2 | 980 | 0/0 |
| GR4APP12 | C1 | 13 | 775242 | 9680 | 174.9° | 774 | 2 | 2 | 980 | 0/0 |
| GR4APP12 | C1-new | 0 | 774519 | 9704 | 176.3° | 774 | 2 | 2 | 980 | 0/0 |
| GR4APP12 | C1-new | 12 | 774519 | 9704 | 176.3° | 774 | 2 | 2 | 980 | 0/0 |
| GR4APP12 | C1-new | 13 | 774519 | 9704 | 176.3° | 774 | 2 | 2 | 980 | 0/0 |
| GR3CFQQK | P1 | 0 | 584260 | 10817 | 167.7° | 1034 | 47 | 3 | 3102 | 0/0 |
| GR3CFQQK | P1 | 12 | 584237 | 10812 | 167.7° | 1034 | 47 | 3 | 3102 | 0/0 |
| GR3CFQQK | P1 | 13 | 584258 | 10770 | 167.7° | 1034 | 47 | 3 | 3103 | 0/0 |
| GR3CFQQK | C1 | 0 | 1217250 | 10486 | 164.9° | 1033 | 47 | 3 | 3201 | 14/0 |
| GR3CFQQK | C1 | 12 | 1217204 | 10494 | 164.9° | 1033 | 47 | 3 | 3201 | 14/0 |
| GR3CFQQK | C1 | 13 | 1217237 | 10423 | 164.9° | 1033 | 47 | 3 | 3202 | 14/0 |
| GR3CFQQK | C1-new | 0 | 1215964 | 10416 | 163.8° | 1033 | 47 | 3 | 3201 | 14/0 |
| GR3CFQQK | C1-new | 12 | 1215918 | 10424 | 163.8° | 1033 | 47 | 3 | 3201 | 14/0 |
| GR3CFQQK | C1-new | 13 | 1215950 | 10401 | 163.8° | 1033 | 47 | 3 | 3202 | 14/0 |

### 4.4 #151 and exact contour reproduction

- Masked product runs: JP44MONC and GR4APP12 are `dangling_interior_ends=0 isobath_on_land=0` for
  P1, C1 and C1-new. GR3CFQQK is `0/0` for P1; C1 and C1-new both retain the same pre-existing
  C1 raw-product `dangling_interior_ends=14 isobath_on_land=0` (halo depth 0 and 1 both report
  14; this fix does not change that baseline). No #151 check is weakened.
- Hidden raw level-10 reconstruction (without the LNDARE mask) on JP44: P1 land segments 7,
  C1 baseline 14, C1-new 11, dangling 0 in all arms; GR4 hidden 30/100 raw is 0/0.
- Exact source-contour reproduction: analytic fixture unit test `<1e-9`; real JP44 hidden mesh
  source-contour value error `1.62e-12 m` (C1 and C1-new), GR4 hidden `2.05e-7 m`; vertex
  error 0 by construction and range overshoot unchanged (`2.06e-11 m` JP44).
- Tests added: `c1_exact_halo_matches_p1_on_near_level_forced_pocket` (four-vertex pocket:
  default C1 splits the non-exact segment into 2 segments with an interior apex; halo 1 matches
  `contourLevel` exactly in 3 segments, gradients equal), `c1_exact_halo_negative_control_without_exact_faces_is_inert`
  (no exact-level face: halo 0 and halo 1 contours are identical), plus the existing
  deterministic test now checks halo 1 gradients/determinism/#151 and the schema parser test
  checks `--c1-exact-halo` 0/1/out-of-range.
- Gates: Release `leadline_tests` **608 test(s), 0 failed, 0 check failure(s)**; Debug `ctest`
  **3/3 passed**; `scripts/lint.sh` changed files clang-format/cppcheck/lizard OK;
  `scripts/archcheck_gate.sh` physical-design GREEN.

## 5. Worst sites

- **Fixed failure:** JP44 C1 mode 12/13 `166.87°` at `(11126.602, 11792.809)` (raw spoke apex
  `S=(11126.843, 11792.091)`, raw turn `167.93°`, face `f43062`) disappears with halo 1; C1-new
  mode 12/13 crop maxTurn10 is `29.49°` with no turn above `40°` in the crop, `unexc50=0`,
  `spikes50=0`, loops `0`, PASS.
- **JP44 baseline worst turns:** P1 mode 0 `76.54°` at `(9023.036,10066.717)`; P1 mode 12/13
  `42.05°` at `(9518.495,9514.559)`; C1 mode 0 `98.03°` at `(11079.344,14340.421)` and `78.41°`
  at `(10979.491,14340.515)`; C1 mode 12 remaining worst after the fixed V are `145.14°` at
  `(8987.127,10252.312)` and `114.81°` at `(11093.015,14347.295)`; C1-new mode 0/11 still has
  the unforced W9-style `74.84°` at `(9023.213,10066.520)`.
- **GR4 h30:** P1 worst `62.90°` at `(29177.626,36008.627)`; C1/C1-new `58.65°` at
  `(29822.705,35320.397)`.
- **GR4 h100:** P1 m0 crop maxTurn10 `71.14°` at `(31654.874,36270.201)`, unexc50 `2`,
  spikes50 `4`, maxUnexc10 `62.35°`; P1 m13 maxTurn10 `63.93°` at `(31052.289,38227.413)`,
  unexc50 `3`, spikes50 `5`, maxUnexc10 `58.99°`; C1 m0/m12 maxTurn10 `60.45°` at
  `(27605.468,34868.058)`, unexc50 `2`, spikes50 `2`, maxUnexc10 `60.45°`; C1 m13 maxTurn10
  `82.08°` at `(28907.441,35278.344)`, unexc50 `4`, spikes50 `4`, maxUnexc10 `82.08°`; C1-new
  crop is identical to C1. Full C1 `unexc50=23` (all modes) vs P1 `34` (m0) / `30` (m13);
  loops are `11` for m0/m12 and `12` for m13 on both surfaces.

## 6. Verdict

The #232 forced placement is correct on C1: P1 and C1 share the same canonical mesh and the
same 14 forced vertices. The C1 failure was a contouring bug at the boundary between exact-level
P1-symbolic faces and a non-exact neighbour: P1 macro-edge roots near the near-level forced
vertex were combined with a distant cubic internal-spoke root, producing a V-shaped spoke apex
47 m from the sounding. The opt-in one-ring exact-level halo removes that mismatch while leaving
gradients, creases, range restriction, exact source contours, predicates and default behaviour
unchanged.

**C1 can match and exceed the P1 PASS on JP44 hidden 10 m when the halo and forced mode are
both enabled:** P1 mode 12/13 `maxTurn10=42.05°, unexc50=0, spikes50=0, loops=0, PASS`; C1-new
mode 12/13 `maxTurn10=29.49°, unexc50=0, spikes50=0, loops=0, PASS`, true check/W9 corners
`47.73°/39.78°`, and `recon_br` mean/p95 `133.5–133.6 / 507.5–507.9 m` versus P1
`144.2–144.3 / 519.6–520.8 m`. The remaining halo-only mode 0/11 failure (`74.84°`) is the
unforced W9 baseline corner, not the mixed-root defect. On GR4 hidden 30/100, forced is 0 and
C1-new is identical to C1; on product x-rays C1-new shifts unexcused breaks modestly
(JP44 `+29` vs C1 mode 12, GR4 `+24`, GR3 `-70`) and preserves the existing GR3 C1 `#151`
dangling count. Keep C1 and the halo opt-in only; no default promotion.
