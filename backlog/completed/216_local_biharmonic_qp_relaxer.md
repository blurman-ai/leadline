# 216 — In-loop local tensioned-biharmonic QP relaxer (cascadic Schwarz + PDAS + contour slope targets)

- Stage: 4 product surface
- Module: INTERPOLATE (`src/interpolate/local_relax.*`, `src/interpolate/insert_scheduler.*`, `src/cdt.*`,
  `src/params/param_schema.cpp`, `tests/local_relax_test.cpp`)
- Size: one agent-day
- Depends on: #200, #203, #214 (`backlog/glm/214/LEDGER.md`, `docs/refs/LOCAL_RELAXATION_BIHARMONIC_DIGEST.md`),
  coordinate with `#215` (let `#215` land on `master` first so `local_relax.*` has one owner at a time)
- Opt-in flag only; product default stays frozen per `#161`.
- Filed: 2026-12-15 (spawned by `#214`)

## Why (moving BRIEF §0.1 / §1.1 forward)
`#203` proved that Floater mean-value harmonic local relaxation fixes `1/d` bias (`unexc50: 17 -> 6`) but cannot
carry contour slope across GR4APP12's 3.7 km NE embayment (`refMax = 989.1 m` vs global tension `393.5 m`), and
that explicit damped biharmonic Jacobi stalls at `O(h^4 k^4) ~ 1e-4`. `#214` audited the public literature
against our real ENC constraints and derived an `O(1)`-per-insertion variational local 4th-order formulation
that brings BRIEF §1.1's in-loop relaxation to parity with global tension without creating `#201`/`#204`/`#207`
fake rings.

---

## Mathematical Specification

### 1. Adaptive Cascadic Schwarz Ball `B(v_seed)` + 2-Ring Frozen Halo
Given newly inserted vertex `v_seed` after Lawson repair:
- Collect interior free vertices `I` by breadth-first walk over barrier-guarded edges (`LiveCdt::ringVertices`,
  never crossing wall/land barriers) up to **topological hop depth `k_hops` (default `k_hops = 3`)** OR world
  radius `R(v_seed) = clamp(alpha * w_strip(v_seed), R_min, R_max)` (whichever includes at least `k_hops` rings
  when `|I| < N_max`), **hard-capped at `N_max = 128` free vertices** (ordered deterministically by `(hop,
  vertex_id)`).
  - *Why:* During coarse early insertions (`h ~ 600–1200 m`), `k_hops = 3` spans the entire 3.7 km embayment
    in `30–80` nodes, solving the coarse-level Schwarz bending mode immediately. During fine insertions
    (`h ~ 100 m`), `|I| <= 128` keeps per-insertion cost `O(1)` while refining against an already-bent exterior.
- Collect **2-ring frozen halo** `\Gamma = \Gamma_1 \cup \Gamma_2`:
  - `\Gamma_1`: all vertices outside `I` adjacent to `I` (includes pinned original chart vertices inside `B` and
    outer free vertices on `\partial B`).
  - `\Gamma_2`: all vertices outside `I \cup \Gamma_1` adjacent to `\Gamma_1` (needed so `(L z)_j` is well
    defined for `j \in \Gamma_1` without artificial zero-curvature clamping at `\partial B`).
  - Every `v \in \Gamma` holds its current `mesh.depth(v)` fixed during this local solve (Dirichlet + `C^1`
    exterior coupling).

### 2. Symmetric Non-Negative Cotangent Stiffness & Lumped Mass (Jacobson et al. 2010; Bobenko & Springborn 2007)
On the local submesh `V_loc = I \cup \Gamma_1 \cup \Gamma_2`:
- For each barrier-guarded interior edge `(i, j)` with opposite angles `\alpha_{ij}, \beta_{ij}` in world
  metres (via `Quantizer::scaleX(), scaleY()`):
  $$w_{ij} = \begin{cases} \frac{1}{2}(\cot \alpha_{ij} + \cot \beta_{ij}) & \text{two-sided interior edge (guaranteed } \ge 0 \text{ by planar CDT Lawson property)} \\ \max\left(\frac{1}{2}\cot \alpha_{ij},\; 0\right) & \text{one-sided edge bordering a wall/land barrier} \end{cases}$$
