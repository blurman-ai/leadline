# #221 scene map, declared scales and sweep conventions

No `#220` fixture or scorer file is modified. Semantic IDs of ticket `#221` map to the committed
`#220` scenes (`tests/fixtures/synthetic/regions/`):

| #221 semantic ID | #220 fixture / chart | active truth classes | w_chart (m) | w_ref (m) | h_med (m) |
|---|---|---|---|---|---|
| flat_shelf_sparse | `flat_shelf` | shelf | 936.3 | 1200 | 10 |
| linear_slope_wavy | `linear_slope_stripes` | slope | 114.4 | 1000 | 10 |
| curved_basin_bend | `curved_basin` | slope, bay | 165.0 | 600 | 10 |
| trapezoid_channel_shelf | `trapezoid_channel` | shelf, channel | 166.7 | 270 | 10 |
| nested_bank_in_channel | `bank_in_channel` | shelf, channel, bank | 128.3 | 290 | 10 |
| pit_in_shelf | `pit_in_shelf` | shelf, pit | 336.6 | 200 | 10 |
| bank_on_slope | `bank_on_slope` | slope, bank | 117.6 | 300 | 10 |
| bay_wall_channel | `bay_wall_channel` | shelf, channel, bay, wall | 87.4 | 230 | 10 |

Depth band: every scene truth depth is <= 24.75 m (fixture grid max; shallowest -13 m on charted
land) and every charted contour level is <= 20 m; all scenes, truth and gates stay inside the
product cap `maxDepth = 50 m` (#082). No 100 m levels or legacy 100 m zones enter this sweep.

## Declared scales

- `w_chart = A_domain / L_contour`, where `A_domain` is the sampling-grid domain area (1200x1000 m)
  and `L_contour` is the total length of all charted `DEPCNT` polyline segments. This is a
  chart-only mean contour-strip width (metres).
- `h_med = dx = 10 m` — the sampling-grid node spacing used by the `#220` scorer as the area
  measure. On the coarsening-ring run `h_med = 20 m`, `nx=61`, `ny=51`.
- `w_ref` — declared scene landform feature width (metres) from the synthetic scene design; used
  only in the gate `w_eff / w_ref <= 0.75`, also reported with `w_eff / w_chart`.
- Candidate scales use only `w_chart` / `h_med` (grid parameter factors in `meta.cells`).

## Candidate input and truth isolation

Candidate inputs are chart-only `regions_bench` TSV columns (chart P1 surface and source-chart
features) plus chart geometry (`CONTOUR`, `SOUNDING`, `WALL`, `LAND`) parsed in `features.py`.
No `*.members.npy` or `*.grid` truth is passed to any candidate; `run_sweep.py` uses a
`GuardedFeat` mapping that rejects keys containing `truth/member/answer/ground`, asserts each
`run(feat, params)` has two parameters, and loads truth only afterwards for `metrics.py`.

## Candidate families, grid and nominal cells

All 57 cells are in `RESULTS.json` under `meta.cells`; each scene runs every cell.

| family | variant axis | swept grid | nominals |
|---|---|---|---|
| A screened Poisson | `box`, `simplex` | `l_lambda = {0.5,1,2} * w_chart` | `A_box_l1` (`l=1*w_chart`) |
| B directed label propagation | `sym`, `dirA`, `dirB` | `l_lambda = {0.5,1,2} * w_chart` | `B_sym_l1` |
| C phase-field | `sym`, `dirA`, `dirB` | `eps = {0.5,1,2} * h_med` x `lambda_d = {0.5,2} * u_scale` | `C_sym_eps1_ld2` |
| D persistence | `filtration` (no K matrix in pre-declared grid) | `sigma = {0.5,1,2} * w_chart` x pre-smoothing `{1,2}` rings | `D_r1_sig1` |
| E anisotropic CED + flow | `sym`, `dirA`, `dirB` | `alpha = {0.05,0.2,0.5}` x `rho = {0.5,1} * w_chart` | `E_sym_a0.2_rho1` |

`K_sym` = all ones; `K_dirA` = `K_bank->channel=1.0`, `K_channel->bank=0.25`; `K_dirB` reversed
(other off-diagonals 1.0). `u_scale` is the robust IQR of the shared unary layer over water in
the scene (`features.build_unaries`); `lambda_d` is a dimensionless multiple of it. `C` does not
sweep 1.0 on `lambda_d` (pre-declared `{0.5,2}`); its nominal is the high-fidelity `2` cell.
`D` has no directed-permeability variant in the pre-declared grid (two filtrations and
persistence containment are intrinsic to D; its stability/envelope rows use the nominal cell).

## Stability and envelope conventions

- 30 % sounding drop: deterministic removal of chart `SOUNDING` entries with global index
  `i % 10 in {0,1,2}`; chart contours/walls/land unchanged. Features and each family nominal cell
  are rebuilt on the decimated chart and scored on the original truth.
- Coarsening ring: `regions_bench` at `61x51`, `dx=dy=20 m`; nominal families run on coarse
  features, fields are bilinearly interpolated back to the 121x101 scoring grid, then scored on
  the same truth sites.
- ±20 % envelope: nominal cell with every continuous swept knob multiplied by 0.8 and 1.2
  (`l_lambda`, `eps*lambda_d`, `sigma`, `alpha*rho`; discrete `K`, `rings`, `form` unchanged).
- Scale-axis stability: three adjacent nominal-scale cells per family (`l`, `eps`, `sigma`,
  `alpha`) counted for identity pass; gate requires >= 2/3 per scene.
- Barrier comparison on `bay_wall_channel`: `pinned` uses `WALL`/`LAND` barrier edges (the
  default grid conductance/geodesic block); `natural` disables them on the same chart-only
  features. Reported separately from the fixed gate matrix.

## Reproduce

```
PYTHONHASHSEED=0 python3 backlog/glm/221/run_sweep.py \
  --out backlog/glm/221/RESULTS.md --json backlog/glm/221/RESULTS.json
```

The runner builds `build/labs/regions_bench` if missing, regenerates chart-only feature TSVs under
`data-local/regions221/` (gitignored), writes gate PNGs under `gates/221/` (gitignored) and
machine timing to `data-local/regions221/timing.tsv`. `RESULTS.json` contains no wall-clock
timing and is byte-identical on repeat runs. `--skip-plots` skips PNG rendering.
