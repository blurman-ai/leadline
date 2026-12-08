# 167 — Tune/held-out corpus split and confidence intervals in every promotion report

- Stage: 4
- Module: VALIDATE
- Complexity: medium — tools/crossband_bench.cpp, backlog/glm/shape_gate/corpus_154.sh, summarizer; corpus pairs list
- Depends on: —
- Blocks: #170
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: corpus/ (new), tools/crossband_bench.cpp (summary output only), backlog/glm/shape_gate/
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
Knobs are tuned on one subset of charts and promoted on another, and every geomean comes with a bootstrap interval so ±1% effects are not read as wins.

## Why (evidence)
#159 promoted P1/P2/P3/P8/P10 on the same 5 probe charts + 5 cross-band pairs that were used to design them, with per-chart deltas often under 1–2% (e.g. P3 `46.9 → 46.2 m`). #154 itself showed that the 0.9945 RMSE promotion of #153 was noise. Without a split and intervals the project will keep promoting noise and reverting it — the churn seen this week.

## Scope
- Freeze `corpus/tune.txt` and `corpus/holdout.txt` (regions not shared across both where possible); add ≥5 new pairs to the hold-out from regions not yet used.
- Summarizer prints geomean with a 95% bootstrap CI over charts and the per-chart sign count.
- Promotion rule in EXECUTION_QUEUE: CI upper bound < 1.0 on hold-out, no chart worse than +5%.

## Definition of Done
- [ ] Re-score #159's promoted defaults on hold-out; record whether they survive.
- [ ] Report template updated; DECISIONS entry.

## Rules
Work in branch `t/167-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
