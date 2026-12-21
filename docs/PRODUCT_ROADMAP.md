# PRODUCT_ROADMAP — from Stage 4 closure to Product v1

_Updated: 2026-12-21 (reconciled post-#172 Stage-4 closure and post-#238 C++ channel-axis merge)._
Scope and stage definitions live in [ROADMAP.md](ROADMAP.md) and [BRIEF.md](../BRIEF.md); active execution
waves and file ownership live in [backlog/QUEUE.md](../backlog/QUEUE.md).

## Where the goals stand (2026-12-21)

| Capability / Goal (BRIEF §0) | Shipped on `master` | Remaining to Product v1 |
|---|---|---|
| **1a. Chart-exact TIN invariants** | Exact predicates, one-to-one S-57 ingest (#133), typed walls (#194), `originals_moved == 0`, `bracket == 0`, `dangling == 0`, `on_land == 0` | End-to-end `ctest` product smoke + ≤ 5 s Release perf & RSS gate ([#241](../backlog/new/241_product_e2e_perf_and_memory_gate.md)) |
| **1b. Geomorphology-aware surface & channels** | `tension` promoted on blind hold-out (#170/#172); C++ source-evidence channel axes (`<out>.iso.channels`, #238) | Purge ~60 dead experimental CLI flags ([#239](../backlog/new/239_opt_in_flag_audit.md)); Stage-4 R&D frozen |
| **Built-in uncertainty (§0.5)** | `ConfidenceField` on product TIN + `ISO2` columns (#171) + spline-overshoot penalty (#208) | Propagate `_CONFIDENCE` across all `service_worker` live paths ([#245](../backlog/new/245_web_service_parity_and_single_server.md)) |
| **GIS / 3D interoperability** | `fgb_writer` & `glb_writer` exist in C++; `enc_to_chart.py` writes `GEOREF` header | Preserve `GEOREF` in `SparseChart` + `leadline export` (`GeoJSON` WGS84, `FGB`, `GLB`) ([#243](../backlog/new/243_georef_and_product_gis_exports.md)) |
| **Stage 5: Routing & passability appraisal** | UKC & TIN routing citations settled (`DECISIONS.md` 2026-06-27) | `src/routing/` passability + planner ([#173](../backlog/new/173_stage5_restart_routing_on_tin.md)), `leadline route` CLI + 3-mode gate ([#242](../backlog/new/242_stage5_route_cli_and_three_mode_gate.md)) |
| **2. Stage 6 & The Story** | `TIMELOG.md`, `JOURNEY.md`, `gates/MANIFEST.md` (#164) | `leadline report` CLI ([#174](../backlog/new/174_stage6_metrics_and_article_assets.md)), `docs/article/` bundle & `regen_gates.sh` ([#244](../backlog/new/244_stage6_article_package_and_gate_regen.md)) |
| **Interactive Web Workspace** | `leadline_service_worker` + Node gateway (#175), tokens (#179), 2D/3D MapLibre+deck.gl client (#178) | Worker/gateway parity + single-server hosting ([#245](../backlog/new/245_web_service_parity_and_single_server.md)), WGS84 + channels + live routing UI ([#246](../backlog/new/246_web_client_channels_georef_and_routing.md)) |

---

## Milestones

- **M0 — Stabilise & Split Build.** *(DONE — #163, #164, #165, #166, #168, #169, #192)*
  `leadline_product` / `leadline_lab` split, Release CI warning-clean, `archcheck` zero-debt pre-commit,
  `gates/MANIFEST.md`.
- **M1 — Product Surface v1 (Stage 4).** *(DONE — #161, #162, #167, #170, #171, #172, #194, #208, #238)*
  `tension` default promoted on blind hold-out, `ISO2` confidence with overshoot detection, accepted
  `gates/stage4_headline.png`, C++ channel axes `<out>.iso.channels`.
- **M2 — Clean Product CLI, Stage-5 Routing & GIS Export (current wave, ~3–4 agent-days parallel).**
  - Wave 1: [#239](../backlog/new/239_opt_in_flag_audit.md) CLI flag purge · [#241](../backlog/new/241_product_e2e_perf_and_memory_gate.md) E2E smoke + ≤ 5 s perf/RSS gate · [#173](../backlog/new/173_stage5_restart_routing_on_tin.md) Stage-5a TIN passability & planner.
  - Wave 2: [#242](../backlog/new/242_stage5_route_cli_and_three_mode_gate.md) Stage-5b `leadline route` + `gates/stage5_three_modes.png` · [#243](../backlog/new/243_georef_and_product_gis_exports.md) `GEOREF` + `leadline export` (`GeoJSON`, `FlatGeobuf`, `GLB`).
  - _Exit:_ `leadline` takes a chart, runs in ≤ 5 s, exports WGS84 GeoJSON/FGB/GLB for QGIS, and produces the Stage-5 three-mode routing gate figure.
- **M3A — Stage 6 & Reproducible Article Package (~2 agent-days).**
  [#174](../backlog/new/174_stage6_metrics_and_article_assets.md) `leadline report` · [#244](../backlog/new/244_stage6_article_package_and_gate_regen.md) `docs/article/` + `regen_gates.sh` + `TIMELOG`/`JOURNEY` digest.
  - _Exit:_ Every figure and metrics table regenerates from `scripts/regen_gates.sh` and `leadline report`.
- **M3B — Live Single-Server Web Demo (~2 agent-days, parallel with M3A).**
  [#245](../backlog/new/245_web_service_parity_and_single_server.md) worker/gateway parity + static hosting · [#246](../backlog/new/246_web_client_channels_georef_and_routing.md) georeferenced 2D/3D client with channel axes and interactive `draft / UKC` route appraisal.
  - _Exit:_ One command starts the full web app (`web/gateway` + `leadline_service_worker` + `web/client/dist`) with live A/B compare, sections, confidence hatching, channel axes, and advisory routing.
- **Future (post-v1, parked in `backlog/future/`):**
  Native C++ S-57 upload service (#177), binary scene transport (#176), GDAL S-102/GeoPackage grid export (#180), multi-tenant accounts/quotas/ops (#181–#187), and Stage-4 surface v2 research (#218, #224, #226, #228–#235).

## Guardrails

1. **No Stage-4 rabbit holes during M2–M3:** product surface default stays `tension` (#161); experimental flags are deleted or promoted, never left behind (#239).
2. **WIP ≤ 3** across active branches/worktrees; every ticket in `backlog/new/` is ≤ 1 agent-day with `ctest` verification.
3. **Advisory framing everywhere:** every CLI export, gate image, report, and web screen carries both per-element confidence and the explicit advisory non-navigation disclaimer (BRIEF §0.5).
