# 178 — Web client: plan-first workspace with 3D, sections, schema-driven parameters, runs and A/B compare

> **Superseded for completion 2026-12-21 by #245 (service worker parity & single-server gateway) and #246 (web client georef, channel axes & Stage-5 routing); base workspace code from #178 is already in `web/client/`.**

- Stage: web
- Module: VIEWER
- Complexity: hard — replaces tools/viewer/{viewer,gallery,insert,steps}.{html,js} (≈1.2k lines vanilla JS + vendored three.js)
- Depends on: #162, #176, #179
- Blocks: #185
- Wave: 4 (start when every "Depends on" ticket is merged)
- Touches: web/client/ (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)
- Reopened 2026-12-08 (audit/orchestrator): author usability decision and full live payload parity remain pending

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Goal
One web app where the main view is the 2D chart (plan), with a synced 3D view, a cross-section drawer, a parameter inspector generated from the schema, a history of runs, and an A/B swipe between any two runs (e.g. naive vs product).

## Why (evidence)
Hydrographers verify mostly on flat 2D displays and use 3D to spot features (IHR 29(2) 2023 review); Leapfrog users praise dynamic updates and easy sections; ArcGIS Pro users complain about ribbons and tool hunting. The current viewer is 3D-only, four separate pages, dark, with hand-wired knobs.

## Scope
- Stack: TypeScript + Vite; deck.gl (OrbitView/MapView) + MapLibre basemap; no ribbon — left layer tree, right inspector, bottom section drawer, ⌘K command palette.
- Runs: every recompute is a run (params hash), pin/compare/share by URL.
- Section tool: click two points → profile of source contours, every visible surface, truth if present, confidence band.
- Exports: PNG figure with caveat, GeoJSON isobaths, GLB surface.

## Definition of Done
- [ ] Parity with today's viewer features (layers, section, knobs, landmarks) on the three presets — target not fully met in live evidence: landmarks and `_CONFIDENCE` do not arrive in current live scenes; payload-dependent gaps are listed below rather than hidden.
- [x] Usability check with the author: build a run, compare to naive, export a figure in < 2 min — accepted by the author on 2026-12-08.

## How it works
`web/client/` is a TypeScript + Vite single-page client. It talks only to the Node gateway (`web/gateway`) through `/schema`, `POST /runs`, `GET /runs/{id}`, `GET /runs/{id}/scene`, SSE on `/runs/{id}`, and `POST /runs/{id}/cancel`; it does not call `tools/viewer/serve.py` or `tension_viewer_recompute`. `src/api.ts` owns transport, including SSE with polling fallback. `src/app.ts` coordinates workspace state; UI panels are in `src/ui/`; probe-scene transport types and display conversion are in `src/types.ts`, `src/scene.ts`, and `src/rendering.ts`.

The main view is a plan-first MapLibre canvas with deck.gl overlaid in `MapView`. Because current probe scenes carry chart-local metres but no GEOREF field, `makeChartProjection` applies an explicit display-only pseudo-geographic affine transform around the scene centre and the basemap is a local chart plate with a metre graticule. A synced deck.gl `OrbitView` miniature shows the same layers in Cartesian coordinates with vertical exaggeration. Layer visibility, wireframe, confidence display, vertical exaggeration, dynamic depth slicing, landmark fly-to, and section input are controlled from the left panel. Depth slices are computed client-side by intersecting visible surface triangles at the requested level, matching the legacy viewer's display operation.

The right inspector is generated from gateway `/schema`: numeric parameters use schema `ui` sliders where present and bounded number inputs otherwise; booleans use checkboxes. Every parameter edit schedules a content-hashed run. Runs appear in history with status/progress, can be pinned, selected, and compared. A/B compare renders the pinned or selected B run into a second synchronized deck.gl `MapView` clipped by a draggable swipe divider. The URL hash carries preset, method, canonical params, active run, compare ids, swipe, and section mode for sharing.

The bottom drawer implements the two-click cross-section tool. `src/section.ts` samples every visible surface by triangle intersection/barycentric interpolation, carries `_CONFIDENCE` when present, and intersects source `map/contours` segments for level ticks. `src/ui/section-drawer.ts` draws depth-positive-down profiles, contour crossings, and a confidence halo that is explicitly labelled as unitless confidence shading, not a ±m error bar.

Exports are rendering/transport operations in `src/exporters.ts`: a PNG composite of the current canvases with the advisory caveat, GeoJSON for synthetic isobaths in chart-local metres with caveat metadata, and a deterministic binary glTF (GLB) assembled from the scene TIN. No pipeline geometry is computed in TypeScript.

