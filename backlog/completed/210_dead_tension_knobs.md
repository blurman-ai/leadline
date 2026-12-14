# 210 — two `tension` parameters do nothing: wire them or remove them from the schema

- Stage: 4
- Module: INTERPOLATE
- Complexity: quick_win — `src/interpolate/tension_surface.cpp` (evidence pointer / AMLE call), `src/densify.cpp` (entry), `src/params/param_schema.cpp` (schema rows)
- Depends: —
- Blocks: every bench that varies these knobs and concludes "no effect"
- Wave: 1 of the post-#172 wave
- Touches: `src/interpolate/tension_surface.cpp`, `src/densify.cpp`, `src/params/param_schema.cpp`, `tests/param_schema_test.cpp`
- Executor: agent
- Filed: 2026-12-14, found while sweeping the #172 scenes
- Closed: 2026-12-14

## Goal
Two flags accepted by the schema change nothing on the product surface, so a reader who sweeps them
concludes "the knob does not matter" when in fact it is not connected:

1. `--tension-profile-warp-weight` (`profileWarpWeight`): the warp needs `gctx.sourceHeightEvidence`, which
   the `tension` registry entry never passes (`src/interpolate/tension_surface.cpp:1178`), so any weight is
   inert on `--surface tension` (it is wired for the `canonical` path only).
2. `--tension-amle`: 20 and 200 iterations both reproduce the base rows **byte for byte** on `trench_80`.

## Why (evidence)
```
headline_stage4 --chart trench_80 --truth-grid ... --surface tension --tension-amle 200
  → STATS diff_product_truth_rmse 1.2943362, product_detail "free 1520, pcg 250, ... clamps 15"
headline_stage4 ... (defaults)  → identical
```
Same for `--tension-profile-warp-weight 1.0` (identical to defaults on all three #172 scenes).

## Definition of Done
- [x] For each of the two: either wire it and add a test that changing it changes the output on a fixture,
      or delete the schema row (a knob that cannot act is a lie in `leadline params --json`).
- [x] `tests/param_schema_test.cpp` proves the surviving knobs are live; the parameter hash changes only
      for the rows that stay.

## Rules
Removing a schema field changes the params hash — say so in the commit and in `THIRD_PARTY`/`DECISIONS` if
a stored hash elsewhere depends on it.

## Outcome (2026-12-14)

- `--tension-amle` (`amleIters`) is live: `solveAmle` runs after the tension PCG solve instead of before
  it, where PCG converged back to the same tensioned-spline solution and erased the AMLE passes. At
  `--tension-pcg 0` the result is unchanged (harmonic warm start followed by AMLE); at the default PCG cap
  changing `amleIters` now changes the fixture depth vector
  (`tension_surface_amle_iters_changes_solution_on_fixture`).
- `--tension-profile-warp-weight` (`profileWarpWeight`) is removed from the schema together with its dead
  soft-target code (`addProfileWarpGuidance`, `GeomorphCtx::sourceHeightEvidence`,
  `TensionOdtCache::heightEvidence`): the plain tension surface never produces strip-warp evidence, so the
  row could not act on `--surface tension`. The scheduler's `--sched-profile-warp` stays live and its
  `kProfileWarpedStrip` audit bit is kept.
- Removal of the schema row changes the declared parameter set: canonical params hash
  `f5d8710b138ede08 -> 330c5aec8e25ff1b`, tension params hash `542872ad4a03e044 -> 8b6200bb337bbfd7`.
  No stored hash elsewhere in the tree depended on them; the product default is unchanged (#161).
  `param_schema_tension_amle_survives_and_dead_profile_warp_row_is_gone` asserts the surviving CLI flag
  parses and the removed key is unknown.

## How it works

- `src/interpolate/tension_surface.cpp` (`solveFieldInSpace`): harmonic warm start -> FC penalty and
  geometry targets -> PCG tension solve -> optional `solveAmle` -> depth-power inverse transform ->
  bracket/DEPARE clamp. AMLE only updates free vertices and is clamped afterwards, so originals stay
  exact and the bracket invariant holds.
- `src/params/param_schema.cpp`: the `profileWarpWeight` tension row is gone; `amleIters` remains the one
  opt-in P12 knob. `TensionOdtCache` no longer carries an evidence vector, because the plain tension path
  never builds scheduler height evidence.

## Diagnostics

- Unit fixture: `leadline_tests` case `tension_surface_amle_iters_changes_solution_on_fixture` compares
  `amleIters = 0` and `20` on `enc_us5ny1cm_sub.chart` and requires identical nodes, different free depths
  and exact originals. `param_schema_tension_amle_survives_and_dead_profile_warp_row_is_gone` checks the
  CLI row and hash values in `param_schema_round_trip_hash_is_stable`.
- Real-chart check: `tests/param_schema_test.cpp` pins the new hashes; `scripts/check.sh` builds and runs
  the full suite.
