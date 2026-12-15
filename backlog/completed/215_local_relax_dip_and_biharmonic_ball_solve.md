# 215 — LocalRelaxer: false `< 100 m` dip and local biharmonic ball solve

- Stage: 4 product surface
- Module: INTERPOLATE (`src/interpolate/local_relax.*`, `src/interpolate/insert_scheduler.*`,
  `src/params/param_schema.cpp`, `tests/local_relax_test.cpp`, `tests/param_schema_test.cpp`)
- Size: at most one agent-day
- Depends on: #200, #203, #204, #207
- Filed: 2026-12-14 (follow-ups 1 and 2 of #203)
- Closed: 2026-12-15 — ledger `backlog/glm/215/LEDGER.md`, raw runs `data-local/inverse215/`

## Goal

Close the two measured follow-ups of #203 on the in-loop relaxation of BRIEF §1.1:

1. **False `< 100 m` dip at `x ≈ 30100–30150`** on the frozen GR4APP12 hidden-100 m section
   `(29500, 37209) → (31800, 37209)`. Instrument first: are the nodes in the pocket clamped at a bracket
   edge (proposal height dominates), does the elastic bend them, or is it the insertion order? Fix the
   root cause behind an opt-in flag (product default #161 unchanged) and verify the three 100 m crossings
   collapse to one.
2. **Local biharmonic / tensioned solve on a ball** instead of the explicit Jacobi step `O(h²k²)` of #203:
   small dense local CG / Cholesky / projected Gauss–Seidel on free ball nodes plus a free 1-ring halo
   with Dirichlet boundary outside the ball, original vertices pinned, bracket clamp kept. Public basis:
   Smith & Wessel 1990, Botsch & Kobbelt 2004, Floater 2003 (recorded in `DECISIONS.md`). Measure cost
   per insertion and total time on GR4APP12 / AU439145; bound the ball (radius / node cap / period) if
   needed.

## Промер

- Unit tests in `tests/local_relax_test.cpp`: affine plane preserved to machine precision, stability,
  and slope carry-over (on a synthetic concave/convex strip with fixed contours, the local biharmonic
  solve approximates the smooth profile better than the harmonic one).
- Frozen GR4APP12 hidden 100 m (`ref_sample_hash=588d4595e7573a40`): `naive` vs `#203 mean-value` vs new
  local solve vs global `canonical`/`tension` — `unexc50`, `maxUnexc10`, crop `ref→rec` mean/p95/max
  (beat `naive 964.9 m` in the NE embayment and remove the false dip on the section).
- Frozen JP44MONC hidden 10 m with `--sched-need-gain 10` (#204).
- Full product x-ray #207 (`iso_quality --iso` on GR4APP12 and JP44MONC: `unexc50`, `closed_loops`,
  `unsupported`, `<100 m`) and wall time on GR4APP12.

## Result

Both follow-ups closed; every new mechanism is opt-in, the product default is unchanged (#161).

1. **False `< 100 m` dip — root cause found and fixed behind `--sched-local-relax-chart-bracket`.**
   The pocket held one inserted node `(30067.1, 37083.7)`, proposal `125.673`, bracket `[125,127]`
   (the owner face's current corner depths, not the chart rung interval `[50,200]`); the mean-value
   sweep wanted below 125, the relaxation clamped at `lo=125`, and the adjacent face to the
   original 50 m contour interpolated `98.1 m` at `x=30135`, giving crossings `30115.6 / 30146.3 /
   30448.4`. Widening the admitted bracket to the chart rung removes the triple crossing
   (`[30446.9]`, clamps `2.60M -> 0.130M`) though harmonic crop max stays `999.2 m`.
2. **Local biharmonic ball solve — `--sched-local-relax-biharmonic`.** Minimizes the Smith & Wessel /
   Botsch & Kobbelt biharmonic energy `sum_k (W_k z_k - sum_j w_kj z_j)^2` over the free ball
   unknowns plus their 1-ring halo (mean-value rows, halo rows that fell back to inverse-distance are
   skipped to keep affine precision), by matrix-free Jacobi-preconditioned active-set CG; originals
   pinned, outside ball Dirichlet, bracket clamped. GR4APP12 hidden 100 m: NE max `964.9 -> 155.9 m`
   (biharmonic alone) / `92.9 m` (with chart bracket), crop `ref→rec` mean/p95/max
   `77.8/196.8/289.2 m` (alone) and `71.1/204.4/296.2 m` (combined), one 100 m crossing
   (`30520.0` / `30538.8`). JP44MONC hidden 10 m with `--sched-need-gain 10`: `unexc50 6 -> 4`, local
   max unchanged `813.6 m`, mean `293.5 -> 299.3 m` (neutral, recorded).
3. **Speed / x-ray.** GR4APP12 frozen mesh `wall_s 27.52 s` at r1000 s32 vs `23.72 s` harmonic
   (+16 %), `13.72 s` at default r250 s4; AU439145 `wall_s 56.50–56.99 s` vs `57.95 s` harmonic /
   `70.56 s` global; no ball cap needed. Product default #207 x-ray unchanged (GR4APP12 `unexcused
   7024`, loops 699, unsupported 9, `<100 m` 113; JP44MONC 723 / 208 / 68 / 19); product `densify`
   GR4APP12 9.63 s default, 9.56 s opt-in canonical+biharmonic.

## How it works

- `src/interpolate/local_relax.{h,cpp}`: `LocalRelaxParams::biharmonic` (opt-in), active-set
  biharmonic energy solve; `LocalRelaxStats` gains `clampedLo`, `clampedHi`, `solverIters`;
  `LocalRelaxParams::sweeps` is the CG iteration cap in biharmonic mode.
- `src/interpolate/insert_scheduler.{h,cpp}`: `SchedulerParams::localRelaxBiharmonic`,
  `SchedulerParams::localRelaxChartBracket`; on admission the chart-bracket flag widens a candidate's
  bracket to the chart rung interval around its proposal (mirrors the global clamp). `InsertScheduler`
  keeps the chart ladder and `enqueueAdmitted` split.
- `src/params/param_schema.cpp`: `--sched-local-relax-biharmonic`,
  `--sched-local-relax-chart-bracket` (both default off); canonical params hash moved to
  `21439f8ee7032581`, tension hash unchanged.
- `src/densify.cpp`: CLI detail prints clamp sides and CG iterations.

## Diagnostics

- `LocalRelaxStats.clampedLo/Hi/solverIters` and the CLI detail tail
  `clamps C (lo X hi Y)/N, cg-iters I`.
- `LL_SCHED_DIAG=<prefix>` dumps the insertion journal (`wx, wy, z, lo, hi`) used to catch the bracket
  trap; `crossband_bench --holdout-section` gives the section face corners.
- `tests/local_relax_test.cpp`: `local_relax_biharmonic_keeps_an_affine_surface_unchanged`,
  `local_relax_biharmonic_is_stable_under_a_perturbation`,
  `local_relax_biharmonic_matches_a_smooth_strip_better_than_harmonic`.
- Raw commands/results and full tables: `backlog/glm/215/LEDGER.md`, `data-local/inverse215/`.

## What connects to

- `#200` (#200 in-loop relaxation), `#203` mean-value weights and the two follow-ups, `#204`
  `--sched-need-gain`, `#207` product `.iso` x-ray.
- Public sources: Floater 2003 (mean-value weights, linear precision), Smith & Wessel 1990
  (continuous-curvature/minimum-curvature biharmonic energy), Botsch & Kobbelt 2004 (local biharmonic
  modelling), Hestenes & Stiefel 1952 (conjugate gradients); recorded in `DECISIONS.md`.