- Local stiffness operator `(L z)_i = \sum_{j \in N(i)} w_{ij} (z_i - z_j)` (symmetric, PSD, M-matrix on `I`,
  exact linear precision `\sum_j w_{ij}(p_j - p_i) = 0` at every interior free vertex `i \in I`).
- Lumped barycentric area mass `M_{ii} = \frac{1}{3} \sum_{T \ni i} \operatorname{Area}(T)` (world `m^2`,
  clamped below by `1e-6 * medianArea` for degeneracy safety).

### 3. Spatially Varying Tension Length `L_t(v)` (Smith & Wessel 1990; Ciarlet & Raviart 1973; `#204` + `#213`)
At every vertex `v \in I \cup \Gamma_1`:
- Base strip-adaptive tension length (`#213`):
  $$L_t^{\text{base}}(v) = \operatorname{clamp}\big(c \cdot w_{\text{strip}}(v),\; k_{\min} h_{\text{med}},\; k_{\max} h_{\text{med}}\big), \quad c \approx 0.07$$
- **Flat-sounding anti-ringing attenuation (`#204`):** If `v` lies within nearest-neighbour data spacing `R_s`
  of an isolated flat-patch `SOUNDG` pin `s`, attenuate:
  $$L_t(v) = L_t^{\text{base}}(v) \cdot \left(1 - \exp\left(-\frac{\|p_v - p_s\|^2}{2 (0.5 R_s)^2}\right)\right).$$
  As `p_v \to p_s`, `L_t(v) \to 0`, so the operator smoothly reduces to the M-matrix harmonic Laplacian `L`,
  mathematically forbidding closed `level_mark` overshoot rings (`#207`).

### 4. Variational Energy & Boundary Conditions (BRIEF §1.1 Controls)
Minimize over free heights `z_I` subject to exact box constraints `lo_i \le z_i \le hi_i`:
$$E(z_I) = \frac{1}{2} \sum_{u \in (I \cup \Gamma_1^{\text{smooth}})} \frac{L_t(u)^2}{M_{uu}} \big((L z)_u\big)^2
         + \frac{1}{2} z^T L z
         + \frac{1}{2} \sum_{c \in C_{\text{smooth}}} \sum_{j \in N(c) \cap I} \gamma_{cj} \big(z_j - (z_c + g_c \cdot (p_j - p_c))\big)^2$$
where:
- **Smooth original contour vertices `c \in C_{\text{smooth}}`:** pinned `z_c`; target normal gradient `g_c`
  from Fritsch-Carlson (1980) monotone contour-normal estimation (with `#127b` cross-contour direction fallback
  on Ware-1998 collapsed vertices); `\gamma_{cj} = w_{\text{slope}} \cdot w_{cj}`.
- **Source contour breaks (`c \in C_{\text{kink}}`, `#195` `contourKinkHinges`):** excluded from `\Gamma_1^{\text{smooth}}`
  (Navier hinge `u_c = 0`, `\gamma_{cj} = 0`), allowing a sharp turn *only* near a source contour break
  (BRIEF §0.1).
- **Walls / coastlines / chart outer boundary (Stein et al. 2018):** excluded from `\Gamma_1^{\text{smooth}}`
  and `\gamma_{cj} = 0` (natural free boundary; barrier-guarded edges never cross walls).
- **Isolated `SOUNDG` pins:** excluded from `\Gamma_1^{\text{smooth}}` (pinned Dirichlet `z_s`, no curvature
  forcing, `L_t \to 0` locally).
- **Box bounds `[lo_i, hi_i]`:** intersection of the node's chart bracket (`DEPCNT`/`DEPARE`) and opt-in
  `#212` half-bracket P1-deviation bound `z_{P1,i} \pm 0.5 (hi_i - lo_i)`.

