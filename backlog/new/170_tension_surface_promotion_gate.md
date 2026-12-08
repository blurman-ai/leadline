# 170 — Run tension_surface through the #154 two-axis gate and decide the default

- Stage: 4
- Module: VALIDATE / INTERPOLATE
- Complexity: medium — crossband_bench (tension variant exists from #159), corpus_154.sh, shape_gate summarizer
- Depends on: #161, #162, #167
- Blocks: #172
- Wave: 3 (start when every "Depends on" ticket is merged)
- Touches: tools/crossband_bench.cpp (variant via registry), backlog/glm/tension_gate/ (new), DECISIONS.md (append)
- Executor: agent + author decision
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)
- Reopened: 2026-12-08 (audit)

## Reopened 2026-12-08 (audit)

Waiting for the author's promote / keep opt-in / reject decision; #172 is blocked on that decision for its final default/closure step. The corpus evidence and registry conversion are merged, but evidence collection is not the decision required by this ticket's DoD.

## Goal
A recorded decision whether the tensioned biharmonic surface (with #159 defaults) becomes the product default, measured on the full corpus and the hold-out split, against `naive`, `canonical` and the `coarseonly` flip control.

## Why (evidence)
#158/#159 report −10…−35% hidden-isobath deviation on concave shelves, but on a 5-chart probe, not on the 15-pair two-axis gate that #154 made binding. It is the strongest candidate the project has for goal 1 (*looks closer to what a hydrographer would draw*), and it is currently opt-in and invisible to the product.

## Scope
- First switch `crossband_bench --variant` to the #161 registry (no private build path).
- Shape axis: hidden-rung deviation, isobath eye (turn, components, tiny islands), flat-face census.
- Guard axis: Band-5 SOUNDG RMSE stratified, p95 over-depth.
- Cost: wall time and peak RSS on the largest chart (AU439145).
- Visual: plan-view crops + sections on the 3 worst and 3 best charts.

## Definition of Done
- [ ] REPORT.md with CIs (#167); DECISIONS entry: promote / keep opt-in / reject, with the reason.
- [ ] Decision only — the default flip itself lands in #172 (keeps src/densify.cpp out of this ticket so it can run beside #171).

## Rules
Work in branch `t/170-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.


## Agent evidence (implementation merged)

- Status: agent evidence gathered on 2026-12-08, but the ticket is reopened because the author promotion decision is still pending.
- Branch: `t/170-tension-gate`.
- Report and evidence: `backlog/glm/tension_gate/REPORT.md`.

### How it works
`tools/crossband_bench.cpp` resolves `--variant naive|canonical|strip|tension` through the #161 surface
registry (`findSurfaceMethod` + `buildSurface`) instead of private bench construction branches. Scheduler
ablations are schema flags on `canonical`; the flip control is `--variant canonical --sched-coarse-only`.
The bench-only `oracle` spelling remains a hidden-rung ceiling probe over the naive surface, not a product
registry entry. `--holdout-plot PATH` emits deterministic crop, rung, sounding, and vertical-section rows.

`backlog/glm/tension_gate/corpus_170.sh` freezes the 17-pair union of `corpus/tune.txt` and
`corpus/holdout.txt` and runs naive, canonical, coarse-only, and the exact #159 tension defaults. The
harness is resumable and invokes the frozen #167 summarizer for tune, holdout, and full-corpus tables.
`render_gate_crops.py` is plotting-only and renders four-panel plan crops and sections.

### What controls it
- Corpus harness: `backlog/glm/tension_gate/corpus_170.sh` (`JOBS`, `CAP_MB`, `FORCE`, `ONLY`).
- Frozen corpus order: `backlog/glm/tension_gate/corpus_full.txt`.
- Tension flags: the exact command line recorded in `REPORT.md`; no product default was changed.
- Plot export: `crossband_bench --holdout-plot PATH`; rendering: `render_gate_crops.py`.

### What it connects to
Uses the #161 registry/#162 parameter schema and the #154/#167 two-axis corpus statistic. Its evidence
feeds the author decision for #172. It does not flip `src/densify.cpp`.

### Diagnostics
- Corpus: `CELLS present=68 of 68 failed=0` in `corpus170/summary_full.md`; hold-out `48 of 48 failed=0`.
- Hold-out tension verdict: shape geomean 0.9474, CI [0.8515,1.0264], 4 better / 3 worse, two charts
  worse than +5%; guard worst 1.0660; rule `NOT MET`.
- Flip control: positional shape over coarse-only 0.9567 CI [0.8695,1.0338]; turning angle over
  coarse-only 0.6865 CI [0.5193,0.8748].
- Cost on AU439145: max total wall 132.29 s and peak RSS 533.7 MiB for tension; see REPORT for controls.
- Visuals inspected: three best and three worst chart plan crops/sections under `backlog/glm/tension_gate/crops/`.
- Validation run: Debug `ctest --output-on-failure` passed 2/2; release `crossband_bench` built;
  clang-format-18 clean; cppcheck clean. `scripts/lint.sh tools/crossband_bench.cpp` is inapplicable by
  design because the script scopes cppcheck/lizard to `src/` and format to `src/`+`tests/`; the equivalent
  narrow checks were run directly.

### Remaining risks / human gate
The author still must decide promote / keep opt-in / reject. The agent recommendation is keep opt-in.
Before any future default proposal, resolve the tension wall-depth inconsistency and the fact that the
strip hidden-rung bench does not measure bitwise the same tension TIN object as the registry full surface.
Tension duplicate hidden-rung output is also not bitwise identical across duplicate fine cells; spreads are
quantified in REPORT.md.
