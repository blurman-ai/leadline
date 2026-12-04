# #153 — idle run: the insertion scheduler on the 15-pair crossband corpus

**This is a measurement, nothing else.** It answers, on the Band 3/4 → Band 5 pairs of the #152 corpus,
the questions the #153 session log left open. It promotes nothing, changes no code, commits nothing.

Read first: this file. Then, for context only: the end of
`backlog/wip/153_canonical_adaptive_insertion_scheduler.md` (what the scheduler is, its rules and the
session log) and `backlog/glm/greedy_edge_split/REPORT.md` (how a corpus report looks, and the
promotion rule: geomean < 1.0 and no cell above +2%).

## What is prepared

| Piece | Path | Role |
|---|---|---|
| Bench | `build_rel/crossband_bench` (`tools/crossband_bench.cpp`) | `--variant sched` runs the scheduler and evaluates its own TIN against the Band-5 truth soundings |
| Runner | `backlog/glm/insert_scheduler/corpus_153.sh` | resumable, capped: 15 pairs × 9 variants in four phases, summarizes after each phase |
| Summarizer | `backlog/glm/insert_scheduler/summarize_corpus_153.py` | TSV + `#` verdict lines on stdout; rewrites the tables of `REPORT.md`; prose already written under `## Interpretation` is kept |
| Logs | `backlog/glm/insert_scheduler/corpus153/` | one `<pair>.<variant>.txt` per cell; `TIME wall=` closes a cell, `.status` marks a failed one |
| Report | `backlog/glm/insert_scheduler/REPORT.md` | tables from the script; the interpretation is the run's to write |

Variants (budget 1024 unless named otherwise): `naive`, `sched` (defaults), `coarseonly` (P1 points
only — the flip-effect control), `guardoff` (ear guard off), `strip` (the existing strip path taking
ears in census order at the same budget), `earsonly`, `link025`, `sched4096`, `guardoff4096`.
Phases: 1 = naive + sched (the main table), 2 = coarseonly + guardoff + strip, 3 = earsonly + link025,
4 = the 4096 budgets.

**64 of the 135 cells are already finished** — phase 1 on all 15 pairs and phases 2–4 on one pair of
each of NO, AU, US — run and checked in the warm session: 0 failed; `sched` geomean 0.9945, worst
1.0060 on 15/15 cells; `naive` equals the #152 baseline on all 15 pairs. The runner skips finished
cells with `SKIP … (done)`. The 71 cells left took about 26 min when their siblings were measured:
phase 2 ≈ 6 min, phase 3 ≈ 6 min, phase 4 ≈ 11 min. Measured cell costs: JP and GR 2–10 s; US 3–24 s
at 367 MB; NO 9–44 s at 406 MB; AU 6–68 s at 633 MB (the peak, at budget 4096); every cell runs under
an 8 GB cap and a 30-minute timeout inside the runner.

## Hard rules

1. **No git write operations at all** — no `add`, `commit`, `stash`, `checkout`, `reset`, `clean`,
   `push`. The working tree is uncommitted work on purpose (project rule: no commit without an explicit
   command). The resumable runner is the checkpoint; a commit is not.
2. **No code changes** — not to the scheduler, the bench, the strip path, any default or parameter,
   nor to the runner and the summarizer. A defect found is written down with its evidence, not fixed.
   The production default stays naive P1 whatever the numbers are.
