# 186 — Versioned runs and an upgrade policy

- Stage: web
- Module: WEB / BUILD
- Complexity: medium — run model (#175), worker images (#184), params hash (#162)
- Depends on: #162, #175, #184
- Blocks: —
- Wave: 5 (start when every "Depends on" ticket is merged)
- Touches: web/gateway/runs/ (versioning), deploy/images/
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Goal
A user's saved run never silently changes: each run records the code version that produced it; after an upgrade old runs stay viewable and the user can re-run on the new version and compare A/B.

## Why (evidence)
The project changes its surface often (three defaults in one week). For an internal tool that is fine; for external users it means their results move under them.

## Scope
- Run = (chart hash, method, params hash, code version); artifacts immutable.
- Keep N previous worker images for re-computation; older runs read-only.
- Changelog shown in-app when the default surface changes; one-click re-run + compare.

## Definition of Done
- [ ] Upgrade test: a run made on version N is byte-identical when re-opened after deploying N+1.

## Rules
Work in branch `t/186-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
