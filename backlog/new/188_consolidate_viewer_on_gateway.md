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
- [ ] Viewer smoke loads static client/presets through the gateway and performs a recompute through `leadline_service_worker`, with no Python server process involved.
- [ ] Gateway automated tests cover localhost default bind, oversized-body rejection, invalid-feedback rejection, crop selection, worker serialization/failure behavior, and cache hit byte identity.
- [ ] `tools/viewer/serve.py` is deleted and repository docs/scripts no longer tell users to run it.

## Rules
Work in branch `t/188-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
