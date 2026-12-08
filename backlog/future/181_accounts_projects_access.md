# 181 — Accounts, projects and access control for external users

- Stage: web
- Module: WEB
- Complexity: medium — new gateway module; touches #175 run model (owner, project), #178 client (sign-in, project list)
- Depends on: #175
- Blocks: #185
- Wave: 4 (start when every "Depends on" ticket is merged)
- Touches: web/gateway/auth/ (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Goal
External users sign in, keep their charts and runs in private projects, and share a run read-only by link; nothing is visible to anyone else by default.

## Why (evidence)
Decision 2026-12-08: the web product is for external users, not only an article demo. The #175 design has no notion of owner or project, so every chart and run would be global.

## Scope
- Sign-in via OIDC (Google/GitHub/Microsoft) — no own password storage.
- Data model: user → project → chart → run; owner + role (owner/editor/viewer) per project.
- Share link: read-only, revocable, scoped to one run (used by #185 gallery and article embeds).
- Account deletion removes charts, runs and artifacts (data export first).
- Server side only (`web/gateway/auth/`); the sign-in screen is built in #185.

## Definition of Done
- [ ] Two test accounts cannot see each other's charts/runs through any API route (automated test).
- [ ] Revoked share link returns 404.

## Rules
Work in branch `t/181-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
