# 245 — Web product unfreeze Part 1: Service worker parity (`_CONFIDENCE`, `GEOREF`, channels) and single-server gateway

- Stage: web product
- Module: `src/service/`, `src/export/`, `web/gateway/`
- Depends on: #175 (service worker & Node gateway), #238 (`channelAxes`), #243 (`ChartGeoref` on `SparseChart`)
- Blocks: #246 (Web client channels, georef, and routing UI)
- Complexity: medium (≤ 1 agent-day)
- Touches: `src/service/service_worker.cpp`, `src/export/probe_json.{h,cpp}`, `src/export/tension_recompute.cpp`, `tests/service_worker_test.cpp`, `web/gateway/src/server.js`, `web/gateway/src/config.js`, `web/gateway/test/gateway-test.mjs`

## Why

`leadline_service_worker` (#175), `web/gateway` (#175), and `web/client` (#178) are already built and tested in the repository, but when #178 was frozen on 2026-12-09 it recorded concrete contract gaps between the service worker, the gateway, and the product CLI:
1. Live scenes from `leadline_service_worker` omit `_CONFIDENCE` on non-tension paths, omit chart `GEOREF`, and do not emit the new #238 `channelAxes` layer (`channels/axes`).
2. `web/gateway` does not expose `GET /presets`, `GET /runs/{id}/metrics`, or static serving of `web/client/dist`, requiring two separate servers to demo the web app.

Closing these server/worker gaps makes the backend contract 100% faithful to `leadline densify` and runnable with one command.

## Scope

1. **Service worker payload parity (`src/service/service_worker.cpp`, `src/export/probe_json.{h,cpp}`).**
   - Default method in `service_worker` follows `surface::kDefaultSurfaceMethod` (`tension`) when omitted.
   - Every exported surface in `service_worker` (`naive`, `canonical`, `strip`, `tension`) carries per-vertex `_CONFIDENCE` computed by `ConfidenceField` (#171/#208).
   - Scene JSON top-level object includes `"georef"` (`{present, lon0Deg, lat0Deg, mx, my}` from `#243` `SparseChart::georef`) and `"advisoryDisclaimer"`.
   - Emit `#238` detected `channelAxes` into the probe scene as polyline layer `"channels/axes"` (with width/status labels) so both legacy and web viewers receive them without recomputing anything in JS.
2. **Gateway endpoints & single-process static hosting (`web/gateway/src/server.js`).**
   - Add `GET /presets` serving `tools/viewer/presets.json` (filtered to existing chart files, with fallback to `tests/fixtures/real/enc_us5ny1cm_sub.chart`).
   - Add `GET /runs/{id}/metrics` returning the stored `metrics.json` for completed runs.
   - Serve static files from `web/client/dist` (when built) at `/` while keeping API routes available both at `/charts`, `/schema`, `/presets`, `/runs` and under `/api/*` (matching `web/client` default `VITE_LEADLINE_API=/api`), so `node web/gateway/bin/leadline-gateway.js` serves the complete web product on one port!
3. **Parity & gateway tests.**
   - `tests/service_worker_test.cpp`: assert scene JSON from `leadline_service_worker` contains `_CONFIDENCE` (length == vertex count), `georef`, `advisoryDisclaimer`, `channels/axes` layer when channels exist, and triangle depths matching `buildSurface`.
   - `web/gateway/test/gateway-test.mjs`: test `GET /presets`, `GET /runs/{id}/metrics`, `/api/*` prefix routing, and static index serving.

## Definition of Done

- [ ] `service_worker_test` passes in `ctest` with full `_CONFIDENCE`, `georef`, and `channels/axes` parity against `buildSurface`.
- [ ] `node web/gateway/test/gateway-test.mjs` passes all existing + new endpoint and single-server static hosting tests.
- [ ] Follow [docs/ENGINEERING.md](../../docs/ENGINEERING.md) and [AGENTS.md](../../AGENTS.md); `scripts/check.sh` green.
