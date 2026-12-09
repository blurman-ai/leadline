# 168 — WIP limit and backlog triage

- Stage: 0
- Module: DOCS
- Complexity: quick_win — backlog/wip (16 files, last touched 2026-07-02…07-21), backlog/new (27 files)
- Depends on: —
- Blocks: —
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: backlog/wip/*, backlog/future/*, backlog/README.md, backlog/new/034–039 (estimates only)
- Executor: agent proposes; move approval delegated to agent by DECISIONS 2026-12-09
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)
- Completed: 2026-12-08; backlog moves applied 2026-12-09 under the delegated engineering decision

## Goal
`wip/` holds only what is actually in progress (≤3), every other ticket is either queued with a current estimate, parked, or closed with its verdict.

## Why (evidence)
16 tickets have sat in `wip/` since July (083, 092, 096, 103, 107, 108, 111, 113, 117, 120, 122, 123, 126, 132, 139, 140) while December work ran on new numbers. Stage 5/6 tickets (034–039) were filed on 2026-06-27 and never re-estimated against today's code.

## Scope
- Per wip ticket: close (with verdict) / park to `future/` / move back to `new/` with a re-measured estimate.
- Re-estimate 034–039 against the current surface API (#161).
- WIP ≤ 3 rule in backlog/README.md.

## Definition of Done
- [x] `ls backlog/wip | wc -l` ≤ 3 — applied 2026-12-09; final count 2 (#191/#194), with all sixteen stale July tickets removed from `wip/`.
- [x] backlog_review.md refreshed.

## Rules
Work in branch `t/168-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

---

## How it works

The agent portion is a complete decision package rather than executed moves. `backlog/backlog_review.md`
is refreshed to 2026-12-08 and carries one row per stale WIP ticket: twelve proposed closures with verdicts,
two proposed parks to `future/` (#092, #107), and two requeues to `new/` (#126, #139) with re-measured
estimates. The proposal leaves zero old tickets in `wip/`; the author may edit rows before approving.

`backlog/README.md` now states the lifecycle rule directly: `wip/` is limited to at most three tickets and
may contain only active work. Paused work must be requeued with a current estimate, parked with a revival
trigger, or closed with its verdict.

The Stage 5/6 tickets #034–#039 have current complexity bases in their headers. They are estimated against
the #161 surface registry/frozen `Canonical` default and the December execution vehicles: #034/#035/#037
feed #173, #036 remains an optional overlay after #173, and #038/#039 feed #174.

## What controls it

- WIP capacity and pause behavior: the new lifecycle paragraph in `backlog/README.md`.
- The proposed per-ticket dispositions: the decision table in `backlog/backlog_review.md`.
- The actual directory moves: author approval only. No move was executed by the agent.
- Re-entry of parked work: the revival triggers recorded in the review table.

## What it connects to

- #161 supplies the current surface-method registry and frozen default used in the #034–#039 estimates.
- #171 is the confidence carrier assumed by the Stage-5 re-estimates.
- #173 is the execution vehicle for #034/#035/#037; #174 is the execution vehicle for #038/#039.
- #140 (proposed closed here), #142 and #143 are the gate/fusion pieces that make #139 requeueable rather than parked.
- #054 is the related future wall-representation work named in the #107 park note.

## Diagnostics

Before triage the queue measured **49 new · 16 wip · 108 completed · 2 future**. After the agent portion
the queue measures **48 new · 16 wip · 109 completed · 2 future** because this ticket moved to
`completed/`; the sixteen triage files themselves remain in `wip/` because approval is pending, so
`ls backlog/wip | wc -l` still reports 16. This is the explicit human-gated residue, not an overlooked step.

Checks for this documentation-only ticket:

- `git diff --check` — passed.
- Manual consistency check — all 16 review rows name existing WIP files; targets are 12 `completed/`,
  2 `future/`, 2 `new/`.
- Debug configure/build — passed (303/303 Ninja edges).
- `(cd build/debug && ctest --output-on-failure)` — passed 2/2 (`leadline_tests` 142.09 s,
  `gallery_profile_parity` 0.25 s; total 142.36 s).
- Scoped `scripts/lint.sh <changed files>` — passed; the C++ lint scope is empty because no `src/` or `tests/` file changed.

No gate image or test link is attached: the ticket changes backlog process/documentation only and creates
no visual or executable behavior.

## Move application update (2026-12-09)

The author delegated the approval/application decision to the executing agent in DECISIONS 2026-12-09. The
review table was applied as written: twelve tickets closed in `completed/`, #092/#107 parked in `future/`, and
#126/#139 requeued in `new/`. The immediate post-move count for those sixteen files is zero in `wip/`; final
`wip/` count is 2 because the corrective, actively author-gated #191/#194 tickets were subsequently placed
there. Application evidence lives in `backlog/backlog_review.md` and #192 item 6.
