# 154 — Shape-quality promotion gate: hidden-isobath + iso-eye as the objective, RMSE as guard

- Audience: the executor agent who rewires the corpus gate.
- Stage: 4 (validation/measurement architecture)
- Module: VALIDATE
- Complexity: medium
- Depends on: DECISIONS 2026-12-04 (measurement architecture), #145 strip_bench, #122 iso_eye, #153
- Blocks: every future insertion-height-source experiment (#139 line, Coons/HSS heights)
- Status: completed 2026-12-04 (finding: the canonical default is level with the P1 flip control on the shape axis; see glm/shape_gate/REPORT.md)

## Goal

Rewire the insertion promotion gate so the optimization target is surface shape quality and depth
RMSE is a regression guard, per DECISIONS 2026-12-04. Today every corpus verdict is read off the
SOUNDG RMSE geomean alone, which is structurally insertion-hostile (a P1-height insertion cannot move
it; any other height is a bet scored at sparse points) — this is why agents keep concluding
"no insertion is better", a product-level misreading the root rules now forbid.

## Required work

1. **Extend `crossband_bench` (or a sibling driver) to print the objective metrics per cell:**
   - hidden-isobath reconstruction deviation per pair: use the existing `--holdout` in-chart bench
     (bracketed recon deviation, world m) and/or the already-implemented absent-level isobath
     horizontal error, with the same harness for every variant;
   - `isoStats` (mean turn deg, components, tiny islands, length) of the densified output at matched
     levels, naive vs variant — the zigzag/fragmentation axis;
   - flat-face census before/after.
2. **Re-score the existing corpus variants** (`naive`, `sched`, `coarseonly`, `earsonly`, `strip`,
   `guardoff`) on the 15 pairs on BOTH axes and write the table into a REPORT next to
   `backlog/glm/insert_scheduler/REPORT.md`. Key honest question the table must answer: does the
   canonical default actually improve shape quality, or did we promote a 0.3%-RMSE-noise win whose
   shape benefit is unmeasured? If shape is unchanged, say so in those words — that is exactly the
   blind spot this task exists to expose.
3. **Stratified guard reporting:** RMSE split into insertion-affected vs untouched samples
   (`XB strata` infra exists); exact-1.0000 pairs are labelled probe-blind, not evidence.
4. **Rewrite the promotion rule in the bench output and in `backlog/EXECUTION_QUEUE.md`:** promotion
   requires objective-axis improvement (hidden-isobath deviation and/or iso-eye stats) with invariants
   zero. RMSE is NOT a scored guard at this stage (staging amendment, DECISIONS 2026-12-04): while
   baseline error is 4–34 m of structural missing morphology, ±1% RMSE differences are noise without
   discriminating power. Depth sanity is enforced by construction (rung brackets, DEPARE clamps,
   pinned soundings). What stays is a catastrophe tripwire — a strip-style +8%/+77% cell regression
   blocks promotion because it is visible above any noise. RMSE returns as a discriminating instrument
   in phase B, once shape quality exists. No mechanism flag changes.
5. **Re-interpret #152/#153 in the new frame** in the report: greedy was genuinely weak even on the
   shape axis; strip's confetti is an iso-eye-visible failure — verify both claims with the numbers,
   don't inherit them.

## Промер / DoD

- One command produces the two-axis 15-pair table; every cell has hidden-isobath deviation (or an
  explicit not-applicable with reason), isoStats deltas, flat census, stratified RMSE.
- The verdict line names the shape axis first, the guard second.
- Full ctest green; report committed under `backlog/glm/`.

## Non-goals

- No new insertion mechanism, no height-source work — measurement only.
- No changing of the canonical default in this task; if the re-score shows the promotion was
  unjustified on the shape axis, that finding goes to the author as its own decision. Note the
  promotion was scored on an RMSE noise floor (staging amendment) — expect the re-score to be the
  first honest measurement of what the canonical default actually buys.

---

## Done (2026-12-04)

### What was built

- `crossband_bench --holdout [L]` — the hidden-isobath shape axis for **every** variant, including the
  canonical scheduler. `L = 0` or no value means `widestHoldoutLevel` (the chart's longest drawn interior
  rung whose lower neighbour is not the 0 m datum); an explicit level overrides it.
- `crossband_bench --records PATH` — one row per truth sounding (`wx wy truth z_surface err dsnd drung slope
  dsteiner`). The summarizer joins naive and variant rows sample by sample, so guard strata are matched
  populations, not approximations.
- New `XB` lines: `axes` (rule banner), `flat` (flat-face census), `guard` (RMSE split at 150 m from the
  variant's insertions), `holdout` / `holdout_iso` (hidden rung deviation both ways + isobath eye),
  `iso` now carries `turn_deg` and the truth-side eye.
- `StripDensify::Scheduler` in `src/validate/strip_bench.{h,cpp}`: the hold-out bench runs the canonical
  scheduler on the thinned chart and measures the scheduler's own TIN.
- `buildCanonicalSurface` gained the evidence filter (`SchedulerParams::earsOnly` / `coarseOnly`) so every
  ablation routes through the one product path; `canonicalMesh(chart, surface)` is the shared Stage-4 mesh
  around the scheduler's own TIN (crossband and strip_bench both use it; it also removed a redundant
  Stage-3 build from the `sched` variant).
- `backlog/glm/shape_gate/corpus_154.sh` + `summarize_corpus_154.py`: 15 pairs × 6 variants in one command,
  markdown tables and `VERDICT` / `VSFLIP` lines.

### Result

Shape geomeans vs naive over the six coarse charts: `sched` 0.9932, `coarseonly` 0.9927, `earsonly` 0.9977,
`guardoff` 1.0092 (one chart +8%), `strip` 0.9919 (two charts worse). `sched / coarseonly` = **1.0006**: the
scheduler's ranking and ear heights add nothing measurable over 1024 P1 insertions. Numbers, tables and the
re-reading of #152/#153: [glm/shape_gate/REPORT.md](../glm/shape_gate/REPORT.md).

### How to diagnose

- A single cell: `./build_rel/crossband_bench --coarse <B4.chart> --truth <B5.chart> --variant sched
  --holdout 0 --records /tmp/r.tsv` — read `XB holdout` (shape) first, then `XB guard` and `XB snd`.
- Shape axis dead on a chart (all variants equal)? Check the printed `level` and ladder: a rung drawn once
  (deep middle rungs of fjord ladders) or one with no lower neighbour above 0 m is refused by
  `widestHoldoutLevel` for exactly that reason.
- Empty bracketed population with `strip=0`: the thinned chart has no two-sided ladder at that rung — the
  bench says so instead of inventing a strip.
- The flat census counts faces; it falls with insertion count, not with mechanism — never read it as quality.

### Gate status

Full Debug ctest 2/2 (417 unit tests inside), Release build clean, scoped `lint.sh` green,
`archcheck --duplication` 64 pairs (baseline 64). No commit made in this session.
