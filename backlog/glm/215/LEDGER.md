# LEDGER — #215 LocalRelaxer false dip and local biharmonic ball solve

> All shape-site numbers are **with answer** (hidden isobath visible to the scorer), BRIEF §7 / AGENTS §5.
> Frozen inputs: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`;
> raw runs: `/home/localadm/projects/leadline/data-local/inverse215/{base,gr4,jp44,au,xray,stats}/`.
> Product default unchanged (#161): both mechanisms are opt-in flags, default off.

## Frozen sites and flags

- **GR4APP12 hidden 100 m** (`ref_sample_hash=588d4595e7573a40`):
  `--coarse GR4APP12.chart --truth GR4APP12.chart --holdout 100 --sample-step 25 --densify-max-depth 0
  --plot-center 30807.4357 36365.4212 --sched-budget 32768 --sched-width 0.025 --sched-spacing-width 0.02
  --no-sched-profile`; crop `[26807.44,32365.42,34807.44,40365.42]`; section
  `(29500,37209)->(31800,37209)`.
- **JP44MONC hidden 10 m** (`ref_sample_hash=728a922beb8e30dd`): #204 command
  `--coarse JP44MONC.chart --truth JP54MONC.chart --holdout 10 --sample-step 25 --densify-max-depth 0
  --plot-center 11136.15 11839.27 --sched-budget 16384 --sched-need-gain 10`; local window
  `[9136.15,9839.27,13136.15,13839.27]`; crop bbox `[7136.15,7839.27,15136.15,15839.27]`.
- **AU439145** timing run: same chart as coarse/truth, `--variant canonical --sched-budget 4096`.
- **Product x-ray #207**: `leadline densify <chart> <out.iso> 1.0 50` + `iso_quality --iso <out.iso> --chart <chart>`.

## Part 1 — false `< 100 m` dip at `x ≈ 30100–30150`

- **Observation (`base/mv`, #203 mean-value, r=1000 s=32):** section crossings `[30115.6, 30146.3, 30448.4]`.
- **Instrument (`LL_SCHED_DIAG=.../mv`, `mv.1.audit.tsv`, `mv.section.tsv`):** the pocket window
  `x∈[29950,30250], y∈[36950,37450]` holds exactly one inserted node:
  `step=30086 kind=coarse_face at (30067.1, 37083.7) z_proposal=125.673 bracket=[125,127]`.
  The section table at `x=30135..30180` shows that node settled at `125` and the containing face
  `(inserted=125, original=127, original=50)`; P1 between it and the original 50 m contour drops to
  `98.10 m` at `x=30135`, below 100.
- **Root cause:** `proposeCoarse` stores `bracketLo/Hi = min/max` of the owner face's current corner
  depths, not the chart rung interval. On this strip the face corners were already `125` and `127`
  (a previously clamped node and the 127 m sounding), while the chart ladder (with the hidden 100 m
  removed) brackets the proposal in `[50,200]`. The mean-value elastic (pulled by the 50 m contour
  in the Lawson cavity) asks below 125, the relaxation clamps at the false lower edge `125`, and the
  adjacent big triangle to the 50 m contour creates the false dip. It is **a bracket clamp at the
  local face edge**, not a stale proposal and not an insertion-order flip of the topology.
- **Opt-in fix:** `--sched-local-relax-chart-bracket` widens an admitted candidate's bracket to the
  chart rung interval bracketing its proposal (same rung bracket the global clamp uses). With the
  harmonic #203 sweep it removes the triple crossing: `[30446.9]`, clamps `2 601 971 -> 129 866`,
  but the crop still degrades (`unexc50 17`, `maxUnexc10 111.42°`, crop max `999.2 m`) — bracket
  widening alone cannot supply the missing slope. Combined with the biharmonic solve it gives
  `unexc50=3`, `maxUnexc10=63.95°`, NE max `92.9 m`, section `[30538.8]`.

## Part 2 — local biharmonic ball solve

Hypotheses before the run (written after the first bracket diagnostic, before measuring the solve):
1. **H1 (bracket trap dominates the dip):** widening the bracket alone removes the triple crossing
   but not the shallow bias; expected yes.
2. **H2 (minimizing the discrete biharmonic energy on the ball carries the slope):** with mean-value
   residual rows over the ball plus its 1-ring halo, fixed exterior (Dirichlet), pinned originals,
   and active-set bracket clamping, GR4APP12 NE-embayment max should drop below naive `964.9 m` and
   the section should cross 100 m once. Expected yes; cost should stay bounded because the average
   ball is small.
3. **H3 (JP44 10 m with `--sched-need-gain 10` benefits too):** expected a smaller effect because
   the sparse shelf has almost no nearby contour slope target; predicted mostly neutral.

### GR4APP12 hidden 100 m (with answer)

| run | `unexc50` | `maxUnexc10` | crop `ref→rec` mean / p95 / max (m) | NE max (m) | 100 m crossings | `wall_s` |
|---|---:|---:|---|---:|---|---:|
| `naive` | 13 | 132.04° | 164.9 / 520.5 / **964.9** | 964.9 | 29872.5, 29896.7, 30461.2 | 0.64 |
| #203 mean-value r1000 s32 | 6 | 87.72° | 230.9 / 589.9 / 989.1 | 989.1 | 30115.6, 30146.3, 30448.4 | 23.72 |
| harmonic + chart bracket r1000 s32 | 17 | 111.42° | 241.1 / 670.2 / 999.2 | — | 30446.9 | ~23 |
| **biharmonic r1000 s32** | **5** | **84.18°** | **77.8 / 196.8 / 289.2** | **155.9** | **30520.0** | 25.13 (single 27.52) |
| **biharmonic + chart bracket r1000 s32** | **3** | **63.95°** | **71.1 / 204.4 / 296.2** | **92.9** | **30538.8** | 22.75 |
| biharmonic r250 s4 (defaults) | 6 | 69.32° | 76.1 / 184.8 / 291.4 | 156.9 | 30520.2 | 9.90 (single 13.72) |
| biharmonic r1000 s64 | 4 | 83.96° | 77.8 / 196.8 / 289.2 | — | 30520.0 | 29.01 |
| global `canonical` | 1 | 51.60° | 102.5 / 288.3 / 393.5 | 219.1 | 30469.6 | 11.23 |
| global `tension` pcg=5000 | 0 | 0.00° | 118.3 / 330.5 / 513.9 | 513.9 | 30475.4 | 4.73 |

The biharmonic solve beats naive in the NE embayment (`964.9 -> 155.9 m`) and removes the false dip
(one crossing; crossing 50 m east of the global solve's 30469.6). Combined with the chart bracket it
is the best smoothness readout of the local variants (`unexc50=3`, `maxUnexc10=63.95°`).

### JP44MONC hidden 10 m with `--sched-need-gain 10` (with answer)

| run | `unexc50` | `maxUnexc10` | local all-dir `ref→rec` mean / p95 / max (m) | `wall_s` |
|---|---:|---:|---|---:|
| `naive` | 3 | 180.00° | 454.7 / 1085.2 / 1181.3 | 0.22 |
| global `canonical` | 5 | 112.26° | 291.1 / 655.0 / 813.6 | 6.17 |
| mean-value r250 s4 | 6 | 113.68° | 293.5 / 655.0 / 813.6 | 8.27 |
| biharmonic r250 s4 | 4 | 180.00° | 299.2 / 655.0 / 813.6 | 7.17 |
| mean-value r1000 s32 | 6 | 113.68° | 293.5 / 655.0 / 813.6 | 11.72 |
| biharmonic r1000 s32 | 4 | 180.00° | 299.3 / 655.0 / 813.6 | 15.45 |
| biharmonic + chart bracket r1000 s32 | 4 | 180.00° | 299.3 / 655.0 / 813.6 | 15.85 |

**H3 neutral:** the biharmonic solve lowers `unexc50 6->4` but leaves the 180° spike and the same
local worst `813.6 m`, with slightly worse local mean (`+5.8 m` vs harmonic); recorded, not tuned away.

### Cost (no time explosion)

- GR4APP12 frozen mesh (32768 insertions): single-run `wall_s` 27.52 s at r1000 s32 vs 23.72 s
  harmonic (+16 %); 13.72 s at r250 s4 (average 4.1 CG iterations per call, `cg-iters 134403` for
  32768 calls, avg 78 unknown nodes); `ball-max 958`/`166`, no cap needed.
- AU439145 (279678 originals, 4096 insertions): `wall_s` global 70.56 s, harmonic 57.95 s,
  biharmonic 56.50 s, biharmonic r1000 s32 56.99 s (`ball-max 5033` on a sparse star, average
  `65288/4096 = 16` unknown nodes) — no blow-up.
- Product GR4APP12 `leadline densify`: default tension 9.63 s; opt-in canonical+biharmonic
  (budget 4096) 9.56 s; JP44MONC 2.20 s vs 2.39 s (shared box; wall varies with load).

### Product x-ray #207 (`iso_quality --iso`)

Default promoted product (tension, unchanged):

| cell | `unexcused` | max unexc turn | closed loops | unsupported | level_mark | `<100 m` | `<300 m` | `<1000 m` |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| GR4APP12 | 7024 | 175.9° | 699 | 9 | 2 | 113 | 298 | 527 |
| JP44MONC | 723 | 180.0° | 208 | 68 | 29 | 19 | 59 | 126 |

Matches the #207 baseline (geometry/params unchanged; tension hash `1fefe6b1655f6ecf`). Opt-in
canonical+biharmonic budget 4096 (not promotion evidence): GR4APP12 `unexcused 9496, loops 774,
unsupported 2, <100 121`; JP44MONC `unexcused 1468, loops 179, unsupported 32, <100 17`.

## Verification

- `tests/local_relax_test.cpp`: affine plane fixed to `0.000e+00 m`; perturbation `10.0 -> 0.0000 m`
  stable (`iters=20`); curved strip RMS harmonic `1.7754 m` vs biharmonic `0.6829 m` (< 0.6×).
- `tests/param_schema_test.cpp`: canonical hash `742a86aca9477703 -> 21439f8ee7032581` (two default-off
  scheduler fields); tension hash unchanged `1fefe6b1655f6ecf`.
- `scripts/check.sh` green; Debug build manifest + 559 unit tests pass.