### 5. Local Solver: Primal-Dual Active Set (PDAS) + Jacobi-PCG (Hintermüller, Ito & Kunisch 2002)
The energy is strictly convex quadratic: `E(z_I) = \frac{1}{2} z_I^T Q_{II} z_I - b_I^T z_I + \text{const}`
with symmetric positive definite `Q_{II}`.
- Maintain active sets `A_- = \{i \in I : z_i = lo_i\}`, `A_+ = \{i \in I : z_i = hi_i\}`, inactive `F = I \setminus (A_- \cup A_+)`.
- Initialize `z_I^{(0)}` from current mesh depths (clamped to `[lo_I, hi_I]`), `A_-^{(0)} = A_+^{(0)} = \emptyset`.
- Repeat up to `maxPdasIters = 6`:
  1. Solve `Q_{FF} z_F = b_F - Q_{FA} z_A` via **Jacobi-preconditioned CG** (`tol = 1e-6`, `maxCgIters = 40`,
     matrix-free using the 1-ring stiffness `L` twice — **no explicit `Q_{II}` matrix assembly needed!**).
  2. Compute Lagrange multiplier `\lambda_I = Q_{II} z_I - b_I`.
  3. Update active sets (with `c = \text{diag}(Q_{II})`):
     - `A_-^{\text{new}} = \{i \in I : z_i - \lambda_i / c_i < lo_i\}`
     - `A_+^{\text{new}} = \{i \in I : z_i - \lambda_i / c_i > hi_i\}`
  4. Stop immediately if `A_-^{\text{new}} == A_-` and `A_+^{\text{new}} == A_+`.
- **Linear precision invariant:** On any affine plane `z(p) = a \cdot p + d` inside `[lo, hi]`, `(L z)_u = 0`
  and `z_j = z_c + g_c \cdot (p_j - p_c)`, so `Q_{II} z_I = b_I` and `z_I` is unchanged to machine precision
  (`<= 1e-13 m`).

---

## Complexity & Runtime Estimate (per insertion)
- Local ball size: `|I| \le 128`, `|\Gamma_1| \le 60`, average degree `d \approx 6`.
- One matrix-free `Q v` matvec (`L` twice + diagonal mass + slope penalty): `~2 \times 188 \times 6 \approx 2,250` FLOPs (`< 3 \mu s`).
- Typical solve: `2–4` PDAS steps × `15–25` PCG steps = `~50–80` matvecs = **`~0.15–0.25 ms` per insertion**
  (and `< 0.05 ms` when unconstrained, i.e. 1 PDAS step).
- Whole chart at `budget = 32,768` insertions: **`~3–6 s` wall time** (comparable to existing global `tension`
  `4.3 s` on GR4APP12 in `#201`, and `O(1)` memory overhead per call).

---

## Check Soundings (Промер)

All runs deterministic (`sha256` identical across repeat runs); opt-in flag `--sched-local-relax-biharmonic`
(product default unchanged per `#161`).

1. **Unit tests (`tests/local_relax_test.cpp`):**
   - Affine plane reproduction (`<= 1e-13 m` drift) with biharmonic + slope target + PDAS active.
   - 1D/2D clamped-slope strip test: verifies cross-strip slope transfer beats pure harmonic (`#203`) by `> 50%`
     on a synthetic 3.7 km strip with `k_hops = 3` coarse-to-fine insertion.
   - Isolated `z = L` sounding in flat patch: verifies `0` closed `L`-level rings around the pin with local
     `L_t -> 0` attenuation.
   - KKT optimality check on active box constraints (`\lambda_i >= -1e-6` on `A_-`, `\lambda_i <= 1e-6` on `A_+`).
2. **GR4APP12 hidden 100 m (`crossband_bench` + `iso_quality`, frozen crop `[26807.44,32365.42,34807.44,40365.42]`, `ref_sample_hash=588d4595e7573a40`):**
   - Target vs `#203` baseline (`unexc50 = 6`, `maxUnexc10 = 87.7°`, `refMax = 989.1 m`):
     - `unexc50 <= 1` (`gate = PASS` or near-PASS),
     - crop `ref->rec` max drops from **`989.1 m` -> `<= 500 m`** (approaching global `canonical` `393.5 m`),
     - 1D section `(29500, 37209) -> (31800, 37209)` reduces from 3 crossings (`#203`) to **1 monotone crossing**.
3. **JP44MONC hidden 10 m (`crossband_bench` + `iso_quality --loops`, frozen crop `[7136.15,7839.27,15136.15,15839.27]`, `ref_sample_hash=728a922beb8e30dd`):**
   - Target: spike at `(11136.15, 11839.27)` `< 50°`, **0 fake closed 10 m loops** around `(10095, 12286)` and `(9820, 14060)`.
