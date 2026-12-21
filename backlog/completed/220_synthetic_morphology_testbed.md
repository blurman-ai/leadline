# 220 — Synthetic morphology testbed for continuous landform regions and regime coupling

> **Closed 2026-12-21 as done (landed 2026-12-15, `79c7c22`/`7daebb7`: `tests/fixtures/synthetic/regions/`, scorer, and `backlog/glm/220/`).**

- Stage: 4 product surface (GEOMORPH lab testbed; no product code)
- Size: one agent-day
- Depends on: `#217` (real-chart control zones), `#218` (hand-threshold baseline to beat),
  `docs/refs/SYNTHETIC_FIXTURE_DESIGN_DIGEST.md`, `src/validate/lab_scene.*`, `tools/grid_to_chart.cpp`
- Filed: 2026-12-15 (author steer, dispatcher)

## Why

Neither the old per-face classifier (`#217`) nor the `#218` smoothstep map has a place where a
variant can be judged in seconds against known truth. The author's direction (2026-12-15): try all
variants on synthetic data, fast, with truth labels for slopes, channels, pits, banks, bays and
walls, including nested combinations such as a bank inside a channel; then choose what to carry to
real charts. The testbed is the instrument that makes that sweep cheap.

## Deliverables

1. **Synthetic scene set** (deterministic generator + committed small fixtures under
   `tests/fixtures/synthetic/regions/`; bulk scenes regenerable in `data/` or `tmp/`): each scene
   has a dense truth surface, truth region memberships per class, and a chart-only input built by
   the existing fabrication path (`tools/grid_to_chart.cpp`: contours + soundings + walls/coast,
   never truth raster into the pipeline). Minimum scenes:
   - flat shelf with sparse soundings (no fake rings);
   - linear slope, including wavy survey-stripe contours (`trench_80`-like);
   - curved basin / bend;
   - trapezoid channel with horizontal bed across a shelf;
   - **bank inside a channel** (nested opposite regime);
   - depression/pit in a shelf, bank/shoal on a slope;
   - bay bounded by coast/headland and a wall-cut channel (quay/wall interacts with a regime).
2. **Scoring harness** in `backlog/glm/220/` (Python prototype allowed here for speed; no pipeline
   math in `tools/*.py`): given a candidate soft field on a scene, report per-class soft IoU /
   precision / recall against truth, number and size of connected components at each level
   (fragmentation and islands), boundary transition width, continuity across sounding gaps, and
   runtime. One full sweep of all scenes and candidates must finish in seconds to tens of seconds.
3. **Baseline census** on all scenes with existing modules (`feature_label`, `bank_pit`,
   `curvature`, `flow_accum`, `merge_tree`, `thalweg`, `skeleton`, `corridor`) and with the `#218`
   hand-ramp formulas: where each fragments, where it puts false islands, where it misses the
   channel or the nested bank. Written to `backlog/glm/220/RESULTS.md` + `LEDGER.md` with gate PNGs
   (truth vs field per scene).
4. **Palette of candidate fields left runnable** in the harness so `#221` can plug new methods in
   without rewriting the scorer; include at least one smooth regularization baseline (e.g. harmonic
   / screened-Poisson smoothing of a feature score) to show what plain diffusion does and does not
   fix.

## Boundaries

- No edits to `src/interpolate/local_relax.*`, `src/interpolate/insert_scheduler.*`,
  `src/geomorph/*`, `src/cdt.*` (read-only audit of them is fine).
- No hard-coded truth leakage: chart-only input files must not contain the truth memberships.
- Small fixtures committed; raw bulk output stays in `data-local/` or `tmp/`.

## Check soundings (Промер)

- `backlog/glm/220/run_sweep.sh` (or equivalent) reproduces `RESULTS.md` deterministically; rerun
  diffed byte-identical on the summary table.
- Gate PNGs exist for every scene and baseline; `RESULTS.md` states the per-scene failure counts.
- `bash scripts/check.sh` green; `git push origin HEAD:master` without `--force`.
