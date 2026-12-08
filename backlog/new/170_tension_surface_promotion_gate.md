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


## Agent evidence (implementation merged, post-#191 rerun)

- Status: post-#191/pre-#192 intermediate-control evidence gathered on 2026-12-09; it is not final
  post-wall promotion evidence. The ticket remains open because the author promotion decision is pending
  and the authoritative corpus must be rerun after the orchestrator fast-forwards past #192.
- Branch: `t/170-tension-gate`.
- Current report and evidence: `backlog/glm/tension_gate/REPORT.md`.
- Current corpus: `backlog/glm/tension_gate/corpus170_post191/`; pre-#191 corpus remains in `corpus170/`
  only as superseded context.

### How it works
`tools/crossband_bench.cpp` resolves `--variant naive|canonical|strip|tension` through the #161 surface
registry (`findSurfaceMethod` + `buildSurface`). Scheduler ablations are schema flags on `canonical`;
`--variant canonical --sched-coarse-only` is now a coarse-topology-source control, not a raw-P1 height
control, because post-#191 canonical heights still use the derivative-aware tension solve.

`backlog/glm/tension_gate/corpus_170.sh` freezes the 17-pair union of `corpus/tune.txt` and
`corpus/holdout.txt` and runs naive, canonical, coarse-only, and the exact #159 tension defaults. `OUT`
selects an evidence directory; the post-#191 run used `corpus170_post191`. Plot exports use fixed centres
from `plot_centers.tsv`, so all four variants share the same crop and section line. `render_gate_crops.py`
is plotting-only.

### What controls it
- Corpus harness: `backlog/glm/tension_gate/corpus_170.sh` (`OUT`, `CENTERS`, `JOBS`, `CAP_MB`, `FORCE`, `ONLY`).
- Frozen corpus order: `backlog/glm/tension_gate/corpus_full.txt`.
- Tension flags: the exact command line recorded in `REPORT.md`; no product default was changed.
- Plot export: `crossband_bench --holdout-plot PATH`; fixed visual centres: `plot_centers.tsv`.

### What it connects to
Uses the #161 registry/#162 parameter schema, the #191 canonical height/allocation contract, and the
#154/#167 two-axis corpus statistic. Its evidence feeds the author decision for #172. It does not flip
`src/densify.cpp`.

### Post-#191 diagnostics
- Corpus: `CELLS present=68 of 68 failed=0` in `corpus170_post191/summary_full.md`; hold-out
  `48 of 48 failed=0`.
- Hold-out canonical: shape geomean 0.9594, CI [0.9217,0.9927], no chart worse than +5%, guard worst
  1.0002, rule `MET`.
- Hold-out tension: shape geomean 0.9405, CI [0.8488,1.0147], one chart worse than +5% (AU439145 1.0616),
  guard worst 1.0022, rule `NOT MET`.
- Post-#191 tension/coarse-only control: positional shape 0.9521 CI [0.8778,1.0178]; turning angle 0.6851
  CI [0.5156,0.8702]. Interpretation: dense topology still smooths, but this is no longer a raw-height flip
  control.
- Dense tension duplicate-cell spread is zero across all duplicate coarse-chart cells in the post-#191 run.
- Cost on AU439145: max total wall / peak RSS — naive 16.74 s / 353.2 MiB; canonical 107.16 s / 563.0 MiB;
  coarse-only 99.90 s / 505.9 MiB; tension 82.92 s / 532.0 MiB.
- Visuals inspected: fixed-window plan crops and sections for the three best and three worst charts under
  `backlog/glm/tension_gate/crops_post191/`.

### Superseded pre-#191 diagnostics
The pre-#191 numbers remain visible in `REPORT.md` and `corpus170/` only as superseded context. They are
not current product evidence because #191 changed canonical allocation/heights and the wall-depth contract.
In particular, the pre-#191 tension guard worst 1.0660 and duplicate-cell nonzero spreads do not describe
the current post-#191 binary.

### Remaining risks / human gate
The author still must decide promote / keep opt-in / reject. The post-#191 agent reading is narrower:
the intermediate control points to dense tension as a diagnostic reference rather than a distinct default
candidate, because canonical already uses the tensioned height solve on a smaller topology and dense
tension still fails the frozen shape rule in that state. This is not a final post-#192 conclusion.
The author may still choose to keep it available as an experimental/diagnostic variant or reject it; this
ticket does not decide that.
