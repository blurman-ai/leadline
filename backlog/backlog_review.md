# Backlog review — 2026-07-18

Snapshot of the active queue (`new/` + `wip/`) with classification. Auto-overwritten by
`/backlog-review`. Supersedes the 2026-07-02 snapshot. Counts: **37 new · 16 wip · 73 completed**.
No task is >30 days by git date (project began 2026-06-19), so "stale" below means *queued/started
long, not moved, or overtaken by events* — not calendar age.

Complexity for tasks not re-read in full this pass is estimated from title + module; treat as a
hint, not a verdict.

## Housekeeping — DONE 2026-07-18 (moved to `completed/`)

135, 070, 071, 063 moved this pass (with supersede/verdict notes appended). Table below is the record.

## Housekeeping — the four actioned

| File | State | Recommendation |
|---|---|---|
| `new/135_quantizer_per_axis…` | **Status: DONE (2026-07-18)** yet sits in `new/` | **Move to `completed/`** — landed (commits 113c11c/6d568e0), scale() removed, gate proven. |
| `new/070_real_chart_via_gdal_s57` | thin queued task, no status/DoD body | **Move to `completed/` (superseded)** — real S-57 read via pyogrio is done: `012` + `068` (completed) + `enc_to_chart.py`, hardened by `129`/`133`. |
| `new/071_read_s57_properly_depare_walls` | thin queued task | **Move to `completed/` (superseded)** — DEPARE ranges (DRVAL1/2), VALDCO, COALNE→walls all read by `enc_to_chart.py`; DEPARE-in-range checked by `chart_audit`. Residue ("range validation") now covered by #133 collapsed-probe + crossing_audit. |
| `wip/063_spike_geomorph_worse_than_naive` | SPIKE, wip since 2026-06-23 | **Move to `completed/` w/ verdict** — the headline "is geomorph systematically worse" question was answered by the estimator thread: `125` (per-region worst: geo wins 23/25), `131` (scoreboard), `123`/`127` (case1 conditional, HSS regresses). 063 is subsumed. |

## Active front (current, not stale) — the estimator / insertion thread

Coherent 2026-07-17/18 cluster, actively worked (some in a parallel session):

