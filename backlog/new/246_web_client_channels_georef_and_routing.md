# 246 — Web product unfreeze Part 2: Georeferenced workspace, channel axes layer, and interactive Stage-5 routing

- Stage: web product
- Module: `src/service/`, `web/gateway/`, `web/client/`
- Depends on: #173 (Stage-5 `src/routing/`), #245 (service worker parity & single-server gateway)
- Complexity: medium (≤ 1 agent-day)
- Touches: `src/service/service_worker.cpp`, `web/gateway/src/server.js`, `web/client/src/` (`api.ts`, `types.ts`, `scene.ts`, `rendering.ts`, `exporters.ts`, `app.ts`, `ui/`), `web/client/test/core.test.ts`, `web/client/test/browser-smoke.mjs`

## Goal

Finish the interactive web product (`web/client` + `web/gateway`) so a user can open a chart in the browser from a single server URL, inspect dense advisory isobaths + confidence hatching + #238 channel axes in real WGS84 coordinates (`lon/lat` where `GEOREF` is present), and click start/goal points with a vessel `draft` and `UKC` to compare `RawChart` vs `Naive` vs `Advisory` passability and routes live.

## Scope

1. **Routing operation in worker & gateway (`src/service/service_worker.cpp`, `web/gateway/src/server.js`).**
   - Add synchronous JSON-lines op `"route"` to `leadline_service_worker` (inputs: `chart`, optional `crop`, `from: [x,y]`, `to: [x,y]`, `draft`, `ukcMargin`, `lowConfCutoff`; calls `#173` C++ `src/routing/` across `RawChart`, `Naive`, `Advisory`; zero geometry in Node/TS).
   - Expose `POST /route` (and `/api/route`) in `web/gateway`.
2. **Web client integration (`web/client/src/`).**
   - Consume `GET /api/presets` and `/api/runs/{id}/metrics` from `#245` (replacing hardcoded client preset mirror and restoring the run metrics summary).
   - When `scene.georef.present` is true, project scene metres to real WGS84 `(lon, lat)` for coordinate readouts and client GeoJSON download (removing the fake origin fallback on real ENC charts while keeping local-metre fallback for synthetic scenes).
   - Render `"channels/axes"` polyline layer in 2D/3D with toggle in the left layer tree.
   - Add a concise **Route Appraisal (Advisory)** panel: inputs `Draft (m)` (default `12.5`), `UKC (m)` (default `1.0`), two-click `Set Start / Goal` on the 2D chart → calls `POST /api/route` and renders the `Advisory` vs `Naive` route polylines, `RawChart` block status, minimum clearance/confidence readout, and visible advisory caveat badge.

## Definition of Done

- [ ] `(cd web/client && npm test && npm run build)` passes cleanly.
- [ ] Single-command startup (`node web/gateway/bin/leadline-gateway.js` serving built `web/client/dist`) passes `web/client/test/browser-smoke.mjs` (layers incl. confidence & channels, route appraisal call, zero console/page errors).
- [ ] All geometry and route calculations execute in C++ (`leadline_service_worker`); TypeScript performs UI, transport, and rendering only (`AGENTS.md`).
- [ ] `scripts/check.sh` green.
