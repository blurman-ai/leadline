# Queue — current

_Updated: 2026-12-21. The one current queue (`backlog/wip/` empty, 9 execution-ready tickets in `backlog/new/`)._

**Focus (author, 2026-12-21): Product v1 completion.**
Stages 1–4 are closed: product default `tension` (#170/#172), per-segment/per-vertex confidence (#171/#208),
and C++ source-evidence channel axes (`<out>.iso.channels`, #238) are shipped on `master`. Further Stage-4
surface and classifier R&D is **paused** (parked in `backlog/future/`) while we ship the end-to-end product:
clean CLI & 5 s performance gate → Stage-5 TIN passability & routing → GIS/3D exports (`GEOREF` + GeoJSON /
FlatGeobuf / GLB) → Stage-6 reproducible report/article assets and live web workspace.

Every ticket in `backlog/new/` is scoped to **≤ 1 agent-day** with explicit C++ APIs, file ownership (`Touches`),
and deterministic `ctest` checks so independent executors can run in parallel (`WIP ≤ 3`).

---

## Wave 1 — Ready immediately (parallel-safe, disjoint module ownership)

| Ticket | What | Depends on | Primary touches |
|---|---|---|---|
| [#239](new/239_opt_in_flag_audit.md) | Opt-in CLI/schema flag audit (`docs/PARAM_FLAG_AUDIT.md`) & purge of dead switches | — | `src/params/param_schema.cpp`, `src/cli/densify.cpp`, `docs/PARAM_FLAG_AUDIT.md` |
| [#241](new/241_product_e2e_perf_and_memory_gate.md) | Product E2E `ctest` smoke, ≤ 5 s Release perf gate & channel-axis RSS reduction (`312 → ≤160 MB`) | — | `src/geomorph/channel_axes*.cpp`, `tests/product_e2e_test.cpp`, `tools/product_perf_gate.cpp` |
| [#173](new/173_stage5_restart_routing_on_tin.md) | **Stage 5a:** TIN passability (`Go`/`Caution`/`NoGo` + `ConfidenceField`) & face-dual route planner | — | `src/routing/*`, `tests/routing_test.cpp` |

*(Note: [#243](new/243_georef_and_product_gis_exports.md) and [#174](new/174_stage6_metrics_and_article_assets.md) below also have zero code dependencies on Wave 1 and can be started as soon as a WIP slot opens.)*

## Wave 2 — Stage-5 Gate, GIS/3D Interop & Stage-6 Metrics CLI

| Ticket | What | Depends on | Primary touches |
|---|---|---|---|
| [#242](new/242_stage5_route_cli_and_three_mode_gate.md) | **Stage 5b:** `leadline route` CLI & three-mode headline gate (`gates/stage5_three_modes*.png`) | #173 | `src/cli/route.*`, `tools/plot_routing.py`, `gates/MANIFEST.md` |
| [#243](new/243_georef_and_product_gis_exports.md) | Chart `GEOREF` preservation + zero-dep `leadline export` (`GeoJSON`, `FlatGeobuf`, `GLB`) | — | `src/georef.h`, `src/chart.*`, `src/export/geojson_writer.*`, `src/cli/export_cmd.*` |
| [#174](new/174_stage6_metrics_and_article_assets.md) | **Stage 6a:** `leadline report` reproducible C++ validation & benchmark CLI (`metrics.csv` / `.md`) | — | `src/cli/report.*`, `tests/report_cli_test.cpp` |

## Wave 3 — Packaging: Article Assets (Track A) & Live Web Workspace (Track B)

| Ticket | What | Depends on | Primary touches |
|---|---|---|---|
| [#244](new/244_stage6_article_package_and_gate_regen.md) | **Stage 6b (Track A):** `docs/article/` package, `regen_gates.sh` Stage 5/6, `TIMELOG` & `JOURNEY` top-10 | #174, #242 | `TIMELOG.md`, `docs/article/*`, `tools/export_article_assets.py`, `scripts/regen_gates.sh` |
| [#245](new/245_web_service_parity_and_single_server.md) | **Web Part 1 (Track B):** `leadline_service_worker` parity (`_CONFIDENCE`, `GEOREF`, `channels/axes`) & single-server `web/gateway` | #243 | `src/service/service_worker.cpp`, `src/export/probe_json.*`, `web/gateway/` |
| [#246](new/246_web_client_channels_georef_and_routing.md) | **Web Part 2 (Track B):** `web/client` WGS84 `GEOREF`, channel-axes layer & interactive Stage-5 routing | #173, #245 | `src/service/service_worker.cpp`, `web/gateway/`, `web/client/` |

---

## Stale branches and worktrees — cleanup candidates (destructive; author confirmation)

- Merged bb threads (0 commits ahead of `master`): `bb/216-…`, `bb/219-…`, `bb/220-…`, `bb/221-…`.
- Completed/parked local worktrees in `.worktrees/`: `238` (merged in `bf320a0`), `exp-231`, `glm-227`, `glm-235`; `.worktrees/225-chart-signal` (`t/225-chart-signal`) still holds 3 unmerged research commits.

## Triage of 2026-12-21 (product pivot)

- **Closed in `completed/`:**
  - Shipped / resolved: #238 (C++ channel-axis detector shipped on `master`, surface guidance negative), #192 (items 1/2/5/6 shipped, item 3 audit recorded and web parity moved to #245), #219, #220, #221 (landed 2026-12-15), #227 (consolidated into #235), #233 (v14 DRGARE route retracted 2026-12-20; replaced by #236–#238).
  - Merged legacy June duplicates: #034, #035, #037 → #173 & #242; #038, #039 → #174 & #244.
- **Parked in `future/` (Stage-4 R&D moratorium during Product v1 push):** #126, #134, #218, #224, #226, #228, #229, #230, #231, #232, #234, #235, #240.
- **Added / rewritten in `new/`:** #173, #174, #239 (rewritten against current APIs), #241, #242, #243, #244, #245, #246.
