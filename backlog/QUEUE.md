# Queue — current

_Updated: 2026-12-25. `backlog/wip/` is empty. Product-v1 tickets remain active, and the author has explicitly reopened the landform-object line._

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
| [#252](new/252_landform_guided_surface_no_invented_extrema.md) | Measure and, only if validated, use landform objects in insertion-relaxation surface reconstruction | none (#118 done) | `src/interpolate`, insertion/placement/relaxation harness |
| [#253](new/253_landform_classifier_model_layer_rendering.md) | Unified landform classifier/export contract and model-layer rendering of observed vs expected axes, banks and pits | none (#118 done) | `src/export/classifier_scene.cpp`, `src/debug/probe.*`, viewer/export contract |
| [#257](new/257_confidence_layer_green_to_red.md) | Confidence layer from green to red; flat bays always uncertain | none (#258 done) | confidence layer, viewer |
| [#259](new/259_demo_film_and_interactive_page.md) | Film in two cuts: navigation (the chart says no) and geometry engine | #309 for the tide scene | film renders |
| [#310](new/310_frame_where_controls_move_the_isobath.md) | The frame where each of eleven controls visibly moves one isobath, for the engineering film | none (#264 done) | film stills, `gates/310_isobath_controls/` |
| [#312](new/312_strait_closed_by_a_wide_band.md) | A strait on a Japanese chart closed by one wide depth band, and what the surface gives there; for the navigation film | none | route appraisal, film stills |
| [#313](new/313_route_in_straight_legs.md) | A route in straight legs with turn points and a least distance to refused water, as ships sail | none | routing |
| [#304](new/304_teeth_in_narrow_side_channels.md) | Teeth in the narrow side channels, left over from #303 | none | channel beds |
| [#260](new/260_delaunay_drops_a_thin_convex_quad.md) | `delaunay` drops a thin convex quadrilateral | none | `src/delaunay.*`, tests |
| [#263](new/263_shore_without_a_line.md) | Shore without a coastline in the chart | none | ingest, `land_mask` |
| [#311](new/311_isobaths_at_real_quays.md) | Isobaths at real quays: no bundles, no zigzags; left over from #264 | none | isobaths at walls |
| [#269](new/269_bed_goes_below_soundings_far_away.md) | The bed of a channel goes below every sounding it reaches | #265 | `channel_bed` |
| [#270](new/270_dome_inside_a_closed_isobath.md) | Depth inside a closed isobath with no sounding | none | `tension_surface` |
| [#271](new/271_levels_around_a_first_guess.md) | Levels that bound a vertex come from its first guess | none | `tension_surface` |
| [#282](new/282_beds_move_depths_far_away.md) | Beds of channels move depths kilometres away | none | `tension_surface` |
| [#283](new/283_junctions_of_channels_found_apart.md) | Which channel goes on where three channels found apart meet | none | `isobath_channels`, `channel_net` |
| [#256](new/256_recheck_rejected_ideas_by_their_test.md) | Recheck ideas rejected by a wrong test | on hold (author) | research |

---

## Completed on 2026-12-29

| Ticket | Outcome |
|---|---|
| [#309](completed/309_tide_window_appraisal.md) | `leadline route` takes a water level and finds tidal windows; place for the film: Cooper River, US5SC1LO |

## Completed on 2026-12-26

| Ticket | Outcome |
|---|---|
| [#281](completed/281_main_line_takes_the_deep_arm.md) | The main line of a channel goes on into the deeper arm, in the product by default |
| [#287](completed/287_evidence_outlives_the_limiter.md) | Places that the limiter only moved err like assumed ones; the rule of #257 stays, no code changed |

## Completed on 2026-12-25

| Ticket | Outcome |
|---|---|
| [#118](completed/118_expected_thalweg_geometry_first.md) | Thalweg lines of channels, bays and side valleys, `<out>.iso.thalwegs`, on by default |
| [#267](completed/267_surface_dives_where_no_sounding_is.md) | No hollow and no hump in open water without a charted depth. |
| [#262](completed/262_bed_held_up_by_depth_area_and_sills.md) | The bed is held by soundings, not by the depth area; sills and teeth are gone. |
| #261 | Isobaths up to the shore: three land masks, narrow creeks are drawn. |
| #266 | Isobaths below the deepest charted contour, only round hollows a sounding reaches. |
| [#258](completed/258_channel_bed_along_the_middle.md) | Bed along the middle of every channel, in the product by default |
| [#255](completed/255_channel_from_parallel_isobaths.md) | Channels between any two walls; in the product through #258 |
| [#119](completed/119_embayment_corridor_geometry_detection.md) | Bays and corridors from chart geometry; library and probe |
| [#251](completed/251_bank_pit_deep_object_detection.md) | Banks, pits and drying ground as objects; library and probe |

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

- **2026-12-26:** [#285](future/285_line_ends_before_the_chart_edge.md) (a main line ends before the chart edge) is parked in `future/`: measured, few lines gain.
- **2026-12-23 landform reopening:** #118/#119 moved out of `future/` and rewritten around the author's
  expected-thalweg definition; #251–#253 added. #226/#234 remain parked as research history/benchmarks;
  do not port the Python classifier wholesale.
- **2026-12-21 product pivot:** #126, #134, #218, #224, #226, #228, #229, #230, #231, #232, #234, #235,
  #240 remain parked in `future/` unless a new author steer says otherwise.
