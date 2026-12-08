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
- [x] Unit test for crop (segment crossing the box with both endpoints outside is kept).
- [x] Fresh clone: viewer opens, missing presets are greyed out with instructions, no 500s.

## Rules
Work in branch `t/165-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

## Result (2026-12-08)

### How it works

`tools/viewer/serve.py` is now a localhost-first threaded static/bridge server. It serves the viewer with
`Cache-Control: no-store`, validates JSON request bodies before reading them (64 KiB maximum), validates
`/feedback` records before appending them under a lock, and serializes access to one persistent C++
`tension_viewer_recompute --worker` process. The worker is selected with `--build-dir` / `LEADLINE_BUILD_DIR`
and runs with the existing memory and timeout guards; missing binary, worker exit, and timeout return distinct
503/502/504 responses rather than a silent or partial scene.

`/presets.json` is generated from the tracked manifest `tools/viewer/presets.json` plus a server-side
`available` bit for each chart path. The viewer renders unavailable rows disabled and annotates them with the
manifest fetch/conversion instruction. When a preset is recomputed, the server expands it to explicit
chart/crop/holdout fields before forwarding it, so the worker path used by the web UI is manifest-driven rather
than dependent on the hard-coded CLI compatibility presets.

In `src/export/tension_recompute.cpp`, cropping now converts the world crop once to the chart integer grid,
uses exact integer segment-box intersection, and retains whole original segments. A segment crossing the crop
with both endpoints outside is therefore kept without clipping or rounding it. The recompute session cache is a
four-scene LRU keyed by chart path, crop, holdout level, and the mesh-shape parameters read by
`prepareTensionMesh` (`densityFactor`, minimum/maximum spacing, `maxFreeNodes`, `odtIters`); PDE/geomorphology
knobs intentionally reuse the same cached mesh.

### What controls it

- Server CLI/environment: positional port or `PORT` (default 8777), `--host` / `LEADLINE_VIEWER_HOST`
  (default `127.0.0.1`), `--build-dir` / `LEADLINE_BUILD_DIR` (default `build/debug`).
- `scripts/view.sh`: `BUILD_DIR` selects one tree for configure/build/export/worker; `PORT` and `HOST` select
  the local server endpoint; `VIEW_EXPORT` still overrides the exported scene command.
- `tools/viewer/presets.json`: preset id, label, chart path, optional crop/holdout, source URL, and fetch or
  conversion instruction. Greek ENC entries are instructions for legally requesting the HNHS demo pack and then
  converting locally; they are not fabricated direct-download commands.
- Cache size is fixed at four prepared scenes in `TensionRecomputeSession::kMaxCachedScenes`.

### What it connects to

`viewer.js` loads `/presets.json` at startup and posts slider state to `/recompute`; it only renders the returned
probe scene. `serve.py` forwards to `build/debug/tension_viewer_recompute --worker` (or the configured tree),
which is implemented by `tools/tension_viewer_recompute.cpp` and `src/export/tension_recompute.cpp`.
`scripts/view.sh` builds and exports from that same tree. Existing tests connect the crop and cache behavior to
`tests/tension_surface_test.cpp`; no pipeline Python geometry was added.

### Diagnostics

- Missing worker binary: HTTP 503 with the exact binary path and CMake target command.
- Unknown preset: HTTP 400; preset whose chart file is absent: HTTP 409 plus manifest `source`/`fetch` fields.
- Malformed/truncated JSON: HTTP 400; missing `Content-Length`: 411; body over 64 KiB: 413.
- Worker unexpected exit: 502; worker timeout: 504; worker-reported data error: 422.
- Fresh-clone smoke: two Greek rows rendered as disabled `(missing data)` options with HNHS instructions, the
  fixture-backed `us5ny1cm` row remained enabled, and no HTTP 500 appeared in the browser/server smoke.
- Validation: `ctest --output-on-failure` passed 2/2 test programs (including 446 harness tests); lint, cppcheck,
  lizard, clang-format-18, Python compile, JS syntax, and shell syntax checks passed.
