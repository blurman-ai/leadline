# 221 — Synthetic testbed sweep of continuous landform-region families and asymmetric regime coupling

> **Closed 2026-12-21 as done (landed 2026-12-15, `99bffb7`/`dcff801`: families A–E sweep, `backlog/glm/221/`, and `gates/221*`).**

- Stage: 4 product surface (GEOMORPH research experiment; no product code)
- Size: one agent-day for the sweep + report; split follow-up implementation only after review
- Depends on: `#220` synthetic morphology testbed (scenes, truth, scorer, gate PNG pipeline),
  `#219` `docs/refs/LANDFORM_REGION_SEGMENTATION_DIGEST.md` and `backlog/glm/219/LEDGER.md`,
  `#218` hand-ramp baseline, `#217` real-chart control zones (sanity only, not this sweep)
- Filed: 2026-12-15 (from #219). No winner is selected by this ticket; it produces the measured
  trade-off table that the author/dispatcher uses to choose what to carry to real charts.

## Why

`#219` shortlists five continuous chart-only region families (A morphometric + screened Poisson,
B random walker/label propagation with directed permeability `K`, C convex phase-field/Potts with
one-sided TV, D Morse–Smale/persistence/watershed soft memberships, E coherence-enhancing diffusion
+ channel-aligned flow accumulation) and defines the operational metrics of a *continuous stable
region*. `#220` builds the scenes, truth and scorer. `#221` runs **all five families, their
parameter grid and symmetric-vs-directed coupling variants in one reproducible sweep** on the same
scenes/metrics/negative controls, so the comparison is falsifiable and cheap (seconds to a couple of
minutes), not a hand-picked demo.

## 1. Scenario set (names semantic; map to #220 fixture paths in `SCENE_MAP`)

Use #220's committed/generated scenes and truth, never a truth raster in candidate inputs. The
sweep must cover all eight minimum scenes (semantic IDs here; if #220 uses different file names,
keep the mapping in `backlog/glm/221/SCENE_MAP.md` and do not edit #220 files):

| ID | Scene (from #220 minimum list) | Primary regimes / hazards tested |
|---|---|---|
| `flat_shelf_sparse` | flat shelf with sparse soundings | shelf; false rings/islands around isolated soundings |
| `linear_slope_wavy` | linear slope, wavy survey-stripe contours (`trench_80`-like) | slope linearity; no fake terraces; transition width |
| `curved_basin_bend` | curved basin / bend | basin curvature; compartment leakage; contour alignment |
| `trapezoid_channel_shelf` | trapezoid channel with horizontal bed across shelf | channel vs shelf; mouth continuity; barrier/scale |
| `nested_bank_in_channel` | bank inside channel (opposite nested regime) | nested child/parent, directional cross-talk `K_{r->s}` |
| `pit_in_shelf` | depression/pit in shelf | pit amplitude/closure; no crater from partial bend |
| `bank_on_slope` | bank/shoal on slope | bank isolation; shoal-side precision vs slope leakage |
| `bay_wall_channel` | bay bounded by coast/headland + wall-cut channel | wall/coast barrier, bay basin, no leak across wall |

For each scene the driver constructs the chart-only P1 mesh + chart-only feature inputs (contours,
soundings, walls/coast, product P1 surface) in the #220 format. **Depth band (author rule
2026-12-15, AGENTS.md):** all scene truth levels, charted contours, control zones and gate levels
must be within the product cap `maxDepth = 50 m` (#082; e.g. levels from {0,2,5,10,20,30,50} m as
appropriate). Do not use 100 m hidden-isobath checks or legacy GR4 100 m zones in scenes, gates or
tables — they are history only. Candidate functions must not receive
the truth object or truth path; enforce this in the runner signature/assertion. Every metric is
computed by the same #220 scorer on the same mesh area measure and truth sites.

## 2. Candidate matrix and pre-declared parameter grid

Implement plug-ins under `backlog/glm/221/candidates/` (Python prototypes allowed here per AGENTS;
no pipeline math in `tools/*.py`; no production `src/` edits):

- `A_screened_poisson.py` — Family A: unary chart fields from #219 §2, solve
  `(L + lambda_r M) u_r = lambda_r M q_r` per regime (barrier-guarded cotangent `L`, lumped mass `M`);
  non-exclusive or simplex QP variant.
- `B_directed_label_prop.py` — Family B: normalized random-walker/label propagation with
  `a^{(r)}_{i->j} = w_ij sum_s K_{r->s} m_s(j)` and damped fixed point (plus symmetric `K=1` control).
- `C_phase_field.py` — Family C: convex primal-dual (Chambolle–Pock) simplex field with
  double-well/edge energy and one-sided asymmetric TV weights from `K`.
- `D_persistence.py` — Family D: deterministic merge-tree/contour-tree union-find on lower-star and
  upper-star filtrations of depth/scalar field, persistence weights, persistence-weighted geodesic
  softmax membership + optional screened smoothing.
- `E_aniso_flow.py` — Family E: structure-tensor diffusion tensor `D_r` (contour-aligned CED-style),
  P1 flow accumulation/steepest-descent routing with flat-spill to boundary, directed advection +
  screened membership.
- `baseline_218.py` — port the rejected `#218` hand-ramp formula exactly as rejection baseline (or call
  #220's baseline palette if it exposes it).
- `controls.py` — negative controls: binary truth indicator, random permuted field, constant smooth
  field, pure harmonic/screened smoothing without regime coupling.

**Pre-declared parameter grid** (write predictions in `LEDGER.md` before running; no post-hoc
tuning; all scales relative to scene `w_chart`/`w_ref`, not absolute truth constants):

| Family | Knobs swept | Grid |
|---|---|---|
| A | smoothing length `l_lambda = lambda^{-1/2}`; unary temperature as robust-score scale | `{0.5, 1, 2} * w_chart`; temperature fixed from IQR (not swept) or `{0.5,1,2} * IQR(q)` if needed |
| B | `l_lambda`; coupling `K` | `{0.5, 1, 2} * w_chart` × `{K_sym(all 1), K_dirA(K_bank->channel=1.0, K_channel->bank=0.25), K_dirB(reversed 0.25/1.0)}` (other off-diagonals 1) = 9 |
| C | interface width `eps`; fidelity `lambda_d` | `eps in {0.5, 1, 2} * h_med`; `lambda_d in {0.5, 2}` × robust unary scale; `K_sym` and directed variant on nested scene = 6–12 |
| D | soft persistence width `sigma`; pre-smoothing rings of scalar field | `sigma in {0.5, 1, 2} * w_chart`; smoothing `{1, 2}` rings = 6 |
| E | anisotropy `alpha`; tensor radius `rho` | `alpha in {0.05, 0.2, 0.5}`; `rho in {0.5, 1}`×`w_chart` = 6; flow scale `A_scale` fixed from scene chart spacing |

Each family's nominal cell is the pre-declared central value (`1 * w_chart`, `1 * h_med`, etc.);
all grid cells are reported, and the gate is evaluated at nominal **and** checked against the
±20 % parameter-perturbation envelope (no single-cell cherry-picking). If runtime of a full grid is
large, report runtime as a trade-off and reduce only by pre-declared symmetry, never drop scenes.

## 3. Metrics and decision numbers (all scenes, same population)

Use #219 §1.1 metric definitions and #220's scorer outputs (coordinate names in `SCENE_MAP` /
`RESULTS`). Report per scene × family × variant × class; **worst-case per-class**, no averaging
away a failed scene. Gate numbers below are fixed before the first run:

| Gate | Decision number | Applies to |
|---|---|---|
| Identity | `IoU_0.5 >= 0.70` and `Brier <= 0.18` | every named truth class on every scene |
| Nested child/parent | `childRecall >= 0.60`, `parentRecall >= 0.80` | `nested_bank_in_channel` (bank child, channel parent) |
| Coherence / components | `C_0.5 <= max(1, ceil(1.5 * C_truth))`; on single-region scenes `C_0.5 == 1`; `largestShare >= 0.85`; `islandArea <= 0.02` of domain | all scenes |
| False rings | `falseRings == 0` | `flat_shelf_sparse` |
| Leakage | `leakArea <= 0.15`, `missArea <= 0.20`, `pen95 / w_chart <= 0.50`, `contourLeakRate <= 0.10` | single-region classes on non-nested scenes |
| Nested cross-talk | off-target `Xt(r<->s) <= 0.10` of context truth area for each direction | nested scene and parent/child pair |
| Transition / continuity | `J95 <= 0.25`, `Jmax <= 0.60`, `w_eff / h_med >= 0.5`, `w_eff / w_ref <= 0.75` | all classes with truth boundary (w_ref = scene feature width; also report /w_chart) |
| Stability | `|Delta IoU| <= 0.10` under 30 % sounding drop and under one mesh refinement/coarsening ring; `Delta C_0.5 <= 1`; at least 2 of 3 adjacent nominal-scale parameter cells pass identity | all scenes/classes |
| Asymmetry demonstration | for a directed `K`: `childRecall` or nested `softIoU` improves >= 0.10 absolute over symmetric `K`, while `parentRecall` drops <= 0.05 and nested off-target `Xt` does not increase | `nested_bank_in_channel` (B, C, E variants) |
| Runtime | median per scene-candidate <= 2 s and full sweep <= 180 s on the dev box (else report and optimize/reduce grid, never drop scenes) | all |

**Negative-control assertions** (must hold or the scorer/metric is declared buggy before ranking):

- binary truth indicator: fails continuity/width (`J95 > 0.5` or `w_eff/h_med < 0.5`);
- random field: fails identity (`softIoU < 0.35` on truth classes);
- constant field: fails identity and component/leak gates;
- `#218` hand-ramp baseline: expected to fail coherence/islands/leak on at least the flat-shelf,
  channel and nested scenes (if it unexpectedly passes, record why before trusting the metric).

**Artifact census:** every scene/family run also counts the #219 §6 artifacts: isolated triangle
components, closed false rings around soundings, channel-merged-with-slope area (leak into
non-channel truth), gap bridges (components merged vs truth), wall-crossing area, persistence-erased
nested bank (`childRecall` drop), and phase collapse/constant field. The report must show these
counts beside the pass/fail gates, not only IoU.

## 4. Run order, determinism, and artifacts

1. Write `backlog/glm/221/LEDGER.md` with pre-run predictions per family (which scenes should pass /
   fail and why, including which artifacts each method should show).
2. Implement plug-ins + `backlog/glm/221/run_sweep.py` consuming #220's scene/scorer API; add
   `SCENE_MAP.md`; keep truth outside candidate input; fixed seeds/orders.
3. Run one command: `PYTHONHASHSEED=0 python3 backlog/glm/221/run_sweep.py
   --out backlog/glm/221/RESULTS.md --json backlog/glm/221/RESULTS.json`. Repeat and diff
   `RESULTS.json` byte-identical.
4. Produce `backlog/glm/221/RESULTS.md`: per-scene/per-family gate matrix (worst-case), parameter
   envelope, nested directional table, artifact counts, runtime, and a Pareto trade-off table
   (identity, continuity/width, fragmentation, leakage, stability, runtime). Gate PNGs (truth vs
   candidate field per family on `flat_shelf_sparse`, `nested_bank_in_channel`,
   `bay_wall_channel`) go to `gates/221/` with a short gallery note in `RESULTS.md`; bulk outputs
   stay out of git.
5. Write `LEDGER.md` conclusion: which family/parameter cells pass which scene gates, where each
   breaks, whether E1–E6 in #219 hold, and an honest list of open questions (scale transfer to real
   ENC, directed `K` identifiability, in-loop cost). Do **not** name a winner; give measurable
   trade-offs for the author/dispatcher.

## Boundaries

- No edits to `src/interpolate/local_relax.*`, `src/interpolate/insert_scheduler.*`,
  `src/geomorph/*`, `src/cdt.*`, `src/params/*`.
- No edits to #220 files (`backlog/glm/220/`, `tests/fixtures/synthetic/regions/`); adapt in #221.
- No truth leakage into candidate inputs; no pipeline math in `tools/*.py`; Python prototypes live
  only under `backlog/glm/221/` (and `scratch/` if needed per AGENTS).
- Product default frozen per `#161`; no promotion or `DECISIONS` default change in #221.
- No `git push` conflict resolution with `--force`; no `--force` anywhere.

## Check soundings (Промер)

- `PYTHONHASHSEED=0 python3 backlog/glm/221/run_sweep.py ...` reproduces `RESULTS.json` twice
  byte-identical; `RESULTS.md` contains every scene × family × variant row and negative-control
  rows, with zero silently skipped scenes.
- `RESULTS.md` states per-scene pass/fail for each gate above, nested directional matrix and
  artifact counts, plus gate PNG paths.
- `LEDGER.md` has predictions written before the run and post-run comparison/verdict.
- `bash scripts/check.sh` green; `git push origin HEAD:master` (no `--force`).

## Open questions carried from #219 (to answer with sweep evidence, not guesses)

1. Can chart-only unary evidence (no truth) separate all six regimes on coarse charts, or does the
   synthetic testbed overstate what sparse contours/soundings reveal (especially pit vs bank and
   channel witness sparsity <1 % in #217), evaluated only within the ≤50 m product depth band?
2. What sets the directed permeability matrix `K_{r->s}` so it transfers across scales/scenes
   instead of being fitted to one synthetic nested scene? Test constant `K` vs geometric-feature-
   modulated `K(x)` in the sweep; never fit on held-out real charts.
3. Is a single non-exclusive field + directed `K` enough for both bank-in-channel and
   channel-in-bank, or is a two-level hierarchy required?
4. How often must region fields be refreshed during `#216`'s greedy insertion loop (global
   precompute vs local ball refresh) and does P1 interpolation of fields onto new vertices preserve
   the metrics? #221 measures offline field quality only.
5. Does any family keep the wall/coast boundary condition correct on `bay_wall_channel` without
   destroying continuity at barriers? Compare natural vs barrier-pinned variants explicitly.
