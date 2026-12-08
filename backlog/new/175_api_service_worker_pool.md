# 175 — Compute API: worker pool around leadline_core with sync patch jobs and async full-chart jobs

- Stage: web
- Module: EXPORT / TOOLS
- Complexity: hard — generalise tools/tension_viewer_recompute (JSON-lines worker), serve.py bridge, TensionRecomputeSession cache
- Depends on: #161, #162, #165
- Blocks: #177, #181, #182, #184, #186
- Wave: 3 (start when every "Depends on" ticket is merged)
- Touches: src/service/ (new: worker protocol v1), web/gateway/ (new: core, runs, store)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
A small service that exposes the C++ pipeline over HTTP: quick parameter tweaks on a crop return in <0.5 s, full-chart builds run as jobs with progress, and identical requests hit a content-addressed cache.

## Why (evidence)
The #160 bridge already proves the pattern (persistent C++ worker, cached ODT mesh, ~9 ms re-solve on the US5NY1CM fixture), but it is a single worker behind a single-threaded stdlib server with one hard-coded method. Determinism makes content-addressed caching safe: key = hash(chart, method, params, code version).

## Scope
- The worker builds surfaces only through the #161 registry and params through the #162 schema.
- Worker protocol v1 (JSON-lines over stdin/stdout, versioned): `prepare`, `solve`, `export`, `metrics`, `cancel`.
- Gateway (FastAPI or Node — IO only, no geometry): `/charts`, `/runs` (POST → job id), `/runs/{id}` (status/progress via SSE), `/runs/{id}/scene`, `/schema`.
- Pool of N workers with RLIMIT_AS, timeouts, per-chart affinity for cache hits.
- Artifact store on disk keyed by run hash.

## Definition of Done
- [ ] Load test: 5 concurrent slider sessions on 3 charts without worker crashes; p95 latency on crop < 500 ms.
- [ ] Same request twice → second served from cache, byte-identical.

## Rules
Work in branch `t/175-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
