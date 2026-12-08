# 174 — Stage 6: metrics table, time log completion, article assets

- Stage: 6
- Module: VALIDATE / DOCS
- Complexity: medium — 038/039 tickets, TIMELOG.md (14 TODO markers), JOURNEY.md (3.2k lines), gates/MANIFEST
- Depends on: #163, #172, #173
- Blocks: —
- Wave: 6 (start when every "Depends on" ticket is merged)
- Touches: TIMELOG.md, docs/article/ (new), src/cli/report (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
Article-ready package: per-region fidelity table (channel/bank/slope/flat), invariants table (originals moved 0, bracket violations 0), naive-vs-product delta with CIs, the gate figures, and an honest time/iteration log.

## Why (evidence)
Goal 2 (*the story*) needs the log as its body. TIMELOG has 14 TODO markers for missing hours, the project ran on 26 distinct commit days between 2026-06-19 and 2026-12-07 (not *~a week*), and JOURNEY is 3.2k lines with no summary. 038/039 have not started.

## Scope
- Fill TIMELOG hours from commit timestamps where self-timing is missing (mark as estimated).
- One-page summary of JOURNEY: top-10 steering moments.
- `leadline report <corpus>` → Markdown + CSV tables reproducible by a reader on public data.

## Definition of Done
- [ ] Draft article outline + all figures regenerate from `scripts/regen_gates.sh`.

## Rules
Work in branch `t/174-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