| File | S | Module | Complexity | Note |
|---|---|---|---|---|
| `wip/122_point_insertion_microscope` | 4 | VALIDATE/TOOLS | medium | the eyes (point_lab); frozen-instrument промер |
| `wip/123_geo_worse_than_p1_on_slopes` | 4 | INTERPOLATE | medium | re-baselined on 1-to-1 grid (holds) |
| `wip/127_self_similar_shape_transfer` | 4 | INTERPOLATE | **closed-negative** | verdict: no transferable shape; re-baselined. Candidate to move to completed. |
| `new/128_fixture_irregularities_curvy` | 4 | GATES/TESTS | quick_win | make v2 isobaths curvy for the eye |
| `new/130_mls_stencil_crosses_coastline` | 4 | INTERPOLATE | medium | real bug from #125 (stencil eats land) |
| `new/132_scoreboard_parameter_sweep` | 4 | VALIDATE | medium | knob sweep vs per-category worst |
| `new/134_ingest_metric_is_a_fake_projection` | 1 | INGEST | hard | ~0.65% equirectangular error; **design choice open, not Haiku-safe** (my #133 spin-off) |
| `new/136_normals_frozen_at_source_isobath` | 4 | INTERPOLATE | medium | elastic heights (direction half) |
| `new/137_per_axis_length_area_diagnostics` | 6 | TOOLS | quick_win | mechanical per-axis in inspect_at/point_lab (my #135 spin-off; was unobservable until #133 — now unblocked) |
| `new/138_wider_gradient_support_spline` | 4 | INTERPOLATE | medium | ρ integration-scale reach (z half) |
| `new/139_bridge_triangles_channel_entrance` | 4 | CDT/INTERPOLATE | medium | where-to-insert (topology half) |

## Quick wins (< 1 day)

| File | Goal | Module | Stage |
|---|---|---|---|
| `new/137_per_axis_length_area_diagnostics` | scaleX/scaleY in the two inspection tools | TOOLS | 6 |
| `new/128_fixture_irregularities_curvy_isobaths` | curvy v2 isobaths for the microscope | GATES | 4 |
| `new/116_contour_diag_surfacing` | surface contour angle/junction diagnostics into probe | VALIDATE | 4 |
| `new/114_classifier_why_overlay` | per-component "why" overlay in viewer | GATES | 4 |
| `new/060_golden_crop_fixtures` | golden-crop fixtures from real data | TESTS | — |
| `new/115_vertex_provenance_for_insertion` | mark source vs inserted before geomorph | INTERPOLATE | 4 |

## Medium

| File | Module | Stage | Note |
|---|---|---|---|
| `new/024_perface_slope_aspect_gradient` | GEOMORPH | 4 | foundational geomorph op, still queued |
| `new/025_tin_curvature_ridges_banks` | GEOMORPH | 4 | curvature + ridge/bank |
| `new/088_robust_gradient_field_vertex_based` | GEOMORPH | 4 | part of the 098 upscale umbrella (see below) |
| `new/090_morphing_penalty_terms_visual_ablation` | INTERPOLATE | 4 | 098 umbrella |
| `new/118_bed_lines_geometry_first` | GEOMORPH | 4 | case-2 bed-lines, thalweg on flats |
| `new/119_navigation_channel_non_drgare` | GEOMORPH | 4 | ship-passage corridors |
| `new/124_real_chart_decimation_synthetic` | VALIDATE | 4 | variant-2 harness (normal_gap uses it) |
| `new/095_cartographic_synthetic_chart_input` | INGEST | 1 | lock synthetic as honest sparse input |
| `new/064_spike_bank_overdetection` | GEOMORPH | 4 | SPIKE, real-seabed over-detection |
| `new/065_spike_ct_free_edge_folds` | INTERPOLATE | 4 | SPIKE, CT free-edge folds |

## Hard / research

| File | Module | Note |
|---|---|---|
| `new/134_ingest_metric_is_a_fake_projection` | INGEST | open design choice (projection); needs a measured decision first |
| `wip/108_morse_smale_channels` | GEOMORPH | connected channel network from separatrices |
| `wip/113_flooding_persistence_classifier` | GEOMORPH | merge-tree + persistence, replaces per-face voting |
| `wip/083_thalweg_contour_skeleton` | GEOMORPH | medial-axis thalweg, PRIMARY method |
| `wip/117_steiner_by_geomorph_wrinkle_gate` | INTERPOLATE | Steiner seeding, wrinkle-aware |
| `wip/111_investigate_agent_task_softening` | DOCS/META | research (spun from #110); not code |

## Stale / at-risk — started, not moved ~12–25 days; likely parked by the estimator pivot

| File | wip since | Assessment |
|---|---|---|
| `wip/084_data_dependent_triangulation` | 2026-06-27 | oldest active; ABN diagonal swap — orthogonal to current thread, verify still wanted |
| `wip/098_upscale_rebuild_umbrella` (+ 088/090/091/092) | 2026-07-06 | the "upscale rebuild" chain (087→088→092→089→091→090). The #122+ case1/scoreboard pivot took a different route; **confirm the umbrella is parked or fold its live ideas (gradient field, slope-lines) into 136/138.** |
| `wip/091_hormann_c1_slope_line_spike` | 2026-07-11 | SPIKE inside 098 |
| `wip/092_contour_correspondence_slope_lines` | 2026-07-07 | gradient-field source; may feed 138 |
| `wip/096_reset_quality_budgets` | 2026-07-06 | budgets retune — depends on the estimator verdict settling (123/131) |
| `wip/103_agent_section_probe` | 2026-07-06 | agent self-check probe; verify still on the path |
| `wip/107_coastline_land_at_zero_datum` | 2026-07-02 | "Step 1 — done"? partial; WALL-to-0 datum. Related to 130 (coastline). |
| `wip/120_thalweg_from_pocket_boundary` | 2026-07-10 | CAT-immune thalweg; part of the thalweg cluster (083/108/118) |

## Later-stage (Stage 5–6, correctly waiting)

`new/034` passability · `035` three-mode routing figure · `036` AIS overlay · `037` stage-5 gate ·
`038` validation metrics · `039` article assets · `032` DEPARE-gap discriminator. All ~2026-06-27,
gated behind Stage-4 geomorph closing. Not stale — sequenced.

## Duplicates / related

| Files | Proposal |
|---|---|
| 070 / 071 / 012 / 068 | 070+071 superseded by 012+068+enc_to_chart (129/133) — move to completed |
| 063 / 123 / 125 / 127 / 131 | 063's SPIKE question answered by the estimator thread — move 063 to completed w/ verdict |
| 098 / 088 / 090 / 091 / 092 | one umbrella + members; decide parked-vs-live as a unit |
| 083 / 108 / 118 / 120 | thalweg/channel-network cluster — 4 tasks on channels; consider one umbrella |
| 134 / 137 | both #133/#135 spin-offs; 137 quick + unblocked, 134 hard + needs decision |
| 138 / 139 | the two halves (z-mechanism / where-to-insert) of one earmark; already cross-linked |

## Summary

- **Total active:** 53 (37 new, 16 wip).
- **Act now (housekeeping):** 4 to move to completed — **135 (DONE), 070, 071, 063**; plus **127**
  (closed-negative) a candidate.
- **Quick wins:** ~6 (137, 128, 116, 114, 060, 115). 137 is unblocked by #133 and mechanical.
- **Active front:** the estimator/insertion thread (122/123/127 wip + 128/130/132/134/136/137/138/139).
- **At-risk/parked:** the 098 upscale umbrella cluster (088/090/091/092) and older wip (084) — the
  #122+ pivot overtook them; author to confirm park-or-fold.
  **RESOLVED 2026-07-18 (Fable, verdicts appended to each file):** 084/088/091/098 FOLDED →
  completed (084 measured JOURNEY §61 + absorbed by #139; 088 superseded by normal_gap +
  Renka–Cline; 091 spike ANSWERED → shipped as hss/case1, scope = nearshore per #131; 098 umbrella
  program replaced by RESEARCH_LOOP). 090/092 PARKED with scoped revival conditions (092 may feed
  #138 bandwidth; 090's placement question migrated to #139/#136 structure-first).
- **needs-citation / clean-room stop:** none this pass (134 uses standard geodesy; 138 cites
  Weickert / Jones-Durand-Desbrun — both public).
- No calendar-stale (>30d) tasks; no empty templates requiring deletion.
