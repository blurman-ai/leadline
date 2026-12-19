# C1_BASE_QUALITY — #229 base C1 Clough–Tocher crop/full/x-ray diagnosis and opt-in fixes

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Worktree branch `bb/229-c1-base-quality-crop-turns-hidden-30-m-and-x-thr_4c9ivrm3xf`;
> base `origin/master` `f40cb2f`. Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Product default remains `--surface tension` and `--sched-placement-law 0`; P1 and C1 default mode 0 are
> unchanged/bit-identical. New code is opt-in behind `--c1-variant`, `--c1-exact-opposite-cubic`,
> `--c1-micro-pair-fix`, `--c1-bridge-constrained`. The `.iso` format and parameter-schema hashes did not change.

## Verdict

C1 mode 0's crop turns are a contouring/extraction problem, not a P1/C1 height or C1-formula failure:

1. **Exact-level opposite-edge contamination (main JP44 98.03° cause).** `buildExactFaces` put all three edges of
   any face touching an exact-level vertex into `p1Edges`, including the edge *opposite* the exact vertex. A
   non-exact neighbor then used the P1 linear root on that shared edge even though its own cubic edge zero was
   elsewhere. JP44 face `33256` (huge zero-gradient triangle) was forced to P1 roots
   `(10979.524,14340.338)` and `(11025.887,14242.081)` while its cubic surface has a small smooth arc near
   `(11060,14330)`; the chord from the wrong root to the spoke crossing made the 98.03°/78.41° lobe.
   `--c1-exact-opposite-cubic` uses canonical cubic edge roots for edges opposite exact vertices but keeps P1
   symbolic ties on edges incident to exact-level vertices.
