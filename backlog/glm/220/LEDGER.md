# LEDGER — #220 synthetic morphology testbed

Scope: read-only census of existing geomorph modules + #218 hand-ramp baseline on a deterministic
synthetic scene set with known truth; no edits under `src/*`. Instruments added: `tools/regions_bench.cpp`
(C++ face census over existing modules), `tools/grid_to_chart.cpp --extra` (walls/coast/extra soundings
for chart fabrication), `backlog/glm/220/*` (scene generator, candidate palette, scorer, gates, profiles).

Frozen inputs: `tests/fixtures/synthetic/regions/{scene}.{chart,grid,members.npy}` for 8 scenes
(`flat_shelf`, `linear_slope_stripes`, `curved_basin`, `trapezoid_channel`, `bank_in_channel`,
`pit_in_shelf`, `bank_on_slope`, `bay_wall_channel`), 121x101 grid, 10 m cells (1200x1000 m).
Truth = continuous memberships for 7 classes (`shelf,slope,channel,pit,bank,bay,wall`), uint8 0..100
in `.members.npy`. Chart-only inputs contain only contours, soundings, walls/land (never truth
memberships).

Commands:
- `bash backlog/glm/220/run_sweep.sh` — fields + scoring + 179 gate/profile PNGs + `RESULTS.md` (~46 s;
  `SKIP_PLOTS=1` ~6 s).
- `bash backlog/glm/220/verify_sweep.sh` — reruns the sweep twice and asserts byte-identical
  `summary.tsv` + profile TSVs and pixel-identical gate PNGs.
- `python3 backlog/glm/220/scenes.py` — regenerates the committed fixtures deterministically.

## Hypotheses (written before the census runs)

- **H1 (per-face modules fragment).** `feature_label`, `corridor`, `curvature`, `bank_pit`, `flow_accum`,
  `merge_tree` will emit scattered per-face labels on wavy contours, nested rings and smooth slopes;
  connected-component counts at 0.5 will be high and recall low, because no spatial smoothness or
  persistence of region identity exists in the classifier.
- **H2 (#218 ramps: contiguous on simple regimes, absent for bank/pit/wall, partition-of-unity
  cannot nest).** `cand_218_ramp` should form connected shelf/slope/channel fields where the chart
  bracket/parallel features are meaningful, but its four regimes (`shelf,linear,curved,channel`)
  have no `bank`, `pit` or `wall` class; on `bank_in_channel` the bank core either steals the channel
  regime or is erased, and both memberships cannot coexist because `Σm=1`.
- **H3 (plain diffusion fixes noise, not missing evidence).** Screened-Poisson/harmonic smoothing of a
  feature score should reduce island counts, but widen boundaries, lower localized IoU, and cannot
  create a class that was absent from the source score; coarse whole-map smoothing should blur more
  and fail the localized macro IoU.
- **H4 (metric).** Full-domain mean IoU is fooled by constant/random/coarse fields (truth shelf/slope
  fills the domain, so a random field gets ~0.5). The discriminating metrics should be **localized
  macro IoU** (channel/pit/bank/bay/wall), **component counts at 0.5**, **transition width**, **gap
  recall**, and the nested cross-section TSV/PNG. Calibration with truth-derived good fields
  (`calib_truth`, `calib_truth_blur`) must sit clearly above all negative controls.
