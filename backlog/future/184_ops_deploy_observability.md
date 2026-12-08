# 184 — Deployment, observability and backups

- Stage: web
- Module: BUILD / OPS
- Complexity: medium — container images (core + gateway + client), CI (.github/workflows), artifact store, metadata DB
- Depends on: #175
- Blocks: #186
- Wave: 4 (start when every "Depends on" ticket is merged)
- Touches: deploy/ (new, except deploy/sandbox/), .github/workflows/deploy.yml (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Goal
The service can be deployed, updated and rolled back repeatably; failures are visible; user data survives a lost machine.

## Why (evidence)
External users need uptime and data durability that a desktop viewer never did.

## Scope
- Images: worker (per code version, see #186), gateway, static client; staging + production environments; IaC.
- Metadata in Postgres, artifacts in S3-compatible object storage; nightly backups + restore drill.
- Structured logs, metrics (queue depth, job time, worker OOMs), error reporting, uptime check.
- CI/CD: main → staging automatically, staging → prod by tag.

## Definition of Done
- [ ] Restore from backup into a clean environment works (drill recorded).
- [ ] Dashboard shows queue depth, job p95 and OOM count.

## Rules
Work in branch `t/184-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
