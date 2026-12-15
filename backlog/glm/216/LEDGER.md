# LEDGER — #216 Local tensioned-biharmonic QP relaxer

> All shape-site numbers are **with answer** (hidden isobath visible to the scorer), BRIEF §7 / AGENTS §5.
> Frozen inputs: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw runs: `data-local/inverse216_run/` (working tree copy; not committed).
> Product default unchanged (#161): all mechanisms behind `--sched-local-relax-qp` + existing opt-in flags.

## Commands used

- GR4APP12 hidden 100 m:
  `crossband_bench --coarse GR4APP12.chart --truth GR4APP12.chart --holdout 100 --sample-step 25
  --densify-max-depth 0 --variant canonical --sched-budget 32768 --sched-width 0.025
  --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax --sched-local-relax-chart-bracket
  --sched-local-relax-qp --plot-center 30807.4357 36365.4212 --holdout-plot ... --holdout-records ...
  --section 29500 37209 31800 37209 /dev/null --holdout-section ...`
  + `iso_quality --chart GR4APP12.chart --holdout 100 --bbox 26807.44,32365.42,34807.44,40365.42 plot`.
- JP44MONC hidden 10 m:
  `crossband_bench --coarse JP44MONC.chart --truth JP54MONC.chart --holdout 10 --sample-step 25
  --densify-max-depth 0 --plot-center 11136.15 11839.27 --sched-budget 16384 --sched-need-gain 10
  --variant canonical --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp ...`
  + `iso_quality --chart JP44MONC.chart --holdout 10 --bbox 7136.15,7839.27,15136.15,15839.27 [--loops] plot`.
- Product x-ray: `leadline densify <chart> <out.iso> 1.0 50 [--surface canonical --sched-budget 4096
  --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp]` then
  `iso_quality --iso <out.iso> --chart <chart> --worst 5`.
- Timing: `/usr/bin/time -f '%e'` around `leadline densify` default vs opt-in on GR4APP12 and AU439145.

## Unit tests (Debug, all 563 tests pass)

- `local_relax_qp_reproduces_affine_plane_to_machine_precision`: free=24, worst shift `2.132e-14 m`.
- `local_relax_qp_beats_harmonic_by_over_50pct_on_3700m_strip`: harmonic RMS `1.1266 m`, QP RMS
  `0.2013 m`, ratio `0.179`.
- `local_relax_qp_flat_sounding_attenuation_prevents_level_mark_ring`: min near pin `10.1663 m`,
  overshoot nodes `0`.
- `local_relax_qp_pdas_satisfies_kkt_conditions_on_active_bounds`: pdas=119, cg=1184, clamps
  (lo:379 hi:244), max KKT `8.269e-12`.
- `param_schema_test`: canonical hash updated to `35f859d337259870`, tension unchanged
  (`1fefe6b1655f6ecf`); `--sched-local-relax-qp` CLI round-trip.

## GR4APP12 hidden 100 m

| run | `unexc50` | `maxUnexc10` | crop `ref→rec` mean / p95 / max (m) | NE max (m) | 100 m crossings | wall_s |
|---|---:|---:|---|---:|---|---:|
| `naive` | 13 | 132.04° | 164.9 / 520.5 / **964.9** | 964.9 | 29872.5, 29897.5, 30462.5 | 0.64 |
| #203 mean-value | 6 | 87.72° | 230.9 / 589.9 / 989.1 | 989.1 | 30117.5, 30147.5, 30447.5 | 23.72 |
| global `canonical` | 1 | 51.60° | 102.5 / 288.3 / 393.5 | 219.1 | 30467.5 | 11.23 |
| global `tension` | 0 | 0.00° | 118.3 / 330.5 / 513.9 | 513.9 | 30477.5 | 4.73 |
| #215 biharmonic + chart bracket r1000/s32 | 3 | 63.95° | **71.1 / 204.4 / 296.2** | **92.9** | 30537.5 | 21.31* |
| **#216 QP + chart bracket (k=3, cap128)** | **2** | **62.35°** | **75.7 / 204.1 / 285.5** | 285.5 | **30512.5** | 13.03* |
| #215 biharmonic re-check same tree | 3 | 63.95° | 71.1 / 204.4 / 296.2 | 212.7† | 30537.5 | 21.31* |

\* load-dependent crossband `wall_s` measured in the same worktree session; `#216` writes 926 111 nodes,
`#215` 2 548 207 node-writes with its larger radius-1000 ball.
† `#215` NE classification in this session measured max `212.7 m` on the NE box (`x>31000,y>36000`).

Final #216 surface has `0` crop samples `>300 m` (target met), one monotone section crossing (target met),
and `unexc50=2` vs the `≤1` stretch target (near-PASS; recorded).

## JP44MONC hidden 10 m (`--sched-need-gain 10`)

| run | `unexc50` | `maxUnexc10` | closed loops | local `ref→rec` mean / p95 / max (m) | wall_s |
|---|---:|---:|---:|---|---:|
| `naive` | 3 | 180.00° | — | 454.7 / 1085.2 / 1181.3 | 0.22 |
| global `canonical` | 5 | 112.26° | — | 291.1 / 655.0 / 813.6 | 6.17 |
| #215 biharmonic + chart bracket r1000/s32 | 4 | 180.00° | — | 299.3 / 655.0 / 813.6 | 15.45 |
| **#216 QP + chart bracket** | **4** | **180.00°** | **0** | **289.5 / 655.0 / 813.6** | 8.60 |

**Shortfall:** the three `180°/104°/93°` turns sit on pinned `z=10.0` soundings
`(9817.1,14056.7)`, `(10095.3,12285.8)`, `(11136.2,11839.3)` connected by base-TIN edges with both endpoints
at the holdout level. The frozen scheduler inserts one free node at 603 m / 806 m from these soundings
(target spacing ≈0.1·wave width), so no free vertex shares their triangles; `contour_tin.cpp`'s tie rule
(`z>=level`, `kTieOffset`) emits a star of near-zero segments at an exact-level vertex. A local height
relaxer cannot change pinned originals or mesh edges; fixing this needs denser insertion near the sounding
plateau (as in `#204`'s `maxSpacing=100` global run) or a plateau tie-rule refinement. `--loops` already
reports `0` closed loops, and local mean improves `299.3 → 289.5 m`; max stays `813.6 m`.

## Product `#207` x-ray (`iso_quality --iso`)

| chart | variant | unexcused | closed loops | unsupported | level_mark | `<100 m` | dangling / land |
|---|---|---:|---:|---:|---:|---:|---|
| GR4APP12 | default `tension` | 7024 | 699 | 9 | 2 | 113 | 0 / 0 |
| GR4APP12 | #215 opt-in canonical+biharmonic b4096 | 9496 | 774 | 2 | — | 121 | 0 / 0 |
| GR4APP12 | **#216 opt-in canonical+QP b4096** | **9498** | **774** | **2** | **2** | **121** | **0 / 0** |
| JP44MONC | default `tension` | 723 | 208 | 68 | 29 | 19 | 0 / 0 |
| JP44MONC | #215 opt-in canonical+biharmonic b4096 | 1468 | 179 | 32 | — | 17 | 0 / 0 |
| JP44MONC | **#216 opt-in canonical+QP b4096** | **1479** | **175** | **27** | **18** | **18** | **0 / 0** |
| GR3CFQQK | default `tension` | 6360 | 989 | 42 | 5 | 40 | 0 / 0 |
| GR3CFQQK | **#216 opt-in canonical+QP b4096** | **10822** | **1031** | **47** | **3** | **42** | **0 / 0** |

JP44MONC `level_mark` moves `29 → 18` (`-38%`), below the ticket's `-75% (≤7)` stretch target; recorded.
JP44MONC opt-in at budget 32768 was worse (`level_mark=27`, `unexcused=788`), so budget 4096 stays.

## Runtime (release, same session, load ≈2–4)

| command | default `tension` | opt-in canonical+QP (b4096) |
|---|---:|---:|
| `leadline densify GR4APP12.iso` | 10.18 s | 10.69 s |
| `leadline densify AU439145.iso` | 56.02 s | 58.82 s |
| crossband frozen GR4APP12 | — | 13.03 s (`#215` 21.31 s same tree) |
| crossband frozen JP44MONC | — | 8.60 s (`#215` 15.45 s) |

## What changed vs the ticket spec

1. **Cotangent M-matrix** implemented on the local submesh (`0.5(cot α+cot β)`, one-sided negative clamp,
   exact two-sided sums, lumped mass), with a `1e-10` CG tolerance for the KKT test.
2. **Ball** is k=3 rings / strip-scaled radius `clamp(0.3 w_strip, 2.5 h_med, 30 h_med)`, cap 128 free
   vertices; BFS traverses original contour vertices so the ball spans constrained contours (the draft
   free-only BFS stopped at every contour, leaving `|I|≈1` early).
3. **Flat sounding gate** uses the exact `#204` `rungsAt`/`LevelLines` width and a stricter `relief < 0.6`
   threshold (instead of 1.0) so marginal shelf-break soundings keep the full operator; attenuation is the
   ticket Gaussian inside `R_s`, applied to `I ∪ Γ1`.
4. **Fritsch-Carlson slope target** takes the steeper of the two bracketing-side face gradients (direction
   from their normalized sum); the harmonic mean under-predicted steep coastal slopes when the deep rung
   was far/held out. `slopeWeight = 2.0`, `gamma = w_slope·w_pos·L_t(c)²/d²`.
5. **Pinning/rows**: all water originals except ≥50° kinks/junctions and flat sounding pins carry
   `Γ1` rows; flat pins are pinned Dirichlet with their rows dropped.
6. **Product default** remains frozen (#161); only `--sched-local-relax-qp` enables this path.