4. **Whole-chart `#207` product `.iso` x-ray (`iso_quality --iso <out.iso> --chart <chart> --worst 5` on `GR4APP12` and `JP44MONC`):**
   - Target vs `#207` global `tension` baseline (`GR4`: `9` unsupported / `113` `<100 m`; `JP44`: `68` unsupported / `29` `level_mark`):
     - `JP44MONC` `level_mark` loops reduced by `>= 75%` (`29 -> <= 7`),
     - `GR4APP12` unsupported `< 100 m` loops `<= 4` (no regression vs global `tension`), `0` dangling interior ends, `0` isobath on land.

## Done when
- Opt-in `--sched-local-relax-biharmonic` implemented, deterministic, unit-tested, and measured on all 4 check
  soundings above with before/after gallery in `gates/216/`.
- `bash scripts/check.sh` green (Debug build + ctest + lint + archcheck).
- Stop at one agent-day; record any measured shortfall in `backlog/glm/216/LEDGER.md`.

---

## Result

Implemented behind `--sched-local-relax-qp` (plus the existing `--sched-local-relax` and
`--sched-local-relax-chart-bracket`); the product default stays frozen per `#161`. Raw runs and measurements
are in `backlog/glm/216/LEDGER.md` and `data-local/inverse216_run/`.

- **GR4APP12 hidden 100 m** (`ref_sample_hash=588d4595e7573a40`): `unexc50 = 2` (`maxUnexc10 = 62.35°`,
  near-PASS; `#215` was `3 / 63.95°`), crop `ref→rec` mean/p95/max `75.7 / 204.1 / 285.5 m` (NE embayment max
  `285.5 m`, `0` samples `>300 m`; `#215` was `71.1 / 204.4 / 296.2 m`, NE `92.9 m`), section
  `(29500,37209)→(31800,37209)` crosses 100 m once at `30512.5 m` (target 1 monotone crossing).
- **JP44MONC hidden 10 m** (`--sched-need-gain 10`, `ref_sample_hash=728a922beb8e30dd`): `0` closed 10 m
  loops in the crop (`iso_quality --loops`); local window `ref→rec` mean/p95/max `289.5 / 655.0 / 813.6 m`
  (mean improves `299.3 → 289.5 m` against `#215`, max unchanged). **Shortfall:** the `180°` tie spike at
  `(9817.1,14056.7)` and the `104°/93°` turns at `(10095.3,12285.8)` / `(11136.2,11839.3)` remain:
  those points are pinned `z = 10.0` soundings connected by base-TIN edges with both endpoints exactly at
  the holdout level; the frozen 16 384-insertion/`needGain 10` scheduler puts no free node within 600 m of
  them, so a local height relaxer cannot change those segments. Removing them needs either a dense
  insertion near the sounding plateau or a contour tie-rule refinement for exact-level plateaus; recorded,
  not hidden.
- **Product `#207` x-ray (`iso_quality --iso`, opt-in canonical + QP, budget 4096):**

  | chart | variants/notes | `unexcused` | `unsupported` | `level_mark` | loops `<100 m` | dangling / on-land |
  |---|---|---:|---:|---:|---:|---|
  | GR4APP12 | default `tension` (unchanged) | 7024 | 9 | 2 | 113 | 0 / 0 |
  | GR4APP12 | opt-in QP | 9498 | 2 | 2 | 121 | 0 / 0 |
  | JP44MONC | default `tension` (unchanged) | 723 | 68 | 29 | 19 | 0 / 0 |
  | JP44MONC | opt-in QP | 1479 | 27 | 18 | 18 | 0 / 0 |
  | GR3CFQQK | default `tension` (unchanged) | 6360 | 42 | 5 | 40 | 0 / 0 |
  | GR3CFQQK | opt-in QP | 10822 | 47 | 3 | 42 | 0 / 0 |

  GR4APP12 opt-in matches `#215` (`unexcused 9496`, loops 774, unsupported 2, `<100 m` 121). JP44MONC
  `level_mark` drops `29 → 18` (target `≤ 7` not met; recorded).
- **Runtime:** `leadline densify` GR4APP12 default `10.18 s`, opt-in canonical+QP `10.69 s`; AU439145
  default `56.02 s`, opt-in `58.82 s`. Crossband frozen GR4APPP12 `wall_s = 13.03 s` (vs `#215` `21.31 s`
  in the same worktree, load-dependent).

## How it works

