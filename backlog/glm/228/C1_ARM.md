# C1_ARM — #229 C1 Clough–Tocher prototype and the #228 placement-law arms

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Worktree branch `bb/229-228-c1-clough-tocher-prototype-path-and-c1-p-thr_8z7jwwru39`;
> base `origin/master` `d4660b9`. Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Product default remains `--surface tension` and `--sched-placement-law 0`; C1 is opt-in
> (`--surface clough-tocher` / `--variant clough-tocher`). The `.iso` format is unchanged.

## What was built (opt-in)

`src/interpolate/clough_tocher.{h,cpp}`, `src/interpolate/c1_surface.{h,cpp}`,
`src/interpolate/c1_contour.cpp`; wired into `densify` and the hidden bench:

- **Per face-corner gradients** (`C1Surface::cornerGrad`, 3 per face). Around each TIN vertex,
  DSU sectors are separated by constrained/wall edges. Faces in one free-edge sector share one
  gradient, so the CT surface is C1 across every free edge and inside each strip. Across a
  constrained source isobath the two sectors keep separate normal derivatives: a slope crease.
- **Exact source contours.** Every constrained non-wall edge whose endpoints share a chart level
  forces the tangential derivative at both endpoints to zero; the edge cubic then restricts to the
  constant level. At a bent contour vertex with two non-collinear contour edges the sector
  gradient is zero (the exact condition on a C1 cubic noted in DECISIONS 2026-12-18).
- **Incenter-split reduced CT.** A centroid's orthogonal projection can fall outside an obtuse
  edge; the zero-gradient baseline then extrapolates outside the face range. The C1 path uses an
  incenter split with generalized barycentric first/second-ring formulas (the edge central
  ordinate still satisfies the CTo linear cross-boundary derivative condition). The legacy
  centroid `cloughTocherAt`/`cloughTocherControlSpan` path is left unchanged.
- **Range-restricted gradients.** For every face all 30 Bézier ordinates are kept inside
  `[min corner depth, max corner depth]` by tangent-bound projection followed by a deterministic
  active-set contraction toward the zero-gradient convex baseline (Schumaker & Speleers 2010,
  CAGD 27(3):245–261; Kosinka & Cashman 2015; Speleers 2010). No per-chart constant is used.