2. **Micro-patch crossing pairing (GR3 x-ray #151 and spurious turns).** `emitMicroSegments` paired crossings in
   vector order, which is not perimeter order when the canonical edge root direction is reversed, and skipped
   a two-crossing patch when the center and boundary midpoint had the same side. C1 mode 0 already had
   `dangling_interior_ends=14` on GR3 product x-ray and `4` more on the pre-bridge GR4 x-ray run. Sorting by
   perimeter `s`, keeping only transverse roots (sign change across the crossing), and emitting the unique
   chord for a two-crossing patch fixes those cases; `--c1-micro-pair-fix` also leaves all source-contour, crease
   and range proofs intact.
3. **Constrained unequal-depth edges (remaining GR3/GR4 dangling).** Some constrained non-wall edges have
   unequal endpoint depths (e.g. GR3 vertex `29895` z20 to `15956` z10). C1 mode 0 separated sectors across them
   with no crease reason, so the two faces had different edge cubics and contour endpoints terminated in open
   water. `--c1-bridge-constrained` shares one C1 sector across constrained non-wall edges whose endpoint depths
   differ; equal-depth source contours still keep separate sectors and the crease. Combined with (1) and (2),
   all three product x-rays report `dangling_interior_ends=0 isobath_on_land=0`.
4. **GR4 h30 crop/h30-h100 `recon_br` residual is intrinsic to exact bent source contours.** In the GR4 crop
   worst faces (e.g. face `12873`, vertices z=`[20,100,20]` at `(28981.296,35726.451)`,
   `(28896.769,35777.190)`, `(28968.620,35692.632)`) every corner has **two** incident constrained equal-depth
   edges. Exact reproduction of two non-collinear straight contour edges by one C1 cubic forces the corner
   gradient to zero; `projectContourTangents` therefore sets all three gradients to zero before range
   restriction. The zero-gradient CT patch has smoothstep edge cubics, not P1 linear edges: P1 crossings
   `(28970.730,35732.793)` / `(28959.638,35703.202)` move to C1 roots
   `(28962.610,35737.667)` / `(28952.736,35711.325)` (10–13 m). This moves the hidden-30 reconstruction
   locally at the crop edge; crop mean still improves (`14.988` vs `15.698` m) and with the fixes p95 reaches
   P1 (`34.225` vs `34.274`), but crop max (`149.678` vs `132.506@(28998.203,35758.166)`) and full `recon_br`
   mean/p95 (`137.020/692.187` vs `130.635/628.749` m) stay worse. The same zero-gradient effect at bent
   contour vertices and the remaining fixed-chart C1/P1 edge-cubic differences explain GR4 h100's mixed result.
5. **Range restriction and gradient evidence.** Baseline `clampTangentBounds` (12 cyclic projections) did not
   converge on near-collinear equal-depth edges/local extrema, and `faceContractionFactor` returns
   `alpha=(hi-base)/(val-base)=0` whenever a control's zero-gradient base is already at the face bound and the
   gradient pushes it out; `scaleFaceSectors` then sets all three corners of that face's sectors to zero.
   Controlled probes: JP44 face `33256` v0 (local minimum) raw world gradient `0.000619` → cyclic clamp
   `7.8e-51`; v2 raw `0.00115` → final `0` from an exact-neighbor face zero-alpha; GR4 crop face `12873` has
   zero gradients already from the bent-contour projection. A no-range diagnostic contour on face `33256`
   shows a 116 m bulge from the P1 segment (zero-gradient CT is not P1; incenter/centroid/circumcenter splits
   all keep an 84–116 m bulge and only change the interior value at the lobe point from `-0.0124` to
   `-0.0101`/`-0.0060` m because the boundary edge cubic roots decide the bulge).
   `--c1-variant 1` replaces the cyclic clamp with exact 2-D projection onto all incident edge tangent bounds
   and contracts only the corner(s) pushing the worst control outward; range-ring/iterations drop from
   `4831/3501` to `454/393` on JP44 and `12488/9826` to `466/396` on GR4 h30, with range over `≤4.7e-13` m.
   It reduces JP44 crop max 98→82° in isolation, but on product x-rays it improves JP44 (`1216→1188`) and
   worsens GR3/GR4 (`9829→10046`, `9513→9624`) and GR4 h30 `recon_br` (`137.020→137.162`), so it stays an
   opt-in diagnostic variant, not the recommended fix.
6. **Contour subdivision probe (not committed).** A temporary Newton-projection subdivision of cubic
   micro-patch chords lowered the JP44 face-`33256` chord turn but did not remove the surface lobe and worsened
   JP44 `recon_br` p95 (`504.8→527.8` m); it was removed after the exact-edge/root fixes. The measured 98.03°
   on mode 0 was a combination of the wrong boundary root (1) and one chord per micro-patch; (1)+(2) reduce
   the JP44 crop max to 60.92° and local mean 202.177→197.586 m without resampling hacks.

Recommended opt-in variant for continuation:
`--c1-exact-opposite-cubic --c1-micro-pair-fix --c1-bridge-constrained` (mode 0 surface + fixed contouring
and constrained-edge sectors; called **fix0** below). It beats C1 mode 0 and matches/beats P1 on the product
x-rays (JP44 −261, GR3 −988, GR4 +15 unexcused vs P1; all inside/at the favorable side of the #231 ±55…75 noise
floor except GR3 which is far better), and improves JP44 hidden crop/full outputs. It still loses to P1 on
GR4 hidden crop max/`recon_br` by the intrinsic bent-contour zero-gradient mechanism in item 4.

## Commands

Release build and tests:

```sh
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release -j 8 --target leadline leadline_tests crossband_bench iso_quality
./build/release/leadline_tests
```

Hidden-isobath sites (swap `--variant canonical` for `--variant clough-tocher` for C1; add
`--c1-exact-opposite-cubic --c1-micro-pair-fix --c1-bridge-constrained` for fix0, and `--c1-variant 1` for
fix1):

```sh
DATA=/home/localadm/projects/leadline/data-local/crossband_typed_194
crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart --holdout 10 \
  --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 --sched-budget 16384 \
  --sched-need-gain 10 --variant clough-tocher --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --sched-placement-law 0 \
  [--c1-exact-opposite-cubic --c1-micro-pair-fix --c1-bridge-constrained | --c1-variant 1 ...] \
  --holdout-plot plot --holdout-records rec
iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --worst 2 plot
iso_quality --chart $DATA/JP44MONC.chart --holdout 10 \
  --bbox 7136.15,7839.27,15136.15,15839.27 --loops plot

crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart --holdout 30 \
  --sample-step 25 --densify-max-depth 0 --variant clough-tocher --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --plot-center 29788.2 35392.4 \
  --holdout-plot plot --holdout-records rec --sched-placement-law 0 [flags]
iso_quality --chart $DATA/GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 --worst 2 plot
iso_quality --chart $DATA/GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 --loops plot

# GR4 hidden 100 m: holdout 100, plot-center 30807.4357 36365.4212,
# crop bbox 26807.4357,32365.4212,34807.4357,40365.4212
```

Product x-rays (4096 points, canonical + local QP):

```sh
leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface clough-tocher \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law 0 \
  [--c1-exact-opposite-cubic --c1-micro-pair-fix --c1-bridge-constrained | --c1-variant 1 ...]
iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

Local crop numbers in the tables are 25 m REF→RECON samples in the plot window (`plot` PLAN segments; the
same population as C1_ARM); full local is fixed `--holdout-records` `dir=1` rows. Full-chart `unexc50`/loops
were measured from temporary full REF/RECON plot dumps of the same meshes (`/tmp/opencode/fullplot`); these
temporary lab probes are not committed. Real-site surface proofs used temporary `proofprobe` linked to the
Release libraries with the final flags.

## Hidden-isobath measurements (all fixed-population full metrics; equal inserted budget per site)

`recon_br` includes its arm-dependent sample count because C1 emits more segments; local full has fixed
`n=10 586` (JP44), `13 382` (GR4 h30), `18 410` (GR4 h100). Crop and full loops are closed components.

### JP44MONC hidden 10 m (`--sched-budget 16384`)

| surface | mode | `recon_br` n / mean / p95 (m) | full local mean / p95 / max (m) | crop local mean / p95 / max (m) | crop unexc50 / maxUnexc10 / loops | full unexc50 / maxUnexc10 / loops | worst crop turn |
|---|---|---:|---|---|---|---|---|
| P1 | 0 | 3953 / 144.375 / 520.758 | 117.063 / 363.301 / 807.780 | 201.472 / 416.993 / 513.315 | 1 / 76.54° / 0 | 106 / 160.69° / 20 | 76.54° at (9023.036,10066.717) |
| C1 base | 0 | 4867 / 132.980 / 504.767 | 112.386 / 352.949 / 808.471 | 202.177 / 417.162 / 513.315 | 3 / 98.03° / 0 | 72 / 169.70° / 20 | 98.03° at (11079.344,14340.421) |
| C1 fix0 | 0 + 3 fixes | 4861 / 132.322 / 504.767 | 111.997 / 351.726 / 808.471 | 197.586 / 417.162 / 507.753 | 2 / 60.92° / 0 | 69 / 168.11° / 20 | 60.92° at (9025.163,10064.979) |
| C1 fix1 | 1 + 3 fixes | 4852 / 132.655 / 500.827 | 112.853 / 354.667 / 808.471 | 201.844 / 417.247 / 449.637 | 1 / 87.51° / 0 | 68 / 170.67° / 20 | 87.51° at (9022.609,10067.196) |
| extra | 1 only | 4858 / 133.422 / 500.827 | — (crop 203.283 / 418.683 / 513.315) | — | 3 / 82.12° / 0 | — | 82.12° at (11085.719,14345.508) |

Fix0 removes the face-33256 lobe (98.03°→60.92°), lowers crop local mean 202.177→197.586 m and max
513.315→507.753 m, improves full local mean/p95, and keeps the remaining exact-level-sounding corners
(60.92° at the #223 site; 50.89° at the check sounding `(11135.658,11842.568)`; the check-sounding turn is
mostly sampling phase on the same shared corner as P1 — identical nearby segments had P1 46.64°).

### GR4APP12 hidden 30 m (`--sched-budget 32768`)

| surface | mode | `recon_br` n / mean / p95 (m) | full local mean / p95 / max (m) | crop local mean / p95 / max (m) | crop unexc50 / maxUnexc10 / loops | full unexc50 / maxUnexc10 / loops | worst crop turn |
|---|---|---:|---|---|---|---|---|
| P1 | 0 | 21792 / 130.635 / 628.749 | 22.569 / 72.042 / 286.378 | 15.698 / 34.274 / 132.506 | 1 / 62.90° / 0 | 289 / 146.30° / 27 | 62.90° at (29177.626,36008.627) |
| C1 base | 0 | 38327 / 137.125 / 695.152 | 22.425 / 71.013 / 279.718 | 14.988 / 37.015 / 149.678 | 1 / 58.65° / 0 | 252 / 180.00° / 27 | 58.65° at (29822.705,35320.397) |
| C1 fix0 | 0 + 3 fixes | 38322 / 137.020 / 692.187 | 22.441 / 71.013 / 279.718 | 14.939 / 34.225 / 149.678 | 1 / 55.40° / 0 | 227 / 180.00° / 27 | 55.40° at (29823.872,35320.261) |
| C1 fix1 | 1 + 3 fixes | 38366 / 137.162 / 695.152 | 22.550 / 71.650 / 279.718 | 14.880 / 34.225 / 149.678 | 1 / 50.62° / 0 | 227 / 127.39° / 28 | 50.62° at (29824.615,35320.175) |
| extra | 1 only | 38365 / 137.084 / 693.205 | — | crop 14.932 / 37.015 / 149.678 | 0 / 0.00° / 0 | — | 52.37° at (29565.937,35406.195) |

Crop local worst sample (all C1 rows): `149.678 m` at `(28998.203,35758.166)` (P1 `132.506 m` at
`(28991.852,35775.075)`), in the all-zero-gradient face `12873` described in Verdict item 4. Fix0 lifts crop
p95 to P1 parity (`34.225` vs `34.274`), improves crop unexcused count to 0 in mode 1, and improves full
`unexc50` 252→227, but leaves the bent-contour geometry penalty (`recon_br` +6.39 m mean, crop max +17.17 m).

### GR4APP12 hidden 100 m (`--sched-budget 32768`)

| surface | mode | `recon_br` n / mean / p95 (m) | full local mean / p95 / max (m) | crop local mean / p95 / max (m) | crop unexc50 / maxUnexc10 / loops | full unexc50 / maxUnexc10 / loops | worst crop turn |
|---|---|---:|---|---|---|---|---|
| P1 | 0 | 10652 / 93.264 / 242.251 | 99.835 / 269.808 / 523.764 | 75.725 / 204.083 / 285.454 | 2 / 62.35° / 0 | 34 / 153.85° / 11 | 71.14° at (31654.874,36270.201) |
| C1 base | 0 | 16297 / 93.094 / 243.019 | 99.669 / 271.115 / 522.566 | 78.185 / 207.958 / 295.115 | 2 / 60.45° / 0 | 23 / 179.98° / 11 | 60.45° at (27605.468,34868.058) |
| C1 fix0 | 0 + 3 fixes | 16297 / 93.093 / 243.019 | 99.628 / 271.073 / 522.566 | 78.184 / 207.958 / 295.115 | 3 / 60.45° / 0 | 22 / 179.98° / 11 | 60.45° at (27605.468,34868.058) |
| C1 fix1 | 1 + 3 fixes | 16326 / 92.911 / 243.207 | 100.478 / 274.164 / 531.941 | 78.733 / 212.593 / 284.544 | 2 / 74.43° / 0 | 17 / 147.96° / 11 | 74.43° at (28893.700,35271.163) |

GR4 h100 is mixed: fix0 improves full local mean and full unexc50 slightly, loses crop local mean/p95/max
(`75.7/204.1/285.5` P1 vs `78.2/208.0/295.1` m) and `recon_br` p95 by 0.77 m; fix1 improves `recon_br` mean
(`93.094→92.911`) and full unexc, then loses crop mean. The crop deformation is again the zero-gradient bent
source-contour mechanism; `raw iso` crop differences P1→fix0 are mean 6.96 / p95 21.89 / max 42.00 m
(worst `(30586.96,37859.16)`), while C1 baseline→fix0 diff is only 0.00 / 0.00 / 0.24 m.

## Product x-rays (4096 points, canonical + local QP; full chart `.iso`)

`unexcused`, `loops`, `unsupported`/`level_mark`, `deg segs` are the #207 whole-file counts. `#151` is
`dangling_interior_ends / isobath_on_land`.

| chart | surface | segs | unexcused | loops | unsup / mark | deg segs | max unexc turn (site) | #151 |
|---|---|---:|---:|---:|---:|---:|---|---|
| JP44MONC | P1 | 24607 | 1477 | 177 | 28 / 19 | 791 | 175.7° (39355.2,25024.7) | 0 / 0 |
| JP44MONC | C1 base | 49925 | 1258 | 177 | 28 / 19 | 795 | 171.9° (4122.3,27407.3) | 0 / 0 |
| JP44MONC | C1 fix0 | 49918 | **1216** | 176 | 27 / 19 | 798 | 171.9° (4122.3,27407.3) | 0 / 0 |
| JP44MONC | C1 fix1 | 49930 | **1188** | 176 | 27 / 19 | 818 | 158.0° (4788.0,27418.1) | 0 / 0 |
| GR3CFQQK | P1 | 584260 | 10817 | 1034 | 47 / 3 | 3102 | 167.7° (72766.0,32889.0) | 0 / 0 |
| GR3CFQQK | C1 base | 1217250 | 10486 | 1033 | 47 / 3 | 3201 | 164.9° (43282.6,110395.5) | **14** / 0 |
| GR3CFQQK | C1 fix0 | 1217019 | **9829** | 1034 | 47 / 3 | 3207 | 157.0° (35057.1,49446.7) | 0 / 0 |
| GR3CFQQK | C1 fix1 | 1216849 | **10046** | 1034 | 47 / 3 | 3207 | 161.6° (78514.2,28560.3) | 0 / 0 |
| GR4APP12 | P1 | 360088 | 9498 | 774 | 2 / 2 | 857 | 173.4° (14630.1,28916.6) | 0 / 0 |
| GR4APP12 | C1 base | 775242 | 9680 | 774 | 2 / 2 | 980 | 174.9° (6618.3,10621.1) | 0 / 0 |
| GR4APP12 | C1 fix0 | 774758 | **9513** | 774 | 2 / 2 | 975 | 171.4° (33572.4,43748.8) | 0 / 0 |
| GR4APP12 | C1 fix1 | 774629 | **9624** | 774 | 2 / 2 | 977 | 171.4° (33572.4,43748.8) | 0 / 0 |

### Stage ablation on product x-rays (unexcused; #151 dangling)

| fix applied | JP44 | GR3 | GR4 |
|---|---|---|---|
| C1 base | 1258 (0) | 10486 (14) | 9680 (0) |
| + `--c1-exact-opposite-cubic` | 1185 (0) | 10089 (14) | 9585 (0) |
| + `--c1-micro-pair-fix` | 1185 (0) | 10088 (4) | 9585 (0) |
| + `--c1-bridge-constrained` (fix0) | 1216 (0) | 9829 (0) | 9513 (0) |
| fix0 + `--c1-variant 1` (fix1) | 1188 (0) | 10046 (0) | 9624 (0) |

The exact-opposite fix is the largest JP44 gain; the pairing fix clears GR3/GR4 non-constrained dangling and
the constrained-edge bridge clears the remaining GR3 dangling while cutting GR3 unexcused by 657 vs base. On
GR4, fix0 is +15 vs P1 (inside the #231 chord-vertex noise floor) and −167 vs C1 base. `--c1-variant 1` stays
opt-in because it helps JP44 but loses GR3/GR4 x-ray and GR4 h30 `recon_br`.

## Proofs on real sites (fix0 / fix1; temporary `proofprobe` same canonical mesh)

| site / variant | vertex err | source-contour err (samples) | tangent component | crease grad jump | free-edge value / grad jump | face-corner control over / violating faces | strip faces / strip over | range ring / iter | deterministic |
|---|---:|---:|---:|---:|---|---:|---:|---:|---:|
| JP44 h10 fix0 | 0 | 5.36e-12 (78 802) | 1.1e-21 | 0.183 | 6.38e-12 / 2.6e-16 | 2.06e-11 / 0 | 59 359 / 0 | 4149 / 3046 | yes |
| JP44 h10 fix1 | 0 | 5.36e-12 (78 802) | 1.6e-21 | 0.183 | 6.35e-12 / 7.3e-15 | 4.73e-13 / 0 | 59 359 / 0 | 365 / 323 | yes |
| GR4 h30 fix0 | 0 | 2.73e-07 (274 468) | 2.8e-20 | 4.66 | 1.22e-07 / 6.0e-12 | 2.15e-10 / 0 | 111 165 / 0 | 12 424 / 9631 | yes |
| GR4 h30 fix1 | 0 | 2.73e-07 (274 468) | 6.8e-20 | 4.66 | 1.22e-07 / 6.0e-12 | 5.91e-12 / 0 | 111 165 / 0 | 457 / 383 | yes |
| GR4 h100 fix0 | 0 | 2.73e-07 (260 451) | 2.8e-20 | 4.66 | 1.22e-07 / 6.0e-12 | 2.21e-10 / 0 | 105 393 / 0 | 12 039 / 9270 | yes |

Jumps are world gradient units (m/m); strip faces are faces whose corner depths lie in one charted rung
interval. Unit test `tests/c1_surface_test.cpp:c1_surface_opt_in_variants_preserve_proofs_and_change_contours_selectively`
covers all modes/flags on the analytic fixture: every variant reproduces vertices and exact source contours
(`<1e-9`), keeps every Bézier ordinate inside its face corner range (`±1e-9`), preserves the contour crease
(`>1e-6`), free-edge C1 continuity (`<1e-8`), determinism and #151 (`0/0`); mode 1/exact-opposite/micro-pair/
combined change the contour at ≥1 densified level (positive controls), `bridge` does not change the fixture
(which has no unequal-depth constrained edge) and mode 1 uses fewer range iterations than baseline (negative/
regression controls).

Checks: `scripts/lint.sh` on all changed files passes (clang-format, cppcheck, lizard); `scripts/archcheck_gate.sh`
passes physical design; Release `leadline_tests` **607 passed, 0 failed, 0 check failure(s)**; Debug `ctest`
**3/3 passed** (`leadline_tests`, `s57_slcons_filter`, `gallery_profile_parity`); default C1 mode 0 JP44 x-ray
re-check reproduces `49925` segments / `1258` unexcused / `0/0`.

## What remains

- GR4 hidden 30/100 m and possible low-depth strips still carry the unavoidable zero-gradient patch at bent
  source-contour vertices required by exact straight source contours with a C1 cubic; a future variant would
  need either a different C1 element/source-contour representation (not weaken exactness) or accept a P1-like
  boundary-edge blend that drops C1 exact contour reproduction. Do not re-tune range constants per chart.
- The optional gradient exact-clamp/targeted contraction (`--c1-variant 1`) is bounds-preserving and useful for
  probing but is not promoted: it changes GR3/GR4 product x-ray harm and GR4 hidden `recon_br`; if revisited,
  pair it with a gradient smoother rather than raw least-squares on noisy interior vertices.
- No default change, no #151 weakening, no `.iso` format change; C1 remains opt-in.
