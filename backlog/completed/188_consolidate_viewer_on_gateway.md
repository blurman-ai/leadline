# 188 — Consolidate viewer serving on web/gateway and retire serve.py

- Stage: web
- Module: WEB / TOOLS
- Complexity: medium — web/gateway server+store+pool, tools/viewer static/preset/feedback paths, scripts/view.sh, tension_viewer_recompute worker boundary
- Depends on: #175
- Blocks: —
- Wave: 4 (start when every "Depends on" ticket is merged)
- Touches: web/gateway/, tools/viewer/, scripts/view.sh, src/service/, tools/tension_viewer_recompute.cpp
- Executor: agent
- Filed: 2026-12-08 (post-wave audit)

## Goal
There is one product compute/viewer server: `web/gateway` (Node) in front of `leadline_service_worker`. The legacy Python viewer server and the separate `tension_viewer_recompute --worker` mode are retired without losing the #165 hardening guarantees.

## Why (evidence)
Decision 2026-12-08: `web/gateway` is the product server because it owns the worker pool, per-worker failure isolation, content-addressed artifact cache, runs/jobs, and `/schema` from `leadline params --json`; #178 builds on it. Keeping `tools/viewer/serve.py` as a second server splits endpoint behavior and security fixes across two implementations.

## Scope
- Move or reimplement `/recompute`, `/feedback`, `presets.json`, and static viewer serving in `web/gateway`.
- Point `tools/viewer` and `scripts/view.sh` at the gateway only.
- Remove `tools/viewer/serve.py`; remove `tension_viewer_recompute --worker` or fold the remaining behavior into `leadline_service_worker`.
- Preserve the #165 hardening guarantees as gateway tests: localhost-first bind with explicit host override, bounded JSON request bodies, exact integer segment-box crop behavior, serialized worker access, and bounded LRU behavior.
- Coordinate with #178: this ticket owns gateway/server migration; #178 owns client consumption of gateway APIs and must not call `serve.py`.

## Definition of Done
- [x] Viewer smoke loads static client/presets through the gateway and performs a recompute through `leadline_service_worker`, with no Python server process involved.
- [x] Gateway automated tests cover localhost default bind, oversized-body rejection, invalid-feedback rejection, crop selection, worker serialization/failure behavior, and cache hit byte identity.
- [x] `tools/viewer/serve.py` is deleted and repository docs/scripts no longer tell users to run it.

## Rules
Work in branch `t/188-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

## Result (2026-12-08)

### How it works

`web/gateway` is now the single local viewer/compute server. In addition to the existing `/runs` API it serves the
static files under `tools/viewer`, generates `/presets.json` from the tracked manifest plus server-side availability
bits, validates and appends `/feedback` JSON lines, validates/expands `/recompute` preset requests, and forwards the
recompute operation to the persistent `leadline_service_worker` pool. Static responses are `no-store`; symlinks that
escape the viewer root are not served; `feedback.json` is not exposed as a static file.

The service worker implements protocol op `recompute` by reusing the existing C++ `TensionRecomputeSession` and
`writeRecomputeJson`. Geometry, including the #165 exact integer segment-box crop rule, remains in
`src/export/tension_recompute.cpp`; neither Node nor Python computes pipeline geometry. The gateway preserves the
worker's exact recompute JSON slice instead of parsing/re-serializing the scene, and stores complete response bytes
in a bounded LRU keyed by canonical chart content, request parameters, crop/holdout, gateway endpoint version, git
description, and worker binary hash. Viewer-worker affinity is by chart content plus crop so repeated preset edits hit
the same worker-side scene cache where possible.

`tools/tension_viewer_recompute` remains only as the one-shot CLI used by the token preview harness. Its JSON-lines
`--worker` mode is removed; the long-lived protocol endpoint is `leadline_service_worker`.

### What controls it

- Gateway launch: `LEADLINE_GATEWAY_HOST` (default `127.0.0.1`), `LEADLINE_GATEWAY_PORT` (default 8780),
  `LEADLINE_BUILD_DIR` (default `build/debug`), `LEADLINE_WORKERS`, `LEADLINE_WORKER_TIMEOUT_MS`,
  `LEADLINE_WORKER_RLIMIT_AS_BYTES`, and `LEADLINE_ARTIFACT_DIR`.
- Viewer response cache: `LEADLINE_VIEWER_CACHE_ENTRIES` (default 16, minimum 1). Feedback output:
  `LEADLINE_VIEWER_FEEDBACK` (default `tools/viewer/feedback.json`).
- `scripts/view.sh`: `BUILD_DIR`, `PORT`, `HOST`, and `VIEW_EXPORT` control build/export/gateway launch. It now builds
  `leadline_service_worker` and starts `node web/gateway/bin/leadline-gateway.js` rather than Python.
- `tools/viewer/presets.json`: preset id, label, chart path, optional crop/holdout, source URL, and fetch/conversion
  instructions. Missing chart data is reported through the `available` bit and HTTP 409 on recompute.

### What it connects to

The browser client in `tools/viewer/viewer.js` reads `/schema` and `/presets.json` and posts slider state to
`/recompute`; it renders only the returned probe scene and metrics. The gateway forwards recompute requests to
`leadline_service_worker`, whose implementation uses `src/export/tension_recompute.cpp` and the existing parameter
schema. `/feedback` appends one validated JSON object per line to the viewer feedback file for inspection tools.
`scripts/gallery.sh` was minimally repointed to the same gateway because deleting `serve.py` would otherwise break its
launch path; that script is outside the ticket's explicit Touches and is the single planned deviation.

### Diagnostics

- Unknown preset: HTTP 400. Preset whose chart data is absent: HTTP 409 with manifest `source`/`fetch` fields.
- Malformed recompute/feedback JSON or invalid fields: HTTP 400; bodies above the configured limit: HTTP 413.
- Missing/dead worker: HTTP 503/502; worker timeout: HTTP 504; worker-reported data error: HTTP 422.
- `/recompute` responses carry `x-leadline-cache: hit|miss`; byte equality on hits is covered by
  `web/gateway/test/gateway-test.mjs` together with localhost default bind, explicit host configuration, body bound,
  invalid feedback, crop forwarding/selection, serialized worker access, worker crash/restart, and bounded-LRU eviction.
- Validation on this branch: Debug configure/build with `LEADLINE_BUILD_LABS=ON` passed; `(cd build/debug && ctest
  --output-on-failure)` passed 2/2 test programs; `scripts/lint.sh src/service/service_worker.cpp
  src/service/service_worker.h tools/tension_viewer_recompute.cpp` passed clang-format, cppcheck, and lizard;
  `npm --prefix web/gateway test` passed; `bash -n scripts/view.sh scripts/gallery.sh` passed. A manual smoke on a
  Node gateway returned HTTP 200 for `/viewer.html`, `/viewer.js`, both vendor modules, `/presets.json`, `/schema`, and
  `/recompute`; the recompute contained `tension/live` and `naive/base`, and the gateway process tree showed only
  `node` plus `leadline_service_worker` (no Python server child). The one-shot CLI still exits 0 on a fixture export,
  while `--worker` is rejected with exit 2.