- **Cubic contouring.** Each micro-patch is contoured by analytic cubic roots on its edges; roots
  on a shared macro edge use one canonical Hermite edge cubic cache, so adjacent faces emit
  byte-identical crossing points (#151). Faces touching an exact-level TIN vertex use the same P1
  symbolic tie rule as `contourLevel` (including the #223 touching-only free vertex rule), which
  removes spurious tiny loops around exact-level soundings/plateaus. Out-of-level faces use cubic
  micro contours.
- **Integration.** `surface::SurfaceMethod::CloughTocher` (name `clough-tocher`, summary `c1-`) wraps
  the canonical scheduler mesh and heights when `--sched-local-relax` is on (same nodes/equal budget
  as the P1 arm); `StripBenchOptions::c1CloughTocher` makes the hidden bench contour the same
  scheduler mesh with `contourLevelC1`. Parameter hashes for canonical/tension did not move.

## Commands

Build and gates:

```sh
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release -j 8 --target leadline leadline_tests crossband_bench iso_quality
./build/release/leadline_tests
scripts/lint.sh src/interpolate/clough_tocher.cpp src/interpolate/clough_tocher.h \
  src/interpolate/c1_surface.cpp src/interpolate/c1_surface.h src/interpolate/c1_contour.cpp \
  src/densify.cpp src/densify.h src/validate/strip_bench.cpp src/validate/strip_bench.h \
  src/stage4_mesh.h src/params/param_schema.cpp tests/c1_surface_test.cpp tests/densify_test.cpp \
  tools/crossband_bench.cpp
```

JP44MONC hidden 10 m (`N = 0, 11, 12, 13`; replace `--variant canonical` with `--variant clough-tocher`
for the C1 arm):

```sh
DATA=/home/localadm/projects/leadline/data-local/crossband_typed_194
crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart --holdout 10 \
  --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 --sched-budget 16384 \
  --sched-need-gain 10 --variant {canonical|clough-tocher} --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot --holdout-records rec \
  --sched-placement-law N
iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 2 plot
iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --loops plot
```

GR4APP12 hidden 30 m (`N = 0, 11, 12, 13`; same variant swap):

```sh
crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart --holdout 30 \
  --sample-step 25 --densify-max-depth 0 --variant {canonical|clough-tocher} --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --plot-center 29788.2 35392.4 \
  --holdout-plot plot --holdout-records rec --sched-placement-law N
iso_quality --chart $DATA/GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 --worst 2 plot
iso_quality --chart $DATA/GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 --loops plot
```

Product x-rays (4096 points, canonical + local QP; `N = 0, 11, 12, 13`):

```sh
leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface clough-tocher \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law N
iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

Measured `local ref→rec` follows the #223/#228 convention: every 25 m along REF segments in
the plot window (inclusive, `ceil(L/25)+1` samples) to the nearest RECON segment; full-plot local
uses the fixed reference samples of `--holdout-records` (`dir=1`, identical population across arms).
A temporary `surface_probe`/`fold_probe` linked to the Release libraries measured source-contour
error, free-edge jumps, strip range and #065 wall/flat face diagnostics; they did not change the
pipeline.

## Proofs, tests and #065 status

- `tests/c1_surface_test.cpp` (3 tests): exact vertex error `<1e-9`; exact source-contour values
  `<1e-9` along sampled contour edges; tangent component zero `<1e-7`; crease gradient jump
  `>1e-6`; free-edge value jump `<1e-8` and gradient jump `<1e-8`; control span inside corner range
  `±1e-9`; deterministic `cornerGrad`/contour bytes; #151 invariants (dangling/land 0) on the
  fixture levels. Release `leadline_tests`: 598 passed, 0 failed; Debug `ctest`: 3/3 passed
  (`leadline_tests`, `s57_slcons_filter`, `gallery_profile_parity`); `scripts/lint.sh` on all changed
  files passes (clang-format, cppcheck, lizard).
- `tests/param_schema_test.cpp` keeps canonical hash `fd3d759cf45d9854` and tension hash
  `1ca5e29abb91d0cf` unchanged; `tests/densify_test.cpp` checks the 5-method registry and the
  default `tension`. P1/default `contourLevel` and `.iso` writing are untouched.
- Real-site probe (same canonical surface + C1, modes 0/11/12/13):

| site | mode | vertex err | control range over | strip faces / max over / violating | source-contour max err (samples) | contour tangent max | crease grad jump | free-edge value / grad jump | hidden raw #151 dangling / land |
|---|---:|---:|---:|---|---:|---:|---:|---|---|
| JP44 h10 | 0/11/12/13 | 0 | 2.06e-11 | 59 359–59 361 / 1.36e-12 / 0 | 1.52e-12 (41 686) | 1.02e-16 | 5.25e-5 | 6.38e-12 / 5.6e-16 | 0 / 14 |
| GR4 h30 | 0/11/12/13 | 0 | 2.15e-10 | 111 165–111 167 / 1.03e-11 / 0 | 1.37e-7 (131 219) | 2.78e-14 | 2.58e-3 | 1.22e-7 / 6.0e-12 | 0 / 0 |

  Strip check = faces whose three corner depths lie within one charted rung interval (`[5,20]` or
  `[20,50]` ladder interval), control span against that interval; zero violations. P1 hidden JP44
  raw `isobath_on_land` baseline is 7; the C1 curved raw reconstruction crosses land on 14 segments
  because the hidden bench contours without the LNDARE mask. Every product/xray run and the
  unit test with the mask report `dangling_interior_ends=0 isobath_on_land=0`.
- **#065 free-edge folds explained/removed.** Historical #065: 14/100 EMODnet tiles, worst 8.88 m,
  dihedral 155.9°. On the current base chart GR4APP12 the raw legacy CT surface itself is C1 across
  free edges (`max value jump 1.81e-11 m`, `max gradient jump 3.8e-16`), while
  `geomorphDepthAt`/`surfaceDiagnostics` reports free-edge folds up to `50.0 m` (wall-involved
  `16 594` edges worst `50.0 m`; flat-face silence `7 517` edges worst `4.01 m`; all other free
  edges `0.0 m`). On the wall fixture `enc_us5ny1cm_wall_sub.chart`: pure CT jump `4.7e-13 m`,
  wrapper folds `4.20 m` on `48` wall-involved free edges and `0.0004 m` on `27` flat edges; on the
  no-wall fixture pure CT `3.9e-13 m`, wrapper flat-edge fold `0.0065 m`. The folds are therefore
  the `anisoEstimateAt` wrapper switching faces to P1 `wallBaryDepth` or flat-face silence, not
  the CT formula. The C1 path evaluates one consistent CT patch on every face (no wall/flat
  wrapper): free-edge value/gradient jumps are `1.56e-11 m / 2.2e-16` on GR4APP12, `1.8e-12 / 1.1e-16`
  on the wall fixture and `5.8e-13 / 3.6e-15` on the no-wall fixture — no free-edge fold
  (threshold 0.02 m). The wall side-double display depth is outside this product path; wall
  constraints separate sectors but do not substitute dry-side depths.

## Hidden-isobath comparison: P1/local-relax vs C1 (same nodes, equal budget)

All arms insert exactly `16 384` (JP44) or `32 768` (GR4) points; forced counts are identical
across surfaces: JP44 `0/0/14/14` for modes `0/11/12/13`, GR4 `0/0/0/0`. `recon_br` is the
bench's full-chart bracketed deviation; `n` changes between surfaces because C1 curved contours
produce more reconstruction segments (instrument caveat in `MECHANISM_AUDIT.md`). Crop local is
the plot-window REF→RECON sample; full local is the fixed `--holdout-records` population.

### JP44MONC hidden 10 m (`--sched-budget 16384`)

| surface | mode | forced | crop unexc50 / maxUnexc10 | crop loops | crop local mean / p95 / max (m) | full local mean / p95 / max (m) | `recon_br` n / mean / p95 (m) | worst crop turn site |
|---|---:|---:|---|---:|---|---|---|---|---|
| P1 | 0 | 0 | 1 / 76.54° | 0 | 201.472 / 416.993 / 513.315 | 117.063 / 363.301 / 807.780 | 3953 / 144.375 / 520.758 | 76.54° at (9023.036,10066.717) |
| P1 | 11 | 0 | 1 / 76.54° | 0 | 201.472 / 416.993 / 513.315 | 117.076 / 363.301 / 807.780 | 3955 / 144.307 / 520.758 | same |
| P1 | 12 | 14 | **0 / 0.00° PASS** | 0 | 202.829 / 426.670 / 511.570 | 117.079 / 367.780 / 807.780 | 3961 / 144.221 / 519.584 | 42.05° at (9518.495,9514.559) |
| P1 | 13 | 14 | **0 / 0.00° PASS** | 0 | 202.829 / 426.670 / 511.570 | 117.093 / 367.777 / 807.780 | 3963 / 144.153 / 519.584 | same |
| C1 | 0 | 0 | 3 / 98.03° | 0 | 202.177 / 417.162 / 513.315 | 112.386 / 352.949 / 808.471 | 4867 / 132.980 / 504.767 | 98.03° at (11079.344,14340.421) |
| C1 | 11 | 0 | 3 / 98.03° | 0 | 202.177 / 417.162 / 513.315 | 112.497 / 352.949 / 808.471 | 4878 / 132.856 / 504.767 | same |
| C1 | 12 | 14 | 5 / **166.87°** | 0 | 203.489 / 426.300 / 511.570 | 112.171 / 359.756 / 808.471 | 4877 / 132.509 / 504.767 | 166.87° at (11126.602,11792.809) near check sounding |
| C1 | 13 | 14 | 5 / **166.87°** | 0 | 203.489 / 426.300 / 511.570 | 112.282 / 359.756 / 808.471 | 4888 / 132.386 / 500.827 | same |

C1 improves the fixed-population full local mean/p95 at every mode (N0 117.1→112.4 / 363.3→352.9 m)
and lowers `recon_br` mean/p95 (144.4→133.0 / 520.8→504.8 m), but the crop shape turns are worse:
P1 modes 0/11 have 76.54° at the #223 site while C1 has 98.03° at a different site. Worse for the
#232 arm: the P1 mode-12/13 check-corner fix does **not** transfer to C1. The mode-12 forced point
at (11118.34,11817.40) creates a V-shaped C1 contour through (11126.84,11792.09) and
(11114.32,11813.25): 166.87° at (11126.602,11792.809) near the check sounding, versus the P1 PASS
(0.00° unexcused, max turn 42.05°). The literal check sounding (11136.15,11839.27) still connects
to the forced point, but the new C1 turn sits 47 m away on the same contour.

### GR4APP12 hidden 30 m (≤50 m strip, `--sched-budget 32768`)

CLI plot window is the 1600 m crop; the larger/full plots need the temporary full-plot lab, so
this table reports the frozen crop and full-chart instruments. Crop local uses all plot-window
segments (`n=322`); full local uses the fixed `--holdout-records` population (`n=13 382`).

| surface | mode | forced | crop unexc50 / maxUnexc10 | crop loops | crop local mean / p95 / max (m) | full local mean / p95 / max (m) | `recon_br` n / mean / p95 (m) | worst crop turn site |
|---|---:|---:|---|---:|---|---|---|---|
| P1 | 0 | 0 | 1 / 62.90° | 0 | 15.698 / 34.274 / 132.506 | 22.569 / 72.042 / 286.378 | 21792 / 130.635 / 628.749 | 62.90° at (29177.626,36008.627) |
| P1 | 11 | 0 | 1 / 62.90° | 0 | 15.698 / 34.274 / 132.506 | 22.540 / 71.933 / 286.378 | 21780 / 130.700 / 628.749 | same |
| P1 | 12 | 0 | 1 / 62.90° | 0 | 15.698 / 34.274 / 132.506 | 22.569 / 72.042 / 286.378 | 21792 / 130.635 / 628.749 | same |
| P1 | 13 | 0 | 1 / 62.90° | 0 | 15.698 / 34.274 / 132.506 | 22.540 / 71.933 / 286.378 | 21780 / 130.700 / 628.749 | same |
| C1 | 0 | 0 | 1 / 58.65° | 0 | 14.988 / 37.015 / 149.678 | 22.425 / 71.013 / 279.718 | 38327 / 137.125 / 695.152 | 58.65° at (29822.705,35320.397) |
| C1 | 11 | 0 | 1 / 58.65° | 0 | 14.988 / 37.015 / 149.678 | 22.382 / 70.948 / 279.718 | 38301 / 137.209 / 695.896 | same |
| C1 | 12 | 0 | 1 / 58.65° | 0 | 14.988 / 37.015 / 149.678 | 22.425 / 71.013 / 279.718 | 38327 / 137.125 / 695.152 | same |
| C1 | 13 | 0 | 1 / 58.65° | 0 | 14.988 / 37.015 / 149.678 | 22.382 / 70.948 / 279.718 | 38301 / 137.209 / 695.896 | same |

On GR4 h30 forced=0, so mode 12 is bit-identical to mode 0 and mode 13 to mode 11 on every
distance/turn instrument (only C1 range stats in the logs reflect tiny scheduler differences).
C1 moves crop local mean down (15.70→14.99 m) and full mean/p95/max down
(22.57→22.43 / 72.04→71.01 / 286.38→279.72 m), but worsens crop p95/max (34.27→37.02 /
132.51→149.68 m) and full `recon_br` mean/p95 (130.64→137.13 / 628.75→695.15 m); crop
unexc50 and loops are unchanged and crop worst turn improves 62.90→58.65°. Mode 11/13 vs
mode 0 has the same direction on both surfaces (full local slightly better, `recon_br` mean
slightly worse), so the P1 ordering/verdict is preserved on this strip. (GR4 hidden 100 m,
level >50 m and outside this ticket's `≤50 m` constraint, was not rerun.)

## Product x-rays (4096 points, canonical + local QP, full chart)

`unexcused` / `loops` / `unsupported` / `level_mark` / `degenerate_segs` are the #207 `iso_quality`
whole-file counts. P1 values are from the frozen #228 commands reproduced on this branch; C1 uses the
same commands with `--surface clough-tocher`.

| chart | surface | mode | segs | unexcused | loops | unsupported | level_mark | deg segs | max unexc turn (site) | #151 dangling/land |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|---|
| GR4APP12 | P1 | 0–13 | 360 088 | 9 498 | 774 | 2 | 2 | 857 | 173.4° (14630.1,28916.6) | 0/0 |
| GR4APP12 | C1 | 0–13 | 775 242 | **9 680 (+188)** | 774 | 2 | 2 | 980 | 174.9° (6618.3,10621.1) | 0/0 |
| JP44MONC | P1 | 0 | 24 607 | 1 477 | 177 | 28 | 19 | 791 | 175.7° | 0/0 |
| JP44MONC | P1 | 11 | 24 617 | 1 471 (−6) | 177 | 28 | 19 | 791 | 175.7° | 0/0 |
| JP44MONC | P1 | 12 | 24 608 | 1 470 (−7) | 177 | 28 | 19 | 792 | 175.7° | 0/0 |
| JP44MONC | P1 | 13 | 24 618 | 1 465 (−12) | 177 | 28 | 19 | 792 | 175.7° | 0/0 |
| JP44MONC | C1 | 0 | 49 925 | **1 258 (−219)** | 177 | 28 | 19 | 795 | 171.9° (4122.3,27407.3) | 0/0 |
| JP44MONC | C1 | 11 | 49 938 | 1 279 (+21 vs C1 N0) | 177 | 28 | 19 | 795 | 171.9° | 0/0 |
| JP44MONC | C1 | 12 | 49 926 | 1 253 (−5) | 177 | 28 | 19 | 796 | 171.9° | 0/0 |
| JP44MONC | C1 | 13 | 49 939 | 1 273 (+15) | 177 | 28 | 19 | 795 | 171.9° | 0/0 |

C1 x-ray: GR4APP12 is worse on unexcused breaks by +188 (outside the #231 chord noise floor
−55…+75), while JP44MONC is lower than P1 by −219; all C1 loops/unsupported/level_mark are
unchanged and every C1 run reports #151 `0/0`. The placement-law ordering flips sign on JP44 xray:
mode 11/13 improve P1 (−6/−12) but worsen C1 (+21/+15 vs C1 mode 0); mode 12 is −7 on P1 and −5
on C1 (all differences inside the noise floor except the surface-level P1→C1 shift). GR4APP12
xray is the same across modes on both surfaces (forced=0, and mode 11 selects no changed
accepted point in this product run).

## Verdict — does the answer differ from P1/local-relax?

**The C1 surface prototype works and its invariants are clean, but it is not a drop-in replacement
for the P1 surface in the placement-law experiment: the #228 conclusions change on JP44 and the
product x-ray order changes sign, while GR4 hidden 30 m (forced=0) keeps the P1 ordering.**

- **Surface properties:** C1 inside strips, exact source contour edges (tangential derivative
  ≤2.8e-14, value error 1.5e-12/1.4e-7 m from floating evaluation), range-restricted control hull
  inside the face corner range (≤2.2e-10 m, zero violations on 59 k/111 k faces whose corners lie
  in one charted strip), deterministic, #151 0/0 on xray/product and unit fixture. All historical
  #065 free-edge folds are explained by the `geomorphDepthAt` wall/flat wrapper and are absent in
  the consistent C1 CT path (free-edge jump ≤1.2e-7 m and gradient jump ≤6e-12).
- **P1 vs C1 hidden comparison:** C1 improves fixed-population full-chart `ref→rec` on both sites
  (JP44 mean 117.1→112.4 m, GR4 22.57→22.43 m) and full `recon_br` on JP44 (144.4→133.0 m), but
  worsens JP44 crop turns (`unexc50` 1→3, max 76.5→98.0°) and GR4 crop local p95/max plus
  full `recon_br` (130.6→137.1 m). The instruments disagree because C1 contours have more
  curved segments and the `recon_br` sample count changes; both directions must be reported.
- **Placement-law answer changes:** on P1 JP44 hidden, mode 12/13 fix the check corner and PASS
  (`unexc50=0`, max 42.05°). On C1 mode 12/13 are worse than mode 0/11 in the crop
  (`unexc50=5`, max 166.87° at (11126.6,11792.8) near the forced/check site); the P1 forced-plateau
  placement does not carry over to the C1 response. On JP44 xray mode 11/13 likewise change from
  slight wins (P1) to losses versus C1 mode 0. On GR4 hidden 30 m, forced=0 makes mode 12=0 and
  mode 13=11 on both surfaces and the ordering is the same (mode 11/13 slightly better full local,
  slightly worse `recon_br` mean).
- **Decision/limits:** keep C1 opt-in only; product default remains `tension`, scheduler default
  remains mode 0, and `.iso` is unchanged. Non-negligible limitations: C1 zones touching an
  exact-level TIN vertex use the P1 contour for exact symbolic ties (cubic contour is suppressed on
  those faces); only single-branch/4–6 crossing micro pairing is implemented (no closed interior
  contour loop within a micro patch); range strip verification covers faces wholly inside one
  charted rung interval; raw hidden JP44 reconstruction still crosses unmasked land on 14 segments
  vs P1's 7 (masked product runs are 0/0); the #232 forced plateau vertex plus C1 creates a new
  near-check V-turn; and C1 outputs ~1.5–2× the `recon_br` segment count / large `.iso` (~85 MB
  GR4APP12 xray here). Promoting C1 would require a fresh blind hold-out and a decision on whether
  the placement laws are re-tuned for the C1 response.
