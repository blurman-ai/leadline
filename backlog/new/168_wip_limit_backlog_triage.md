# 168 — WIP limit and backlog triage

- Stage: 0
- Module: DOCS
- Complexity: quick_win — backlog/wip (16 files, last touched 2026-07-02…07-21), backlog/new (27 files)
- Depends on: —
- Blocks: —
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: backlog/wip/*, backlog/future/*, backlog/README.md, backlog/new/034–039 (estimates only)
- Executor: agent proposes, author approves moves
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
`wip/` holds only what is actually in progress (≤3), every other ticket is either queued with a current estimate, parked, or closed with its verdict.

## Why (evidence)
16 tickets have sat in `wip/` since July (083, 092, 096, 103, 107, 108, 111, 113, 117, 120, 122, 123, 126, 132, 139, 140) while December work ran on new numbers. Stage 5/6 tickets (034–039) were filed on 2026-06-27 and never re-estimated against today's code.

## Scope
- Per wip ticket: close (with verdict) / park to `future/` / move back to `new/` with a re-measured estimate.
- Re-estimate 034–039 against the current surface API (#161).
- WIP ≤ 3 rule in backlog/README.md.

## Definition of Done
- [ ] `ls backlog/wip | wc -l` ≤ 3; backlog_review.md refreshed.

## Rules
Work in branch `t/168-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
