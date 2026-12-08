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
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
