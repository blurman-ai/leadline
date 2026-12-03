# 152 — Productionize and corpus-test greedy edge-split insertion

- Stage: 4 (geomorphology/advisory surface)
- Module: INTERPOLATE / VALIDATE
- Complexity: medium-large
- Depends on: `backlog/glm/greedy_edge_split/REPORT.md` cycles 1-5
- Blocks: any reconsideration of the `leadline densify` default; Stage-5 navigation work remains deferred
- Status: new

## Goal

Move the selected greedy edge-split mechanism out of `tools/patch_lab.cpp` into a reusable
`src/interpolate` module, expose only numeric insertion parameters, and run the binding 15-pair
Band 3/4 → Band 5 corpus promotion measurement.

## Canonical mechanism

One insertion operator, not a set of regime booleans:

1. priority queue over free interior water edges by unnormalized `tau = |dz| * max(0, phi)`;
2. split the highest-tension edge at the snapped integer midpoint;
3. initial height is edge-linear P1 (`0.5 * (zA + zB)`), so the split itself is surface-preserving;
4. immediately relax the inserted vertex height with the dimensionless tethered prior (`sigma`) inside
   its hard local bracket;
5. immediately repair only sliver topology with local flips (20-degree minimum-angle rule);
6. accept an insertion only if its measured energy gain exceeds the point cost (`mu` or `mu_rel`).

Numeric parameters allowed: insertion budget, absolute/relative point cost, prior uncertainty `sigma`,
spacing/span thresholds, and safety-clamp limits. Mechanism booleans (`xy`, hinge placement, batch mode,
queue-order modes, no-z/no-flip ablations) do not enter production.

## Required work

1. Extract the winner from `tools/patch_lab.cpp` into `src/interpolate/greedy_split.{h,cpp}`.
2. Reuse the existing immutable-original, exact-orientation, bracket, deterministic, and inversion
   invariants. Add unit tests that fail if any invariant is weakened.
3. Add `greedy` as a `crossband_bench` variant; do not change the `leadline densify` default yet.
4. Run all 15 Band 3/4 → Band 5 pairs. Report geomean RMSE ratio versus naive P1, worst cell,
   over-depth p95/max, absent-isobath deviation, inserted count, wall time, and invariant counters.
5. Promote only if geomean < 1.0, no cell worse than +2%, invariants pass, and a gate image exists in
   `gates/`. Otherwise record the negative result and keep naive P1.

## Explicit non-goals

- no Stage-5 navigation/passability implementation;
- no revival of Powell-Sabin, the Wendland residual field, or the orphaned strip residual prior;
- no default flip based on patch-only smoothness metrics;
- no chart-specific constants.

## 2026-12-03 implementation checkpoint

Implemented in the working tree (uncommitted):

- `src/interpolate/greedy_split.{h,cpp}`: production module with numeric-only parameters (`insertionBudget`, `pointCost`, `relativePointCost`, `priorSigma`, `maxPriorShiftFraction`). No mechanism booleans.
- `tests/greedy_split_test.cpp`: originals exactness, bracket/inversion invariants, energy reduction, determinism, zero-budget no-op.
- `tools/crossband_bench.cpp`: `--variant greedy` and numeric `--greedy-budget N`; default production `leadline densify` remains naive.
- `CMakeLists.txt`: module and tests registered.

Verification on `build_rel`:

- full `leadline_tests`: 408 tests, 0 failed;
- real pair `GR4APP12 -> GR5V6K02`, `--variant greedy --greedy-budget 4`: kept=4, zMoves=7, flips=26, EU `212811 -> 208929`, bracket violations=0, originals moved=0, inverted triangles=0; greedy time 3.37 s, whole bench 5.70 s;
- `git diff --check`: clean.

Important runtime finding: the first direct extraction rebuilt the whole edge/face topology after every local flip. On the real GR4APP12 mesh (~46k nodes) this costs roughly 0.8-1.0 s per accepted insertion, so the default 1024-point budget is not yet corpus-viable. An attempted incremental flip bookkeeping optimization corrupted edge orientation/incidence and was deliberately reverted rather than kept as a fourth patch. The correct next tail is a separately tested local topology updater (or a bounded local topology representation) before the 15-pair corpus run.

`patch_lab` still contains its diagnostic copy of the mechanism. The production module is now the intended canonical implementation; migrating the crop-boundary lab harness onto it remains open because the crop representation freezes an extra boundary-adjacent face layer.
