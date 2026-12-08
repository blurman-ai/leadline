# 167 — Tune/held-out corpus split and confidence intervals in every promotion report

- Stage: 4
- Module: VALIDATE
- Complexity: medium — tools/crossband_bench.cpp, backlog/glm/shape_gate/corpus_154.sh, summarizer; corpus pairs list
- Depends on: —
- Blocks: #170
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: corpus/ (new), tools/crossband_bench.cpp (summary output only), backlog/glm/shape_gate/
- Executor: agent
- Status: completed 2026-12-08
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
- [x] Re-score #159's promoted defaults on hold-out; record whether they survive.
- [x] Report template updated; DECISIONS entry.

## Rules
Work in branch `t/167-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

---

## Completed implementation (2026-12-08)

### How it works

`corpus/tune.txt` freezes the five cross-band pairs used to design and promote the `#159` tension knobs.
`corpus/holdout.txt` freezes twelve promotion pairs: three in the previously unused `NO3B1208` coarse
region, two nominally new-region `JP44MONC` rows, and seven alternate fine cells in already represented
coarse regions. The JP44 rows are documented as shape-axis-only because the converted public coarse/fine
coverages do not overlap (`snd n=0`); they are not guard evidence.

`backlog/glm/shape_gate/summarize_corpus_154.py` now accepts `--pairs` and `--variants`, computes the
shape geomean over unique coarse charts, and prints a deterministic percentile bootstrap 95% interval
(10 000 resamples, fixed seed) plus better/worse/unchanged sign counts. Guard geomeans also receive a
bootstrap interval; resampling is clustered by coarse chart because multiple truth cells share one coarse
surface. `tools/crossband_bench.cpp` now prints `nan` for empty guard populations instead of a false zero.

### What controls it

- `corpus/tune.txt`, `corpus/holdout.txt` — frozen experiment populations.
- `backlog/glm/shape_gate/corpus_167_holdout.sh` — one-command `#159` hold-out re-score; `JOBS`, `CAP_MB`,
  `FORCE`, `ONLY` control execution.
- `summarize_corpus_154.py --pairs corpus/holdout.txt --variants naive,tension <outdir>` — report generation.
- The promotion rule is in `backlog/EXECUTION_QUEUE.md`: upper end of `shape_ci95` below 1.0 on the
  frozen hold-out, no chart worse than +5%, measured guard cells not worse than +2%.

### What it connects to

`#170` consumes this hold-out machinery and the recorded `#159` verdict when deciding the product default.
The report template for future promotion reports is in `backlog/glm/shape_gate/REPORT.md`; the method and
decision rationale are in `DECISIONS.md` (2026-12-08), citing Efron & Tibshirani (1993), Chapter 13.

### Diagnostics and result

Full evidence is committed in `backlog/glm/shape_gate/corpus167_holdout/` (`summary.md`, `summary.tsv`,
24 raw logs and matched per-sounding tables). Result: 24/24 cells present, 0 failed.

```
VERDICT variant=tension shape_geomean=0.9403 shape_ci95=[0.8380,1.0259] shape_signs better=4 worse=3 unchanged=0 of=7 shape_charts_worse_than_+5%=1 guard_geomean=0.9702 guard_ci95=[0.9412,0.9871] guard_worst=0.9987 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=0 rule=NOT MET
```

The `#159` promoted defaults therefore do **not** survive the frozen hold-out. The guard is clean and the
point shape geomean improves by 6.0%, but the interval crosses 1.0, three of seven coarse charts are worse,
and `JP44MONC` is 9.4% worse (above the +5% single-chart stop line).

Skeptical checks: regeneration of the summary is byte-identical; repeated identical bench commands are
stable; empty/non-empty sounding populations print `nan`/numeric means as intended. A residual instrument
defect is documented in `REPORT.md`: tension hidden-rung numbers are not bitwise identical across duplicate
fine-cell invocations sharing one coarse chart (ratio spread up to 0.0084). Taking the worst duplicate does
not change the `NOT MET` verdict. This defect is outside `#167` and must be investigated separately.

Validation: Debug configure/build passed; `(cd build/debug && ctest --output-on-failure)` passed 2/2
(including `leadline_tests`); `scripts/lint.sh tools/crossband_bench.cpp` is a documented no-op because the
project lint script scopes C++ lint to `src/` and `tests/`; manual `clang-format --dry-run --Werror` and
`cppcheck` on `tools/crossband_bench.cpp` both passed; `python3 -m py_compile` and `bash -n` passed for the
Python/shell tools.
