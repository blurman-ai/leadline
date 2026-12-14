# 203 — Linear-precision weights in `#200 LocalRelaxer` (+ opt-in local tension)

- Stage: 4 product surface
- Module: INTERPOLATE (`src/cdt.*`, `src/interpolate/local_relax.*`, `src/interpolate/insert_scheduler.*`,
  `src/params/param_schema.cpp`)
- Size: one agent-day
- Depends on: #200, #201
- Filed: 2026-12-14 (spawned by #201 `backlog/glm/201/LEDGER.md`, open question 1)
- Closed: 2026-12-14 — weight fix adopted and measured; the opt-in tension term measured as a negative;
  two measured gaps left open as follow-ups (below)

## Result

**Adopted: mean-value weights** (Floater 2003) for the in-loop elastic of `LocalRelaxer`.
**Measured negative: the damped biharmonic (“tension”) correction** as an in-loop term; kept as an
opt-in experiment (`localRelaxTension`, default `0.0`).

Frozen site (GR4APP12 hidden 100 m, `--holdout 100 --sample-step 25`, crop
`[26807.44,32365.42,34807.44,40365.42]`, `ref_sample_hash=588d4595e7573a40`, budget 32768,
`--sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile`; "with answer", BRIEF §7):

| run | in-loop relax | `unexc50` | `maxUnexc10` | crop `ref→rec` mean / p95 / max (m) | clamps / max shift |
|---|---|---:|---:|---|---|
| `naive` | — | 13 | 132.04° | 164.9 / 520.5 / 964.9 | — |
| before (`1/d`) | r 1000 m, 32 sweeps | 17 | 145.28° | 253.0 / 696.8 / 1021.3 | 4 557 258 / 180.87 m |
| after (mean value) | r 1000 m, 32 sweeps | **6** | **87.72°** | 230.9 / 589.9 / 989.1 | 2 601 971 / 63.40 m |
| after (mean value) | r 250 m, 4 sweeps (product defaults) | 7 | 77.83° | 223.8 / 571.1 / 988.5 | 25 636 / 66.17 m |
| after + tension 0.1 | r 1000 m, 32 sweeps | 6 | 93.21° | 230.8 / 589.9 / 989.1 | 3 682 303 / 66.26 m |
| after + tension 0.5 | r 1000 m, 32 sweeps | 10 | 117.97° | 230.1 / 589.8 / 989.8 | 4 439 805 / 62.61 m |
| global `canonical` (reference) | — | 1 | 51.60° | 102.5 / 288.3 / 393.5 | — |

**DoD status, item by item.**
- *Unit test: affine plane unchanged to machine precision, red before / green after* — **met**, red
  (`worst = 1.371` on the stencil identity, `0.939 m` drift of the free heights) → green
  (`3.553e-15` and `1.421e-14 m`), plus the tension path (`7.105e-15 m`) and a stability test.
- *`--sched-local-relax` beats `naive` on `unexc50`* — **met**: 6–7 vs 13 (and `maxUnexc10` 77.8–87.7°
  vs 132.0°).
- *… and on crop `refMax`* — **NOT met**: 989.1 vs 964.9. That maximum is a single place, the NE
  embayment `(31508, 37124)` that #201 already named unreachable without a slope-carrying term; the
  global solve reaches 393.5 m there. Every ball from 250 m to 2000 m and 4 to 64 sweeps lands within
  0.3 % of the same value, so it is not a relaxation-size artefact.
- *… and removes the 15–30 m shallow bias on `(29500, 37209) → (31800, 37209)`* — **partly met**: at
  the trough the bias against the global-solve reference halves (`1/d 55.9 m` → `60.8 m`, reference
  `68.3 m` at x=30650) but the false `< 100 m` dip at `x ≈ 30100–30150` (98.9 m) remains exactly where
  `1/d` had it (99.1–99.8 m), so the section still crosses 100 m three times
  (`30115.6 / 30146.3 / 30448.4`, global: one crossing at `30469.6`).

## How it works

- `LiveCdt::ringVertices(v)` — the barrier-guarded 1-ring with no weights (walked by the relaxation ball).
- `LiveCdt::vertexNeighbours(v, scaleX, scaleY)` — the same ring in fan order with mean-value weights
  `w_j = (tan(a_{j-1}/2) + tan(a_j/2)) / |p_i - p_j|`, angles taken in world metric so a per-axis chart
  grid (task 133) keeps its real star. Positive (the average cannot leave the ring's convex hull) and
  linear precise (`sum_j w_j (p_j - p_i) = 0`), so a sweep reproduces an affine surface exactly.
- A ring a wall/land barrier cut open — a sector reaching `pi` — or a ring with fewer than three
  neighbours falls back to the previous inverse-distance stencil: the wall-adjacent case is unchanged.
- `LocalRelaxParams::tensionOmega` / `SchedulerParams::localRelaxTension` /
  `--sched-local-relax-tension` — opt-in damped biharmonic correction per sweep:
  `u_i = (L z)_i / W_i`, `c_i = (L u)_i / W_i`, `z_i <- z_i + omega * c_i`, bracket-clamped, evaluated on
  the ball plus its free 1-ring halo with `u = 0` on pinned chart vertices. `0.0` (default) is the plain
  harmonic elastic. It changed the frozen site by 0.7 m of `refMax` and made smoothness worse at `0.5`.

## What controls it

- `--sched-local-relax`, `--sched-local-relax-radius`, `--sched-local-relax-sweeps`,
  `--sched-local-relax-tension` (all opt-in; the product default is still #161's, no in-loop relaxation).
- The canonical params hash moved `bcc1e7a8df3f9fe6 → 8ecb13160243d72b` because a declared scheduler field
  was added; the surface the hash names is unchanged (`tests/param_schema_test.cpp`).

## Diagnostics

- `tests/local_relax_test.cpp`: `local_relax_stencil_is_linear_precise`,
  `local_relax_keeps_an_affine_surface_unchanged`, `local_relax_tension_keeps_an_affine_surface_unchanged`,
  `local_relax_tension_is_stable_under_a_perturbation`. The plane tests are the tripwire: any weight scheme
  that loses linear precision fails them, and they fail on `1/d`.
- The bench prints the in-loop counters (`local-relax nodes … clamps … max-shift …`) on stderr — read
  them before blaming geometry: `4.56M → 2.60M` clamps and `180.9 → 63.4 m` max shift is what the weight
  fix actually removed.
- Локальный промер: `data-local/inverse203/run_site.sh` (`OUT=… TAG=… VARIANT=canonical …`),
  `stats.py` (crop deviation quartiles from `--holdout-records`), `/tmp/dump_section.py` (section depth
  table + 100 m crossings from `--holdout-section`).

## What it connects to

- `#200` (`--sched-local-relax`), `#201` (frozen sites, `backlog/glm/201/LEDGER.md` open question 1).
- `src/interpolate/tension_surface.cpp` keeps cotangent weights for the global solve: a constrained contour
  edge can make a cotangent weight negative, which a monotone local average must not have.
- Follow-ups filed from this ticket:
  1. **The false `< 100 m` dip at `x ≈ 30100–30150` on the GR4APP12 section.** Survives the weight fix and
     every ball/sweep setting; the loop's clamps drop by 43 % while the dip does not move. Instrument first:
     are the nodes in that pocket clamped at a bracket edge (proposal height dominates) or does the elastic
     itself bend them?
  2. **The NE embayment `(31508, 37124)`.** Local elastic 989 m, global tensioned solve 393.5 m on the same
     topology. A local 4th-order term is not reachable by a damped Jacobi step (`O(h²k²)`); it needs a small
     dense biharmonic solve over the ball.
