# 165 — Viewer server hardening before the web port

- Stage: 4
- Module: VIEWER / TOOLS
- Complexity: quick_win — tools/viewer/serve.py (143 lines), src/export/tension_recompute.cpp (cache, crop), scripts/view.sh
- Depends on: —
- Blocks: #175
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: tools/viewer/serve.py, scripts/view.sh, src/export/tension_recompute.cpp (cache + crop only), tools/viewer/presets.json (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
The local viewer server is safe to leave running and does not show stale or partial scenes.

## Why (evidence)
Audit findings in `serve.py` / `tension_recompute.cpp`: binds all interfaces (`HTTPServer(("", port))`) with `Access-Control-Allow-Origin: *` and an append-anything `/feedback`; single-threaded `HTTPServer`; worker binary hard-wired to `build_rel/` while `scripts/view.sh` builds `build/debug`; the scene cache is unbounded and keyed without the ODT mesh params (`densityFactor`, `odtIters`, … from the first request win); `cropContours` keeps a segment only if an endpoint is inside the box, so segments crossing the crop are dropped and contours get holes at the edge; two of three presets point at gitignored `data/enc/crossband/` so a fresh clone fails them.

## Scope
- Bind `127.0.0.1` by default, `--host` to override; `ThreadingHTTPServer`; size-limit request bodies.
- One build tree for viewer + worker (configurable), clear error if missing.
- LRU cache (N scenes) keyed by chart+crop+holdout+mesh-params hash.
- Crop by segment–box intersection, not endpoints.
- Presets from a manifest file; presets whose data is missing are shown disabled with the fetch command.

## Definition of Done
- [ ] Unit test for crop (segment crossing the box with both endpoints outside is kept).
- [ ] Fresh clone: viewer opens, missing presets are greyed out with instructions, no 500s.

## Rules
Work in branch `t/165-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
