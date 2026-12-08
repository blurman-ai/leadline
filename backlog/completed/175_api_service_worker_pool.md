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
- [x] Load test: 5 concurrent slider sessions on 3 charts without worker crashes; p95 latency on crop < 500 ms.
- [x] Same request twice → second served from cache, byte-identical.

## Rules
Work in branch `t/175-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

## How it works

Two new components, both inside the declared Touches:

**`src/service/` — C++ worker, protocol v1.** `leadline_service_worker` is a persistent
newline-framed JSON process (stdin/stdout, synchronous inside one process). Ops:
`prepare` (load chart, optional crop, build CDT + method-specific prepare cache — for tension this is
the #165 `TensionOdtCache` generalized out of `tools/tension_viewer_recompute` into
`src/export/tension_recompute`), `solve` (re-solve with new params on the prepared cache — no mesh
rebuild), `export` (scene JSON), `metrics`, `cancel` (drop a prepared/solved cache entry; an *active*
solve is cancelled by the pool through process termination, since the worker is synchronous).
Responses carry `protocol` echo, `ok`, and either the result or `{code,message}`.
Cache key = (chart path, crop, method, params); solve ids and session ids are LRU-bounded (4+4).

**`web/gateway/` — Node stdlib gateway, IO only.** Endpoints: `GET /charts`, `GET /schema` (proxied
from `leadline params --json` — the #162 schema), `POST /runs` (async 202 + job id, or `sync:true`
for slider tweaks), `GET /runs/{id}` (status JSON or SSE `event: status` stream with heartbeats),
`GET /runs/{id}/scene` (immutable artifact bytes), `POST /runs/{id}/cancel`, `GET /health` (pool
stats incl. per-worker pid/restartCount). Run lifecycle is an explicit state machine in
`runs/manager.js`: queued → preparing(10) → solving(45) → exporting(80) → completed(100), or
failed/cancelled; resubmitting a failed/cancelled content hash starts a fresh attempt.
Pool (`core/pool.js` + `core/worker.js`): fixed size N, one serialized call queue per worker,
per-chart affinity so a chart's prepared mesh stays on one worker, `prlimit --as` memory ceiling
(RLIMIT_AS), per-call timeout that SIGKILLs the worker, lazy respawn on next call. Crash/timeout
rejects the in-flight and queued calls of that worker only — the gateway and other workers survive.
Artifact store (`store/artifact-store.js`): content-addressed, key =
sha256(protocol, chart sha256, method, crop, canonicalized params, git describe, worker binary
sha256); atomic publish by directory rename, so readers never see a partial scene. Export responses
are ~1 MB; the gateway parses only the small envelope and forwards the worker's exact scene JSON
slice, so cached and first-serve bytes are literally the same bytes.

## What controls it

- `LEADLINE_GATEWAY_PORT`/`HOST` (default 8780/127.0.0.1), `LEADLINE_WORKERS` (pool size, default 2),
  `LEADLINE_WORKER_RLIMIT_AS_BYTES` (default 4 GiB), `LEADLINE_WORKER_TIMEOUT_MS` (default 30000),
  `LEADLINE_ARTIFACT_DIR` (default `$TMPDIR/leadline-gateway-artifacts`), `LEADLINE_BUILD_DIR`
  (default `build/debug`) — see `web/gateway/src/config.js`.
- Start: `npm start` in `web/gateway/` (or `node web/gateway/bin/leadline-gateway.js`).
- Params themselves: the #162 schema (`/schema`); worker validates every solve against it.

## What it connects to

- #161 surface registry: method dispatch for naive/canonical/strip goes through `buildSurface`;
  tension composes the registry entry's two public phases (`solveTensionSurface` + `sliceChartSurface`)
  with the prepared #165 ODT cache in between — the ticket's own complexity basis ("generalise
  TensionRecomputeSession cache") requires this split, since whole-registry dispatch cannot cache the
  mesh between prepare and solve. No geometry exists outside the registry methods.
- #162 param schema: `/schema` proxy + worker-side validation of every request.
- #165 tension recompute session: the prepare/solve cache split.
- Blocks #177, #181, #182, #184, #186 (web UI and further service consumers).

## Diagnostics

- `GET /health` → pool size, per-worker pid/queueLength/restartCount. restartCount > 0 means a worker
  died or was killed (timeout/cancel); stderr tail of the last exit is in the rejection error.
- Run timings per phase: `GET /runs/{id}` → `timingsMs.{prepare,solve,exportAndMetrics}`, plus
  `workerIndex` (affinity is observable: same chart → same worker).
- Artifact cache: `x-leadline-cache: hit|miss` on `POST /runs`; artifacts on disk under
  `$LEADLINE_ARTIFACT_DIR/<hash[:2]>/<hash>/{scene,metrics,request}.json`.
- Load test / DoD harness: `LEADLINE_BUILD_DIR=build/release node web/gateway/test/load-test.mjs`
  (uses real crossband charts when `data/enc/crossband/` is present, falls back to shifted fixtures).

## DoD evidence (2026-12-08, release build)

1. **Load test** — 5 concurrent slider sessions × 3 tweaks = 15 measured crop requests on 3 distinct
   real charts (GR3CFQQK, GR4APP12, US5BALAE crops; warmup excluded — it is the one-time chart-open
   cost, not slider interaction): **p95 269.9 ms < 500 ms** (min 182.7 ms; with n=15 p95 = max, so
   every measured request is under the budget), **workerRestarts 0**, per-chart affinity asserted
   (each chart served by exactly one worker). Debug-build note: the same test on the unoptimized
   Debug build is ~1.29 s p95 — the < 500 ms budget is a release-build property, same as any
   performance gate. scene sha256 identical across debug and release runs
   (`b19c51d2…97f52a0286c3d62d7e51eea4`) — determinism across optimization levels.
2. **Cache** — identical request twice: same content-addressed id, second response carries
   `x-leadline-cache: hit` and is served without any worker execution (`store.has` short-circuits
   before `_execute`); `GET /runs/{id}/scene` bytes compared with `assert.deepEqual` —
   byte-identical, sha256 `b19c51d23002a3c8f524c5ea645e17ab691ad69097f52a0286c3d62d7e51eea4`.
3. RLIMIT_AS verified live: worker process `/proc/<pid>/limits` shows
   `Max address space 4294967296` (4 GiB) under the default config.
4. Robustness spot-check: invalid params (`tensionScale: -999`) → 502 with structured worker error,
   worker survives and completes the next valid run; `cancel` op is exercised (and asserted `ok`)
   in every run's cleanup path.
