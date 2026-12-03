# 152 — Productionize and corpus-test greedy edge-split insertion

- Stage: 4 (geomorphology/advisory surface)
- Module: INTERPOLATE / VALIDATE
- Complexity: medium-large
- Depends on: `backlog/glm/greedy_edge_split/REPORT.md` cycles 1-5
- Blocks: any reconsideration of the `leadline densify` default; Stage-5 navigation work remains deferred
- Status: completed — measured negative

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

## Result (2026-12-03) — measured negative

### How it works

`src/interpolate/greedy_split.{h,cpp}` is the canonical extracted implementation of the selected lab
operator. It keeps a priority queue of free interior non-constrained edges by unnormalized kink tension,
splits the chosen edge at the snapped integer midpoint, starts at edge-linear P1 height, relaxes only
inserted heights inside their hard local brackets, repairs slivers locally, and accepts an insertion
only when measured energy gain exceeds the point cost. Original vertices and constrained/wall edges are
not moved. Edge/face incidence is updated incrementally after splits and flips; full-table rebuilds are
not part of the production implementation.

### What controls it

Numeric parameters only: insertion budget, absolute/relative point cost, prior uncertainty `sigma`, and
maximum prior-shift fraction. There are no xy, hinge, queue-order, batch, no-z, or no-flip mechanism
flags. `crossband_bench --variant greedy --greedy-budget N` ran the corpus configuration in the measurement
commits; production `leadline densify` never called the module.

### What it connects to

The module consumes the existing `TinField` and returns both a mutated `TinField` and a `CdtInput` with
inserted vertices appended. `tools/crossband_bench` builds the benchmark `Stage4Mesh` directly from that
TIN. The crop-boundary measurement harness remains in `tools/patch_lab.cpp`, but the rejected greedy
operator was removed from it as well; the implementation is history, not a live experiment path.

### Diagnostics

`crossband_bench` prints kept/rejected/invalid insertions, z moves, flips, energy before/after, wall
time, and invariant counters (`bracket_viol`, `orig_moved`, `inverted`, `topo_viol`). Corpus summary:
`backlog/glm/greedy_edge_split/corpus152/summary.tsv`; raw logs live beside it. Unit coverage:
`tests/greedy_split_test.cpp` (invariants, deterministic output, zero-budget no-op, geometry smoke).

### Corpus verdict

All 15 Band 3/4 → Band 5 pairs ran at budget 1024. Band-5 SOUNDG RMSE geomean ratio greedy/naive is
**1.0010**; worst cell is `AU439145→AU5HAS01` at **1.0096** (`1.457 → 1.471 m`). Every cell is within
the +2% no-regression clause, but the required geomean `< 1.0` fails. Over-depth p95/max are essentially
unchanged; absent-isobath deviation is unchanged to slightly worse where present. Invariants are zero
in all greedy cells. Representative energy reduction is real (`GR4APP12` EU `212811 → 164326`), and a
budget-4096 probe on the same pair leaves RMSE at `4.355 m`, so the negative is not explained by low
insertion density.

**Verdict:** greedy edge-split is rejected as production insertion. The extracted live implementation
was removed after the corpus verdict rather than kept as another experiment-only insertion path; commit
`c562fbb` preserves the invariant-tested code and tests if a future inserted-height mechanism needs the
incremental-topology scaffold. The corpus shows that edge-kink energy is a smoothness objective, not a
depth-fidelity objective. The next insertion mechanism must get inserted heights from chart morphology
or another independently validated depth prior.

### Verification

- Full suite before the corpus: 408 tests, 0 failed.
- Corpus completeness check: 30/30 variant logs contain final SOUNDG and wall-time lines; no failures.
- GR4APP12 budget-1024 smoke: `bracket_viol=0 orig_moved=0 inverted=0 topo_viol=0`.
- Implementation commits: `a0cf37c` (extraction/cleanup), `bc3819c` (incremental topology), `0a43f3c`
  (corpus runner), `c562fbb` (corpus verdict). The subsequent cleanup commit removes the rejected live path.
