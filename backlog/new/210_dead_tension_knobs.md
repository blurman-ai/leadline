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
- [ ] For each of the two: either wire it and add a test that changing it changes the output on a fixture,
      or delete the schema row (a knob that cannot act is a lie in `leadline params --json`).
- [ ] `tests/param_schema_test.cpp` proves the surviving knobs are live; the parameter hash changes only
      for the rows that stay.

## Rules
Removing a schema field changes the params hash — say so in the commit and in `THIRD_PARTY`/`DECISIONS` if
a stored hash elsewhere depends on it.
