# Queue — current

_Updated: 2026-12-23. `backlog/wip/` is empty. Product-v1 tickets remain active, and the author has explicitly reopened the landform-object line._

**Two active tracks.**

1. **Product v1 completion (author, 2026-12-21):** clean CLI & 5 s performance gate, Stage-5 routing UI,
   GIS/3D exports, Stage-6 reproducible report/article assets and live web workspace.
2. **Landform objects / expected thalwegs (author, 2026-12-23):** define and use banks, pits/deeps and
   geometry-expected channel axes; show them in the classifier and on the model layer. This reopens part
   of the Stage-4 R&D line that was parked during the product push. The reopening is intentional, not an
   oversight: tickets #118/#119 were rewritten, and #251–#253 were added.

Every ticket in `backlog/new/` is scoped with explicit evidence, ownership (`Touches` where applicable),
and deterministic checks. Respect `WIP ≤ 3`: the landform track is queued behind/alongside product-v1 work;
do not start dependency-blocked tickets early.

---

## Wave 1 — Product v1, ready immediately

| Ticket | What | Depends on | Primary touches |
|---|---|---|---|
| [#247](new/247_whole_chart_5s_performance_budget.md) | Whole-chart 5 s Release budget (`product_perf_gate`: 15/25 charts over; confidence sampler first) | #241 | `src/geomorph/confidence.cpp`, `src/interpolate/tension_surface.cpp`, `src/geomorph/channel_axes.cpp` |
| [#244](new/244_stage6_article_package_and_gate_regen.md) | **Stage 6b (Track A):** `docs/article/` package, `regen_gates.sh` Stage 5/6, `TIMELOG` & `JOURNEY` top-10 | #174, #242 | `TIMELOG.md`, `docs/article/*`, `tools/export_article_assets.py`, `scripts/regen_gates.sh` |
| [#245](new/245_web_service_parity_and_single_server.md) | **Web Part 1 (Track B):** `leadline_service_worker` parity (`_CONFIDENCE`, `GEOREF`, `channels/axes`) & single-server `web/gateway` | #243 | `src/service/service_worker.cpp`, `src/export/probe_json.*`, `web/gateway/` |
| [#246](new/246_web_client_channels_georef_and_routing.md) | **Web Part 2 (Track B):** `web/client` WGS84 `GEOREF`, channel-axes layer & interactive Stage-5 routing | #173, #245 | `src/service/service_worker.cpp`, `web/gateway/`, `web/client/` |

## Wave 2 — Landform objects / expected thalwegs

| Ticket | What | Depends on | Primary touches |
|---|---|---|---|
| [#119](wip/119_embayment_corridor_geometry_detection.md) | Detect embayment/corridor water compartments from chart geometry, especially bays closed off from isobaths | none | new `src/geomorph` detector/probe, tests, gates |
| [#251](new/251_bank_pit_deep_object_detection.md) | Consolidate bank/pit/deep detection into provenance-bearing object records | none | `src/geomorph/bank_pit.*`, `skeleton.*`, `contour_loop.*`, `merge_tree.*`, tests/probe |
| [#118](new/118_expected_thalweg_geometry_first.md) | Reconstruct geometry-expected thalweg/channel centrelines up to confirmed depth evidence | #119 | expected-axis probe/API, skeleton/CAT/BPSplit machinery, tests/gates |
| [#252](new/252_landform_guided_surface_no_invented_extrema.md) | Measure and, only if validated, use landform objects in insertion-relaxation surface reconstruction | #118, #251 | `src/interpolate`, insertion/placement/relaxation harness |
| [#253](new/253_landform_classifier_model_layer_rendering.md) | Unified landform classifier/export contract and model-layer rendering of observed vs expected axes, banks and pits | #118, #251 | `src/export/classifier_scene.cpp`, `src/debug/probe.*`, viewer/export contract |

---

## Completed on 2026-12-21 (kept for orientation)

| Ticket | Outcome |
|---|---|
| [#242](completed/242_stage5_route_cli_and_three_mode_gate.md) | `leadline route` CLI & three-mode headline gate; gates remain PENDING author review |
| [#243](completed/243_georef_and_product_gis_exports.md) | `GEOREF` round-trip; zero-dep `leadline export` GeoJSON/FGB/GLB |
| [#174](completed/174_stage6_metrics_and_article_assets.md) | `leadline report` reproducible CLI; byte-identical metrics exports |

## Stale branches and worktrees — cleanup candidates (destructive; author confirmation)

- Merged bb threads (0 commits ahead of `master`): `bb/216-…`, `bb/219-…`, `bb/220-…`, `bb/221-…`.
- Completed/parked local worktrees in `.worktrees/`: `238` (merged in `bf320a0`), `exp-231`, `glm-227`, `glm-235`; `.worktrees/225-chart-signal` (`t/225-chart-signal`) still holds 3 unmerged research commits.

## Triage notes

- **2026-12-23 landform reopening:** #118/#119 moved out of `future/` and rewritten around the author's
  expected-thalweg definition; #251–#253 added. #226/#234 remain parked as research history/benchmarks;
  do not port the Python classifier wholesale.
- **2026-12-21 product pivot:** #126, #134, #218, #224, #226, #228, #229, #230, #231, #232, #234, #235,
  #240 remain parked in `future/` unless a new author steer says otherwise.
