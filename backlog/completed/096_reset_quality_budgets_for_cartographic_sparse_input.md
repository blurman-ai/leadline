# 096 — Retune quality/RMSE budgets for cartographic sparse input

- Stage: tests / validation
- Module: TESTS / VALIDATE / GEOMORPH
- Complexity: medium
- Status: completed (superseded by the #154/#167 quality gate; backlog hygiene close 2026-12-09)
- Opened: 2026-06-24
- Related: 095, 086, 063, 038

## Context

After transition of synthetic chart from regular DEM soundings to cartographic sparse input, some old tests
no longer valid as hard gate. These tests were calibrated on previous formulation where naive TIN
received regular hint from DEM. Now DEM/truth should be oracle, not source.

## Temporarily loosened

- `carve_steiner_no_regression_on_seabed`: removed budget `violationsBefore >= 1` because selected node
  no longer must be false-barrier on new sparse scene.
- `sliver_refine_fan_iter_reaches_fixed_point`: old fixed-point in one 30-pass run no longer invariant
  on new geometry; kept check of valid monotone run.
- `headline_geomorph_beats_naive_in_channel_and_bank`: strict RMSE-win budget removed pending new regional
  calibration.
- `surface_diag_finds_folds_and_slivers`: expectation `geomorphBadFolds > 0` removed because `0` bad folds
  can be improvement, not failure.

## What to do

- Categorize tests into:
  - pure algorithm invariants;
  - diagnostic metrics;
  - budget/gate thresholds dependent on synthetic scene.
- For cartographic sparse input set new regional budgets:
  - channel;
  - bank/shoal;
  - wall/quay;
  - smooth slope.
- For sliver/carve choose stable fixture scenes where false-barrier/fixed-point actually exercise,
  not depend on random current synthetic map.
- Return hard gates only after visual and numerical calibration.

## Gate

- `leadline_tests` green.
- Separate report/comment with new baseline numbers.
- New hard assertions check stable properties of new formulation, not old regular DEM-grid.

## Test categorization (2026-06-24)

Split current tests into three buckets (to decide which can be hard, which are diagnostic until calibration):

- **Pure algorithm invariants (hard, independent of sparse scene):**
  - `cartographic_chart_test.cpp` (095, new): point roles, support-at-edge/cartographic-inside, channel+outside,
    relief spread, non-regular-grid, 5 m isobath ≠ wall. Stable properties of new formulation.
  - originals-exact / bracket / predicates / determinism (in own modules) — unchanged.
- **Diagnostic metrics (print numbers, soft assert — `isfinite`/`>=0`/monotonicity):**
  - `headline_geomorph_beats_naive_in_channel_and_bank` (RMSE-win removed, see baseline below).
  - `surface_diag_finds_folds_and_slivers` (`geomorphBadFolds>=0`).
  - `carve_steiner_no_regression_on_seabed` (removed `violationsBefore>=1`).
  - `sliver_refine_fan_iter_reaches_fixed_point` (kept monotonicity instead of fixed-point).
- **Budget/gate thresholds (depend on synthetic scene, RETURN after visual calibration 095):**
  - regional RMSE-budgets (channel/bank/wall/slope) — numbers in baseline below;
  - stable fixture scenes for sliver/carve where false-barrier/fixed-point actually exercise.

## Baseline numbers (measured 2026-06-24, headline_gate, 401², cartographic sparse)

| region | n      | RMSE naive | RMSE geomorph | MAE naive | MAE geomorph | reduction |
|--------|--------|-----------|--------------|----------|-------------|-----------|
| channel| 24391  | 1.295     | 1.361        | 0.849    | 0.936       | −5.1 %    |
| bank   | 8307   | 0.532     | 0.673        | 0.425    | 0.545       | −26.4 %   |
| slope  | 125880 | 1.332     | 1.473        | 0.827    | 0.940       | −10.6 %   |
| wall   | 2223   | 3.796     | 3.614        | 3.280    | 3.068       | +4.8 %    |

On honest sparse input geomorph currently loses to naive everywhere except wall (see JOURNEY 2026-06-24).
This means: hard-gate "geomorph beats naive" CANNOT be returned until real improvement of layer (083/085);
budget gates re-armed with numbers above with margin ONLY AFTER visual acceptance of scene 095.

## Status

- Done: categorization (above) + baseline numbers (above). `leadline_tests` green.
- Open (after gate 095): re-arm budget gates; stable fixture scenes sliver/carve.


## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

NOTE 2026-07-06 (#117): baseline table above still valid (base mesh unchanged, headline_gate
reproduces it exactly). New context for re-arming: the losses are now EXPLAINED (see 063 triage
note / #117) and the candidate levers measured (bandwidth 0.35, chart bracket on slopes, 092
profiles). Do NOT re-arm budgets before 092/091 land — the numbers will move.
CHECK SOUNDING: headline_gate 401 table + upscale_lab --real CV on US5CA13M/US5NY1CM/US4AK3DA (worst-case
per region, per chart).

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Verdict: superseded — its sparse-input budget premise belongs to the July estimator line; the binding quality gate is now the #154 two-axis corpus gate, with split/CIs owned by #167.
