# PRODUCT_ROADMAP — from Stage 4 closure to Product v1

_Updated: 2026-12-23 (post-#238 product view, with the author-reopened expected-thalweg/landform-object track noted)._
Scope and stage definitions live in [ROADMAP.md](ROADMAP.md) and [BRIEF.md](../BRIEF.md); active execution
waves and file ownership live in [backlog/QUEUE.md](../backlog/QUEUE.md).

## Where the goals stand

| Capability / Goal (BRIEF §0) | Shipped on `master` | Remaining to Product v1 |
|---|---|---|
| **1a. Chart-exact TIN invariants** | Exact predicates, one-to-one S-57 ingest (#133), typed walls (#194), `originals_moved == 0`, `bracket == 0`, `dangling == 0`, `on_land == 0`; product E2E/RSS gate (#241) | Whole-chart ≤ 5 s Release performance ([#247](../backlog/new/247_whole_chart_5s_performance_budget.md)) |
| **1b. Geomorphology-aware surface & channels** | `tension` promoted on blind hold-out (#170/#172); C++ source-evidence channel axes (`<out>.iso.channels`, #238); thalweg lines of channels, bays and side valleys (`<out>.iso.thalwegs`, #118); CLI flag audit (#239) | Performance work in #247; expected-thalweg/landform-object track runs separately as #119/#118/#251–#253 |
| **Built-in uncertainty (§0.5)** | `ConfidenceField` on product TIN + `ISO2` columns (#171) + spline-overshoot penalty (#208) | Propagate `_CONFIDENCE` across all `service_worker` live paths ([#245](../backlog/new/245_web_service_parity_and_single_server.md)) |
| **GIS / 3D interoperability** | `GEOREF` round-trip and zero-dependency `leadline export` GeoJSON/FlatGeobuf/GLB (#243) | Keep parity in the web worker/gateway (#245) and client (#246) |
| **Stage 5: Routing & passability appraisal** | `src/routing/` passability/planner (#173); `leadline route` CLI + three-mode gates (#242) | Author visual review of the Stage-5 gates; interactive route appraisal in the client ([#246](../backlog/new/246_web_client_channels_georef_and_routing.md)) |
| **2. Stage 6 & The Story** | `leadline report` reproducible CLI (#174); `TIMELOG.md`, `JOURNEY.md`, `gates/MANIFEST.md` (#164) | `docs/article/` bundle, `regen_gates.sh` Stage 5/6 and project narrative digest ([#244](../backlog/new/244_stage6_article_package_and_gate_regen.md)) |
| **Interactive Web Workspace** | `leadline_service_worker` + Node gateway (#175), tokens (#179), 2D/3D MapLibre+deck.gl client (#178) | Worker/gateway parity + single-server hosting ([#245](../backlog/new/245_web_service_parity_and_single_server.md)), WGS84 + channels + live routing UI ([#246](../backlog/new/246_web_client_channels_georef_and_routing.md)) |

---

## Milestones

- **M0 — Stabilise & Split Build.** *(DONE — #163, #164, #165, #166, #168, #169, #192)*
  `leadline_product` / `leadline_lab` split, Release CI warning-clean, `archcheck` zero-debt pre-commit,
  `gates/MANIFEST.md`.
- **M1 — Product Surface v1 (Stage 4).** *(DONE — #161, #162, #167, #170, #171, #172, #194, #208, #238)*
  `tension` default promoted on blind hold-out, `ISO2` confidence with overshoot detection, accepted
  `gates/stage4_headline.png`, C++ channel axes `<out>.iso.channels`.
- **M2 — Clean Product CLI, Stage-5 Routing & GIS Export.** *(Mostly DONE — #239, #241, #173, #242, #243)*
  Remaining: [#247](../backlog/new/247_whole_chart_5s_performance_budget.md) whole-chart ≤ 5 s Release budget
  and the author's visual acceptance of `gates/stage5_three_modes{,_synth}.png`.
- **M3A — Stage 6 & Reproducible Article Package.** *(ACTIVE — #174 done, #244 open)*
  [#244](../backlog/new/244_stage6_article_package_and_gate_regen.md) `docs/article/` + `regen_gates.sh` +
  `TIMELOG`/`JOURNEY` digest.
  - _Exit:_ Every figure and metrics table regenerates from `scripts/regen_gates.sh` and `leadline report`.
- **M3B — Live Single-Server Web Demo.** *(ACTIVE — #245/#246 open)*
  [#245](../backlog/new/245_web_service_parity_and_single_server.md) worker/gateway parity + static hosting;
  [#246](../backlog/new/246_web_client_channels_georef_and_routing.md) georeferenced 2D/3D client with
  channel axes and interactive `draft / UKC` route appraisal.
  - _Exit:_ One command starts the full web app (`web/gateway` + `leadline_service_worker` + `web/client/dist`)
    with live A/B compare, sections, confidence hatching, channel axes, and advisory routing.
- **Landform objects / expected thalwegs.** *(REOPENED IN PARALLEL — author, 2026-12-23)*
  [#119](../backlog/completed/119_embayment_corridor_geometry_detection.md) embayment/corridor geometry;
  [#118](../backlog/completed/118_expected_thalweg_geometry_first.md) geometry-expected axes;
  [#251](../backlog/completed/251_bank_pit_deep_object_detection.md) bank/pit objects;
  [#252](../backlog/new/252_landform_guided_surface_no_invented_extrema.md) measured surface use;
  [#253](../backlog/new/253_landform_classifier_model_layer_rendering.md) classifier/model-layer rendering.
  This is scoped research, not a Product v1 completion blocker unless the author reprioritizes it.
- **Future (post-v1, parked in `backlog/future/`):**
  Native C++ S-57 upload service (#177), binary scene transport (#176), GDAL S-102/GeoPackage grid export (#180),
  multi-tenant accounts/quotas/ops (#181–#187), and the still-parked Stage-4 surface v2 research (#218, #224,
  #226, #228–#235).

## Guardrails

1. **No uncontrolled Stage-4 rabbit holes during M2–M3:** product surface default stays `tension` (#161);
   experimental flags are deleted or promoted, never left behind (#239). The author-reopened
   #119/#118/#251–#253 landform-object track is a scoped exception, not a license to unpark the rest.
2. **WIP ≤ 3** across active branches/worktrees; every ticket in `backlog/new/` is scoped with deterministic
   verification.
3. **Advisory framing everywhere:** every CLI export, gate image, report, and web screen carries both
   per-element confidence and the explicit advisory non-navigation disclaimer (BRIEF §0.5).
4. **Geometry-expected axes are not measurements:** any future landform export or surface use must preserve
   provenance/confidence and must not invent unsupported extrema (`DECISIONS.md`, 2026-12-23).
