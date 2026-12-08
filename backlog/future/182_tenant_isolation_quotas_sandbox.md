# 182 — Tenant isolation, quotas and a sandbox for untrusted input

- Stage: web
- Module: WEB / INGEST
- Complexity: hard — worker pool (#175), ingest (#177, GDAL parses untrusted S-57), job scheduler, artifact store
- Depends on: #175
- Blocks: #177
- Wave: 4 (start when every "Depends on" ticket is merged)
- Touches: web/gateway/scheduler/ (new), deploy/sandbox/ (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Goal
One user cannot slow down, crash or read another user's work: every job runs in a resource-limited sandbox, uploads are parsed in an isolated process, and each account has quotas.

## Why (evidence)
Public uploads make S-57 parsing an attack surface (GDAL has a history of parser CVEs), and a full-chart build takes ~50 s and GBs of RAM (AU439145) — a few users can starve the pool. The local viewer has none of this (#165).

## Scope
- Workers and the ingest parser run in containers/bubblewrap with no network, read-only code, RLIMIT_AS/CPU, per-job temp dir.
- Per-account quotas: storage, concurrent jobs, CPU-seconds/day; fair queue (per-account round-robin).
- Upload limits: size, cell count, format allow-list; reject before parse where possible.
- Rate limits on the API; audit log of uploads and shares.

## Definition of Done
- [ ] Fuzzed/malformed S-57 corpus cannot crash the gateway or escape the sandbox.
- [ ] Load test: one account flooding jobs does not raise another account's p95 latency by >20%.

## Rules
Work in branch `t/182-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