3. **Every bench or test process runs under a memory cap and a timeout.** The only allowed forms:
   - `PHASES=<n> bash backlog/glm/insert_scheduler/corpus_153.sh` — caps and timeouts are inside it;
     never run `crossband_bench` by hand, never set `FORCE`, `ONLY` or `CAP_MB`;
   - `( ulimit -v 4000000; timeout 900 build_rel/leadline_tests > /tmp/ll153_tests.log 2>&1 )`;
   - builds: `cmake --build build_rel --target <name> -j2`.
   One heavy process at a time: while a phase runs, nothing else is started. A cell that prints
   `REFUSE` means the cap could not be applied: stop the runner and report; the cap is non-negotiable
   (an uncapped run once took the machine's memory).
4. **Files this run may write:** `backlog/glm/insert_scheduler/**`, one inserted section of the task
   file, one appended row of `TIMELOG.md`, `/tmp/ll153_tests.log`, and the `build_rel/` build outputs.
   Nothing else.
5. Nothing goes outward: no push, no tracker comment, no message to anyone.

Ничего не спрашивать у пользователя до конца прогона: все разрешения у сессии есть, недостающие
факты искать в файлах репозитория.

## Steps, in order

0. `cd /home/localadm/projects/leadline`. Read-only check: `git branch --show-current` must print
   `ds/153-canonical-insertion-scheduler` and `git status --short | wc -l` must be above 20 (the tree
   of uncommitted #153 work). Anything else: stop and report, do not touch git.
1. Build and test: `cmake --build build_rel --target crossband_bench leadline_tests -j2`, then
   `( ulimit -v 4000000; timeout 900 build_rel/leadline_tests > /tmp/ll153_tests.log 2>&1 ); tail -c 60 /tmp/ll153_tests.log`.
   Expected ending: `413 test(s), 0 failed, 0 check failure(s)` (the test binary closes its lines
   without newlines, hence `tail -c`). Build failure or a failing test: stop here, write it
   into the report section, report in chat. Do not fix.
2. Corpus, one phase per launch. The whole corpus is longer than one foreground command may run, so
   each phase is a background command (Bash with `run_in_background: true`) and the run waits for its
   completion notification — no polling, nothing else started meanwhile, and the run is not over
   while a phase is running: it ends only after step 6.
   `PHASES=2 bash backlog/glm/insert_scheduler/corpus_153.sh 2>&1 | tee -a backlog/glm/insert_scheduler/corpus153/run.log`
   then the same with `PHASES=3`, then `PHASES=4`. Record the clock time at the start and at the end.
   A finished launch ends with `== phase <n> finished <time>` and
   `== all requested cells are done or marked failed: <k> failed, <time>`. A launch that ends without
   those lines (cut or killed) is started again with the same command — finished cells are skipped
   with `SKIP … (done)`; at most three restarts per phase, then go on and record it. A `FAIL` line
   writes a `.status` file and the runner moves on: leave it so, never retry by hand.
3. Summarize and sanity-check:
   `python3 backlog/glm/insert_scheduler/summarize_corpus_153.py backlog/glm/insert_scheduler/corpus153`.
   Then check that `naive` equals the #152 baseline to three decimals on these three pairs —
   `JP34NC8G__JP54NC8H 8.507`, `GR4APP12__GR5V6K02 4.341`, `AU439145__AU5HAS01 1.457` (they are in
   `backlog/glm/greedy_edge_split/corpus152/summary.tsv`; all 15 pairs were equal in the warm session).
   A mismatch means the bench changed: write it down, and say in the report that every ratio in it is
   suspect.
4. Interpretation. In `backlog/glm/insert_scheduler/REPORT.md`, replace the single placeholder line
   under `## Interpretation` with answers to the questions below. Numbers come from `summary.tsv`
   only (one row per pair and variant: beside `rmse` and `ratio_vs_naive` it carries
   `ratio_vs_coarseonly`, `ratio_vs_sched`, `ratio_vs_strip`, `truth_n`, `nodes`, `inserted`, `ears`);
   each answer is at most four lines; no recommendation is phrased as a decision.
   - **Q1, the scheduler vs naive:** for `sched`: geomean, worst cell, cells above +2%, rule MET or
     NOT MET — against naive, and against `coarseonly`. Which of the two comparisons is the honest one
     for "the scheduler helps", and why.
   - **Q2, the flip effect:** `coarseonly` vs naive: geomean and every cell whose ratio is below 0.995
     or above 1.005. In words: how much of `sched` is just re-triangulation.
   - **Q3, the height evidence:** `earsonly` vs `coarseonly` by region; is the sign of the ear effect
     the same as `sched` minus `coarseonly`? Where do ears insert the fewest points?
   - **Q4, the guard:** `guardoff` vs `sched` per pair — list every pair where they differ by more
     than 0.5%, with both ratios; every cell above +2% under `guardoff`.
   - **Q5, selection at equal budget:** the `# selection_at_equal_budget_1024` line and the per-pair
     ratios `guardoff / strip`: did ranked live candidates beat census order, where, by how much.
   - **Q6, density and the link factor:** `sched4096` and `guardoff4096` vs their 1024 counterparts;
     `link025` vs `sched`. Does either move anything beyond noise (say, 0.3%)?
   - **Q7, suspicions:** anything counter-intuitive (more ears and worse, a region that behaves unlike
     the others), failed or missing cells, and the peak RSS and total wall time (the `# cost:` line).
     Then the probe itself: the truth set is small on several pairs (`truth_n` against `nodes` — 90
     soundings on AU439145__AU5CPT01, 253–431 on the NO pairs against 178k nodes, where every
     1024-budget variant of NO3B1208__NO5D1211 prints the naive RMSE to three decimals). Name the
     cells whose ratio is too coarsely probed to mean much, and what that does to the geomeans.
5. Record, without deleting anything:
   - in `backlog/wip/153_canonical_adaptive_insertion_scheduler.md`, insert a section
     `### Corpus measurement (idle run, <date>)` directly above the line `### Suggested commit split`:
     the `#` verdict lines verbatim, the "Geomeans vs naive" table copied from `REPORT.md`, the cells
     not finished, and Q1–Q6 in one sentence each;
   - append one row as the last line of `TIMELOG.md`
     (`| <date> | #153 idle corpus: 15 pairs x 9 variants, scheduler vs naive/strip; geomean <numbers>; nothing promoted | ~Nh |`).
6. Report in chat: the `#` verdict lines verbatim, the equal-budget selection line, the `# cost:`
   line, the cells not ok, the files written, the suspicions from Q7.

## When a step fails

Write the failing command, the tail of its output and your reading of the cause at the end of the
report section; continue with the steps that do not depend on it; list it in the chat report. No
workaround, no fix, no retry loop. Whatever is finished stays on disk: a cut run is resumed by the
same commands, and the prose under `## Interpretation` survives the summarizer.