- **H5 (#142 chain seeding).** The #142 profile chain relies on `floodFlatClass == 1` pit pockets
  (faces with three equal-level vertices); on raw marching-squares charts those flat triangles are
  rare, so `m_chain` should be ~0 almost everywhere and #218 channel will depend on network/corridor
  witnesses only.

## Results (measured; full tables in `RESULTS.md`, `summary.tsv`)

### Calibration of the scorer (same populations)

| field | localized macro IoU | mean IoU all | mean comp@0.5 | mean width m | total islands@0.5 |
|---|---:|---:|---:|---:|---:|
| calib_truth | 1.00 | 1.00 | 1.2 | 26.1 | 0 |
| calib_truth_blur | 0.94 | 0.96 | 1.2 | 38.2 | 0 |
| screened_poisson | 0.19 | 0.44 | 3.2 | 82.7 | 23 |
| coupled_diffusion (prototype) | 0.18 | 0.42 | 3.1 | 101.2 | 22 |
| neg_coarse_smoothing | 0.17 | 0.43 | 1.8 | 233.4 | 15 |
| corridor | 0.12 | 0.21 | 1.1 | 0.0 | 5 |
| feature_label | 0.09 | 0.14 | 1.6 | 0.0 | 7 |
| neg_random | 0.13 | 0.28 | 840.0 | 8.1 | 7531 |
| cand_218_ramp | 0.06 | 0.17 | 2.7 | 21.2 | 11 |
| neg_218_threshold | 0.06 | 0.17 | 2.7 | 0.0 | 11 |

Conclusion of the calibration test: the metric separates a truth-like good field (localized IoU 0.94,
1.2 components, 38 m transition) from every negative control (localized IoU <= 0.17; random fragments
into ~840 components; coarse smoothing widens to 233 m; per-face #218 threshold collapses transition
width to 0 while missing classes). Full-domain mean IoU alone is not enough (coarse smoothing 0.43
vs screened 0.44; random gets 0.50 on the full-frame `flat_shelf` truth), so the summary table always
reports localized macro IoU plus components/width/gap/profile.

### Baseline census: where existing modules break

- **`feature_label` / `feature_label_coherent`.** On `flat_shelf` shelf IoU = 0.00 (the enum's `Flat`
  means equal-level triangle faces, not a continental shelf; the gently sloping shelf is labelled
  `Slope` or `Unknown`). `Unknown` occupies 30–67 % of sampled cells on every scene because the
  hull/frame gate excludes faces touching the chart frame. On wavy `linear_slope_stripes` slope is
  split into 11 components (`IoU 0.64`), on `bank_in_channel` bank into 14 components (`IoU 0.04`)
  and channel into 5 (`IoU 0.51`); on `bank_on_slope` slope 4 components, bank 4 (`IoU 0.15`);
  on `bay_wall_channel` channel/bay/wall all `IoU 0.00` (wall class is never emitted by
  `classifyFace`; coast/quay observations are 0 cells). Coherence demotion only removes small
  Channel/Ridge components; it never creates Shelf/Pit/Wall or repairs nested Bank inside Channel.
- **`corridor`.** Per-face plan-curvature sign + closure is the continuity bottleneck:
  `linear_slope_stripes` slope splits into 9 components (`IoU 0.84`); `curved_basin`
  slope 1 component but bay 0 (`corridor` has Pit, not basin/bay); `bank_in_channel` bank 23
  components (`IoU 0.28`, 12 islands) and channel 15 (`IoU 0.16`); `bay_wall_channel` channel 45
  components (`IoU 0.17`, 21 islands); `bank_on_slope` slope 19 components despite IoU 0.89.
  Mechanism: contour stripes and bank/pit shoulders flip the sign of one-face curvature; no closure
  scale bridges the contour gaps.
- **`curvature`.** Signed plan-curvature/bank membership is fragmented even at 3 scales:
  `bank_in_channel` bank 24 components / 13 islands and channel 25 / 3; `pit_in_shelf` pit 28
  components / 20 islands (`IoU 0.14`); `bank_on_slope` bank 16 / 12; `bay_wall_channel` channel 69
  and 53 islands; channel and pit share the same negative-curvature sign, so one score cannot
  separate them.
- **`bank_pit` (flat/lift).** Effectively silent on the smooth chart surfaces: nonzero cells are
  0–149 per scene (`flat_feat`: pit 1 cell, bank_on_slope 23, bay 121; `lift_feat`: pit 1,
  bank_on_slope 12, bank_in_channel 40). `detectFlatFeatures` needs a triangle with three vertices
  at the same contour level; raw marching-squares charts have almost none on smooth bowls/ridges,
  so lifts never fire (Iou ~0.00 on pits/banks).
- **`flow_accum`.** `flow_ch` is sparse and coastal/boundary-dominated (0 cells on `flat_shelf` and
  `trapezoid_channel`, 25 on `curved_basin`, 79 on `bank_in_channel`, 362 on `bay_wall_channel`);
  channel localized IoU ~0.0–0.1 with 2–8 components; sink faces are broad (pits/basins/flats), not
  class-specific.
- **`merge_tree`.** Flood persistence gives nested broad basins/crests (mean comp@0.5 ~1) but cannot
  separate channel vs pit vs basin (deep persistence mapped to both); localized IoU ~0.07, gap recall
  0.09. It is a region hierarchy, not a class field.
- **`thalweg` network / `skeleton`.** `persistentNetwork` channel coverage marks 325–2742 sampled
  cells (0 on flat shelf/curved basin/pit shelf), but as a thin line network it gets channel IoU
  ~0.0–0.1 and 2–3 components. `contourSkeleton` covers 276–5965 cells = inter-contour medial
  strips (the #217 strip-network finding reproduced); `thalwegOnFlats` shrinks it to 0–554 cells and
  is 0 on 4 of 8 scenes. Line skeleton is not a region membership.
- **`profile_chain` (#142).** `chain_ch > 0` in **0 / 12221 cells on every one of the 8 scenes**.
  The seeding path needs flat pit pockets; with no flat triangles there are no pockets → no chains.
  Consequently the #218 channel formula's 0.7·`m_chain` term contributes 0 everywhere on this
  testbed (H5 confirmed).

### #218 hand-ramp baseline and the nested bank

- `cand_218_ramp` handles `flat_shelf` reasonably (`IoU 0.79`) and `linear_slope_stripes`
  (`0.51`, but split into 37 components by wavy brackets), yet:
  - only 4 regimes exist (shelf/linear/curved/channel): **bank, pit and wall are structurally absent**
    (`bank_IoU=0`, `pit_IoU=0`, `wall_IoU=0` on every scene);
  - `curved_basin`: bay IoU 0.06, 6 components, 5 false islands; slope 0.38, 9 components;
  - `trapezoid_channel`: channel IoU 0.06, 8 components, 6 islands; shelf 0 (wide-strip scale
    `w>=800 m` not met on a 10 m chart ladder);
  - `bay_wall_channel`: bay IoU 0.03 (39 comp), channel 0.02, wall 0;
  - `bank_in_channel`: channel IoU 0.39 but 5 components; bank 0.00; at the bank core the profile
    shows candidate channel/bank = 0.00/0.00 (truth 1.00/1.00).
- Per-face thresholding of the same map (`neg_218_threshold`) removes all transition band (`width 0`)
  and does not improve any IoU — expected for a partition-of-unity map.
- **Structural cause of the nested-bank failure:** #218 is a partition of unity (`Σm=1`), while the
  truth on `bank_in_channel` has channel=1 **and** bank=1 at the bank core. Existing modules also
  commit one label per face: `corridor` at the core gives channel/bank = 0.00/1.00, `feature_label`
  0.00/1.00, `curvature` 0.00/1.00; `screened_poisson` gives 0.17/0.64, `coupled_diffusion` prototype
  0.19/0.66 — coexistence exists in the non-normalized fields but neither method has a good channel
  seed inside the shoal yet. The cross-section TSV (`gates/regions220/bank_in_channel/profiles/*.tsv`)
  is the acceptance eye for this: it reports both memberships at every point and shows 0/0, 0/1 or
  1/1 fingerprints directly.
- **Smoothing does not repair the source gaps.** Screened-Poisson and coarse smoothing reduce
  component counts on some scenes but blur transitions (mean width 83 m / 233 m vs calibration 38 m),
  drop gap recall from 0.97 to 0.65, and leave the localized macro IoU at 0.17–0.19: they smooth a
  score that still misses Bank/Pit/Wall and cannot represent nesting.

## Metric that separates hypotheses

1. **Localized macro IoU** (equal weight channel/pit/bank/bay/wall) — prevents full-frame shelf/slope
   from hiding misses; calibration 0.94 vs best negative 0.17.
2. **Connected components at 0.2/0.5/0.8 + false-island count** — catches per-face fragmentation
   (random 840 comp; corridor 45 on bay channel; feature_label 14 on nested bank) while a good
   region field has 1 component per class.
3. **Boundary transition width** — separates smooth region fields (38–100 m at 10 m grid) from hard
   per-face thresholding (0 m) and coarse diffusion (233 m).
4. **Gap recall (>150 m from chart soundings)** — measures continuity where no sounding anchors the
   surface; good field 0.97 vs coarse/screened 0.65.
5. **Nested cross-section memberships (TSV + PNG)** — the only metric that exposes coexistence vs
   partition: truth channel=1, bank=1 at `s=0`; a candidate must not set one to zero to raise the
   other.

## Side findings (for the author; no src edits made in #220)

1. **`generalizeContour` drops closed rings at large tolerance.** In
   `src/contour_generalize.cpp`, `douglasPeucker` on a closed stitched chain has `a == b` (first ==
   last point): every `crossSq` is 0, `bi` collapses to the first interior point, and `farther`
   rejects it when adjacent spacing < eps → ring generalizes to 0 segments. Reproduced directly:
   pit level 10 (`140` raw segments → `0` generalized at `epsGrid=600`; open level 9 → `7`).
   The committed scene charts therefore skip generalization (`--target-scale-denom 0`) so closed
   bank/pit/basin rings exist; fix should split closed rings at the farthest point before DP and
   add a closed-ring fixture test.
2. **`feature_label` never emits `BathyFeature::Wall`.** `classifyFace` has no wall branch; wall/coast
   regime is 0 cells on every scene including `bay_wall_channel` where walls/land exist.
3. **Base chart soundings are extrema-only.** `buildSparseChart` / `cartographicSoundings` only emit
   local pit/bank candidates, so monotone shelf/slope charts get zero cartographic soundings from the
   fabricator unless caller adds them (the testbed does via `grid_to_chart --extra SOUNDING`).
4. **`feature_label` frame gate removes large areas on sparse charts** (30–67 % of sampled cells
   `Unknown` because a face touching the frame is excluded; sparse contour charts have large
   frame-spanning faces).

## Files

- `tests/fixtures/synthetic/regions/` — committed 8 scenes: `*.grid` (dense truth surface),
  `*.members.npy` (truth soft memberships, shape 7×101×121), `*.chart` (chart-only input).
- `backlog/glm/220/scenes.py` — deterministic scene/chart regeneration.
- `tools/regions_bench.cpp` (+ CMake target in labs) — per-face existing-module + source-chart
  feature TSV; `tools/grid_to_chart.cpp --extra` adds walls/land/soundings during fabrication.
- `backlog/glm/220/candidates.py` — pluggable candidate registry (`@register("name")`); scorer reads
  the registry so #221 methods plug in without changing `score.py`.
- `backlog/glm/220/score.py`, `plot_gates.py`, `profiles.py`, `report.py`, `common.py`, `chartplot.py`.
- `backlog/glm/220/summary.tsv` (deterministic metrics), `timing.tsv` / `sweep_time.txt` (machine
  timing), `RESULTS.md` (tables + paths), `run_sweep.sh`, `verify_sweep.sh`.
- Gates (gitignored, regenerated): `gates/regions220/<scene>/truth.png`, `<candidate>.png`;
  `gates/regions220/bank_in_channel/profiles/<candidate>.{tsv,png}`.

## Handoff to #221

To add a method: add a function in `candidates.py` decorated with `@register("name")` returning
`{class: 2D array [0,1]}` from the chart-only `feat` dict (`regions_bench` columns); rerun
`SKIP_PLOTS=1 bash backlog/glm/220/run_sweep.sh` for seconds, then full sweep for gates/profiles.
Non-normalized class memberships are expected (do not force `Σ=1`); check `summary.tsv` localized
macro IoU + components@0.5 + width, `bank_in_channel` profile core values (both channel and bank
must remain >0), and gate PNGs for breaks across contours/sounding gaps.