- `src/interpolate/local_relax_qp.{h,cpp}`: opt-in `LocalRelaxer` path `biharmonicQp`.
  1. **Cascadic Schwarz ball** from the seed: barrier-guarded BFS traversing originals too,
     `kHops = 3` rings OR world radius `clamp(0.3·w_strip, 2.5·h_med, 30·h_med)`, hard cap
     `maxFreeNodes = 128` free interior vertices; halo `Γ1 ∪ Γ2` comes from the local submesh
     (`assembleLocalSubmesh` takes faces incident to `I ∪ Γ1`).
  2. **Cotangent M-matrix** (Bobenko & Springborn 2007): `w_ij = 0.5(cot α + cot β)` in world metres;
     one-sided barrier edges clamp negative cotangents to 0; lumped barycentric mass `M_i`; linear-precise
     rows only on `Γ1` (`cotanRowLinearPrecise` skip).
  3. **Tension length field** `L_t(v) = clamp(c·w_strip(v), k_min h_local, k_max h_local)` (`c=0.35`,
     `w_strip` from chart `LevelLines` / neighbour average) with flat-sounding attenuation
     `L_t ← L_t·(1 − exp(−d²/(2(0.5R_s)²)))` inside `d < R_s` for flat-patch handled by the stricter
     `relief < 0.6` gate of `#204`'s flat-sounding test.
  4. **SPD contour-slope penalty** at smooth original contour vertices (`markSmoothContourVertices`
     excludes walls/land, ≥50° kinks/junctions and flat sounding pins): direction from the two bracketing
     face gradients; magnitude is the steeper side (Fritsch & Carlson 1980 monotone slope estimator).
  5. **Box-constrained QP** solved by PDAS (Hintermüller–Ito–Kunisch 2002) + matrix-free Jacobi-PCG
     (`tol 1e-10`, `maxCg = max(sweeps,40)`, up to 6 PDAS rounds), bracket `[lo, hi]` from chart
     `#215` rung interval. Hinge release at source breaks and free wall boundaries follow the `#195`
     rule set.
- `src/interpolate/insert_scheduler.{h,cpp}`: builds `LocalRelaxChartContext` once from the initial chart
  TIN/chart ladder when `localRelax && localRelaxQp`; passes it to `LocalRelaxer`.
- `src/cdt.{h,cpp}`: adds `incidentFaces(v)` and `edgeBlendsThrough(u,v)` for deterministic local submesh
  assembly and barrier checks.
- `src/params/param_schema.cpp`: `--sched-local-relax-qp` (default off); canonical params hash moves to
  `35f859d337259870`, tension hash unchanged. `src/densify.cpp` prints `pdas-iters`.
- `tests/local_relax_test.cpp`: affine plane `2.13e-14 m`, 3.7 km strip RMS `0.2013` vs harmonic `1.1266 m`
  (ratio `0.179`), flat-sounding overshoot `0`, PDAS KKT `8.27e-12`.

## Open follow-ups

- `backlog/new/223_exact_level_sounding_plateau_contour_spikes.md` — exact-level sounding plateau tie
  spikes leaving the JP44 hidden-10 `93°/104°/180°` turns (`#216` shows `0` loops and improved local
  mean, but the spike target `<50°` is not met).
- `backlog/new/224_216_qp_remaining_quality_targets.md` — remaining `#216` targets: JP44 x-ray
  `level_mark 29 → ≤7` (currently `18`) and the GR3 opt-in regression. The GR4 hidden-100 `unexc50 ≤1`
  target is retired: levels > 50 m are outside the product depth band (`AGENTS.md`, 2026-12-15).

## Diagnostics

- `LocalRelaxStats` gains `pdasIters`, `maxKktViolation`; `densify`/`crossband_bench` detail reports
  `local-relax nodes`, `ball-max`, `clamps`, `cg-iters`, `pdas-iters`, `max-shift`.
- `data-local/inverse216_run/` holds frozen-site logs, sections, plots and x-rays; raw tables in
  `backlog/glm/216/LEDGER.md`.
- Side finding: exact-level tie rule (`contour_tin.cpp` `kTieOffset`, tests
  `contour_vertex_on_level_emits_non_degenerate_tie_segment`) emits star segments on pinned soundings at
  the holdout level; documented as the JP44 shortfall, not changed here.