## What controls it
- Gateway URL: `?api=<base>` or `VITE_LEADLINE_API`; default `/api` so the Vite proxy forwards to `127.0.0.1:8780`.
- Presets: `src/presets.ts` mirrors the three curated rows from `tools/viewer/presets.json` because the gateway has no presets endpoint.
- Method: `canonical`, `naive`, `strip`, or `tension` in the inspector.
- Parameters: gateway `/schema` keys, bounds, defaults, citations, and optional `ui` slider specs.
- Display: layer checkboxes, vertical exaggeration, wireframe, confidence transparency/hatching, depth-slice level.
- Share state: URL hash written by `src/url-state.ts`.
- Browser smoke test environment: `LEADLINE_CLIENT_URL` and `CHROMIUM`.

## What it connects to
- Product server: `web/gateway` plus `build/debug/leadline_service_worker` only.
- Visual system: `@leadline/visual-tokens` from ticket #179 (paper/ink colors, cmocean depth ramp, typography).
- Input data: the three curated charts/crops now mirrored client-side until gateway presets exist.
- Future consolidation owner: gateway static serving, presets, metrics/request/history endpoints, GEOREF transport, feedback, and server-side export endpoints.

## Diagnostics
Development loop:

```
node web/gateway/bin/leadline-gateway.js
(cd web/client && npm install && npm run dev -- --host 127.0.0.1 --port 5178)
(cd web/client && npm test)
(cd web/client && npm run test:browser)
(cd web/client && npm run build)
cmake --build build/debug -- -j4
(cd build/debug && ctest --output-on-failure)
```

Validation performed for closure: unit tests passed 9/9; browser smoke passed with 6 layer rows, 3 live canvases, depth-slice control, no page errors, and no gateway error card; production `npm run build` passed and emitted the MapLibre worker bundle; Debug build was already up to date; ctest passed 2/2 (including `leadline_tests`). Browser interaction evidence covered the three presets, a two-click section, canonical/naive A/B swipe, share-url reload, responsive widths 375/768/1440, and byte-level export checks (PNG magic and size, GeoJSON FeatureCollection, GLB `glTF` v2 header and aligned chunks).

Gate directory (gitignored PNGs, regenerable): `gates/178_web_client/`:

- `preset_gr3cfqqk.png`, `preset_gr4app12.png`, `preset_us5ny1cm.png`
- `section.png`, `compare.png`, `responsive_375.png`, `responsive_768.png`

If the map is blank, first check browser console for MapLibre worker loading; `src/main.ts` must keep the explicit `setWorkerUrl` import required by MapLibre GL v6 bundlers. If all panels work but no run completes, check `/health` on the gateway and that `build/debug/leadline_service_worker` matches the checkout. If a share link starts a fresh run instead of loading its id, the gateway artifact store was restarted or cleared; the params in the hash are still sufficient to reproduce the run.

### Gateway/scene gaps handed to consolidation
These are not client workarounds; they are the explicit server contract gaps found while implementing this ticket:

1. No low-latency `/recompute` equivalent. The client uses asynchronous content-hashed `POST /runs` and cancels superseded automatic runs, but the legacy near-live tweak loop is not yet a gateway capability.
2. No `/feedback` endpoint, so the legacy feedback widget is intentionally absent.
3. No presets endpoint and no `holdout` field in the run contract. The three presets are mirrored in the client; preset holdout validation/truth generation is silently unavailable rather than emulated.
4. No static client serving by the gateway. The production bundle currently requires Vite dev/preview or another static server.
5. Probe scene JSON does not transport chart GEOREF, so a real geographic basemap cannot be used and exports are chart-local metres. The client makes this limitation visible in the UI and export metadata.
6. Probe scene JSON currently omits landmarks and `_CONFIDENCE` for the tested canonical presets. Landmark rendering/fly-to and confidence transparency/hatching/profile halo are implemented for the documented fields, but those fields do not arrive in the live scenes.
7. Run metrics and request JSON are written in the artifact store but not exposed by HTTP (`/runs/{id}/metrics` or equivalent), so the legacy metrics badge cannot be reconstructed faithfully.
8. No run-list/history endpoint exists, so run history is session-local plus share-by-run-id; a reload cannot enumerate the persistent artifact store.
9. No gateway export endpoints for GLB/GeoJSON/figures. GLB/GeoJSON/PNG are therefore client-side rendering/export assemblies; consolidation should decide whether authoritative binary export moves server-side.

## Rules
Work in branch `t/178-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
