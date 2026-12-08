# 187 — Design partners and feedback loop

- Stage: web
- Module: DOCS / PRODUCT
- Complexity: quick_win — outreach list, feedback widget in #178, privacy-respecting usage metrics
- Depends on: —
- Blocks: —
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: docs/partners.md (new); feedback widget lands later in web/client
- Executor: human
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Goal
3–5 external users (hydrographic surveyors, port/dredging engineers, simulator or research groups) use the closed alpha on their own public-data areas and their feedback drives the beta backlog.

## Why (evidence)
BRIEF §0.5 lists four use cases, but none has been checked with a real user. Ergonomics decisions (plan-first, knobs, S-52 mode) should be validated, not assumed.

## Scope
- Recruit partners; short onboarding call; shared feedback channel.
- In-app feedback (replaces the local `/feedback` file append) with run link attached.
- Minimal product metrics: first-run completion, runs per user, exports; no content tracking.

## Definition of Done
- [ ] Feedback from ≥3 partners triaged into backlog before public beta.

## Rules
Work in branch `t/187-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
