# 155 — Oracle calibration of the shape axis: instrument ceiling + insertion budget sensitivity

- Audience: the executor agent who implements and measures the oracle variant.
- Stage: 4 (validation/measurement architecture)
- Module: VALIDATE
- Complexity: medium
- Depends on: #154 (two-axis gate, `widestHoldoutLevel`, `--holdout` bench), #145 strip_bench
- Blocks: #156 (lines-first morphological insertion) and every future shape experiment
- Status: new

## Why this task exists

The #154 re-score showed no insertion variant measurably improves the shape axis
(`sched/coarseonly = 1.0006`). Before building the morphological height/placement source (#156)
we must know whether the axis itself can reward correct shape information at all, and at what
insertion density. Three mutually exclusive worlds, one cheap experiment to tell them apart:

1. **Instrument-blind world**: even perfect information does not move the measured deviation → the
   hold-out measuring pipeline (reconstruction extraction or the deviation metric) is broken, and
   the #154 numbers are void. Fix the instrument, not methods.
2. **Density-limited world**: perfect information moves the axis only at large budgets (4096+) but
   not at the corpus budget of 1024 → the failure of all insertion variants so far is placement
   density/distribution, not heights. 1024 points spread over a whole chart cannot control a hidden
   rung whose corridor is tens of kilometres long.
3. **Height-limited world**: perfect information moves the axis even at small budgets → placement
   is irrelevant, the entire game is the height source.

The oracle also produces the **ceiling number per chart** — the best achievable reconstruction
deviation — which is the yardstick #156 is measured against.

## The oracle variant (cheating on purpose, as an instrument)

In the hidden-isobath bench the rung geometry is already inside the measurement:
`holdOutLevel()` returns the thinned chart plus `referenceLines`/`referenceSegments` — the hidden
rung the algorithm never sees. The oracle variant reads that reference geometry **at insertion
time** (legitimacy: this is an instrument calibration ceiling, never a method; it must be impossible
to enable it in any production path):

- sample the hidden rung's `referenceLines` at even arc-length spacing so the total count is a
  requested budget N (N points distributed along the full drawn length of the rung);
- append those points to the **thinned** chart as soundings with depth exactly `holdoutLevel`;
- build the production mesh on this oracle-augmented chart (soundings are pinned CDT nodes — the
  surface passes through them exactly), reconstruct, measure exactly as every other variant.

## Required work

1. **Implement the oracle in `src/validate/strip_bench.{h,cpp}`** as an explicit option on
   `StripBenchOptions` (e.g. `oracleBudget = 0` — 0 means off), applied inside `runStripBenchmark`
   right after `holdOutLevel`, independent of `StripDensify` (oracle + Naive is the primary cell;
   the field must combine cleanly so a later `oracle+sched` diagnostic is possible but is NOT
   required now). Deterministic even-arc-length sampling along the stitched reference lines, in
   line-vertex order, no randomness. Report the actual point count and mean spacing in the output.
2. **Wire it into `tools/crossband_bench.cpp`** as `--variant oracle` with `--oracle-budget N`
   (default 1024), printing the same XB line format as the other variants so
   `backlog/glm/shape_gate/summarize_corpus_154.py` consumes it unchanged. The shape axis needs no
   Band-5 truth file — if `--truth` is currently mandatory, either relax it for oracle or keep the
   pairs, whichever is cheaper; the corpus below uses the six coarse charts only.
3. **Exact-level extraction hazard — check first, on real data.** The reconstruction extracts the
   contour at exactly `holdoutLevel`, and the oracle pins many vertices at exactly that depth.
   Read how `contourLevel` handles vertices exactly at the extracted level BEFORE trusting any
   number: run one chart (GR4APP12) and manually inspect whether the reconstruction passes through
   the oracle vertices or degenerates. If degenerate, the honest fix is a small depth offset
   (e.g. oracle depth = level + 1% of the bracket width) with a sensitivity note in the report —
   document what you found and what you did. This is itself a fact about the instrument.
4. **Unit tests** (the suite is `tests/*_test.cpp`, self-written harness `LL_TEST`):
   - oracle sampling is deterministic and evenly spaced along the rung;
   - oracle points end up as pinned mesh nodes at the requested depth;
   - on the curvy scene (`runCurvyBenchmark`) oracle at a dense budget reduces bracketed recon
     deviation to a small fraction of the Naive cell — this is the instrument-soundness assertion
     on a fixture with a known answer.
5. **Corpus + report**: `backlog/glm/oracle_155/{corpus_155.sh, summarize output, REPORT.md, corpus155/}`
   mirroring the #154 layout. Cells: the six coarse charts (`JP34NC8G`, `GR3CFQQK`, `GR4APP12`,
   `NO3B1208`, `AU439145`, `US3EC08M` — same data dir as `corpus_154.sh`) × budgets {256, 1024,
   4096, 16384}, each also printing the naive baseline row for the same chart. The REPORT must
   contain, per chart: the budget→deviation table, the ceiling number at the densest budget, the
   budget at which the curve flattens, and the verdict naming which of the three worlds we are in
   (instrument-blind / density-limited / height-limited), with the evidence.
6. **One visual gate**: render the GR4APP12 oracle reconstruction vs the true hidden rung at
   budget 4096 (reuse `tools/plot_strip_lab.py` or the simplest existing plotting path) and look at
   it yourself before writing the verdict — the gate canon applies: numbers alone are not proof.

## Hard rule

If the oracle does NOT collapse the deviation at the densest budget, do not tune, smooth, or
explain it away: the finding is "the instrument is broken at step X" — isolate whether it is the
extraction or the deviation metric with one minimal manual case, and report that. That outcome
blocks #156 until fixed; it is a successful result of this task, not a failure of it.

## Boundaries

- No production-path changes: the oracle is bench-only and must not be reachable from
  `leadline densify` or any product command.
- No push, no merge — clean commits on the worktree branch only, one per phase
  (implementation+tests, crossband wiring, corpus+report).
- Repo artifacts in English; CLAUDE.md constraints apply (exact predicates, no raster, ≤30-line
  functions, lint + archcheck clean before each commit).

## Verdict (2026-12-05 — completed, merged to master at 57443a7)

**World: density-limited.** The oracle moves the shape axis strongly once the hidden rung is sampled
densely enough: geomean(oracle/naive) over six charts = 0.904 / 0.602 / 0.386 / 0.276 at budgets
256 / 1024 / 4096 / 16384. The instrument is NOT blind, and the signature is NOT height-limited —
no collapse at small budgets. Consequence for #156: insertion budget must concentrate along the
hidden-line corridor at a spacing small against the strip width; 1024 points spread over a whole
chart cannot control a rung hundreds of kilometres long. Per-chart ceilings at 16384:
GR4APP12 0.029 (knee 1024), US3EC08M 0.279, NO3B1208 0.301 (still falling at 228 m spacing),
JP34NC8G 0.481, AU439145 0.545, GR3CFQQK 0.687. Full report: backlog/glm/oracle_155/REPORT.md.

**Instrument defect found, load-bearing for #156:** exact-level extraction dropout. A vertex pinned
at exactly the extracted level is classified by the strict `z < level` test with the deep side, so
an oracle vertex whose neighbours are all equal-depth-or-deeper has zero straddling edges and the
contour cannot pass through it — even with perfect placement. No constant sign offset repairs it
(sign-dependent, chart-dependent). #156 inserts points AT the constructed line depth, so this hits
directly: the extraction topology for exact-level vertices (or the output architecture — the
constructed line as the isobath geometry itself) is a required design decision there, not a detail.
