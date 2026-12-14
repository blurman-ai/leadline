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
- Closed: 2026-12-14 (author verdict: **promote** `tension` with #159 defaults; recorded in `DECISIONS.md`; default flip lands in `#172`)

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
- [x] REPORT.md with CIs (#167); DECISIONS entry: promote / keep opt-in / reject, with the reason.
- [x] Decision only — the default flip itself lands in #172 (keeps src/densify.cpp out of this ticket so it can run beside #171).

## Rules
Work in branch `t/170-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.


## Agent evidence (complete 17-pair post-#196 evidence package, awaiting author decision)

- Status: post-#194/#196 typed-wall corpus (`crossband_typed_194`, 0 crossings on all 7 coarse charts including
  `AU439145`) ran completely on 2026-12-14. **68/68 cells succeeded, 0 failed.** Product default in
  `src/densify.cpp` is untouched and no `promote / keep opt-in / reject` verdict is recorded (#161). Ticket
  remains open in `backlog/new/` for the author's decision.
- Current report and evidence: `backlog/glm/tension_gate/REPORT.md`, `backlog/glm/tension_gate/corpus170_post196/`,
  `backlog/glm/tension_gate/crops_post196/`.
- Authoritative input basis: `/home/localadm/projects/leadline/data-local/crossband_typed_194` (regenerated in #196,
  commit `e26b324`, with #194 `CATSLC 4` linear-pier filter; 0 crossings on all 7 coarse charts).
- Prior epochs (retained separately): `corpus170/` (pre-#191), `corpus170_post191/` (post-#191/pre-#192 control),
  `corpus170_post192/` (stale pre-#194 typed corpus blocked on AU439145).

### How it works
`tools/crossband_bench.cpp` resolves `--variant naive|canonical|strip|tension` through the #161 surface
registry. `backlog/glm/tension_gate/corpus_170.sh` runs the 17-pair union of `corpus/tune.txt` and
`corpus/holdout.txt` across `naive`, `canonical`, `coarseonly`, and the exact #159 `tension` defaults.
Plot exports use fixed centres from `plot_centers.tsv`, so all variants share one crop window and section line.

### Post-#196 diagnostics
- Corpus: 68/68 cells succeeded (all 3 `AU439145` pairs × 4 variants succeeded). Duplicate-cell `shape_mean` spread
  is 0.0000 m across all 7 coarse charts.
- Hold-out split (12 pairs, 7 coarse charts — authoritative #167 split):
  - `canonical`: shape geomean `0.9582` CI `[0.9197, 0.9932]`, 0 charts > +5%, guard worst `1.0007` → `rule=MET`.
  - `coarseonly`: shape geomean `0.9928` CI `[0.9550, 1.0288]`, 1 chart > +5% (`NO3B1208` 1.0725) → `rule=NOT MET`.
  - `tension`: shape geomean `0.9207` CI `[0.8347, 0.9876]`, 6 better / 1 worse (`AU439145` `1.0082`), 0 charts > +5%,
    guard geomean `0.9643` CI `[0.9301, 0.9832]`, guard worst `1.0022` (`US5BALAF`), `VSFLIP` shape `0.9273`
    CI `[0.8576, 0.9936]`, turn `0.6684` → `rule=MET`.
- Tune split (5 pairs) & full 17-pair union: `tension` trips the +2% guard on the single tune pair
  `US3EC08M__US5BALAD` (`1.028 → 1.178 m`, ratio `1.1459`, `max_over 2.042 → 3.428 m` in a 0–5.4 m DEPARE band),
  giving `rule=NOT MET` on `tune` and `full`, while `canonical` is `rule=MET` on `full` (`guard_worst=1.0012`).
- Cost on `AU439145` (max across 3 pairs): `tension` `45.71 s` surface / `83.65 s` total / `536.0 MiB` RSS vs
  `canonical` `65.04 s` / `113.47 s` / `613.5 MiB` (tension is faster and uses less RAM).
- Visual crops & sections for 3 best (`GR4APP12`, `JP34NC8G`, `US3EC08M`) and 3 worst (`AU439145`, `NO3B1208`,
  `GR3CFQQK`) charts are in `backlog/glm/tension_gate/crops_post196/`.

### Remaining human gate
The author decides `promote / keep opt-in / reject` under #161 and records the decision in `DECISIONS.md`
(weighing the clean hold-out `MET`, strong visual smoothness, and lower AU439145 cost against the tune-split
`US3EC08M__US5BALAD` +14.59% guard regression). No default flip in `src/densify.cpp` is part of this ticket.
