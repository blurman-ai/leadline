# Backlog review — 2026-07-02

Snapshot of the active queue (`new/` + `wip/` + `future/`) with classification. Auto-overwritten by
`/backlog-review`. Supersedes the 2026-06-27 snapshot (whose "move to completed" recommendations —
066/072/087/099/106/_triage/051 — have since been actioned).

**Counts:** 46 active (33 `new/`, 11 `wip/`, 2 `future/`) + 62 `completed/`.
- Stale / mis-filed: **13** (5 shipped but sit in `new/`; 2 cores shipped; 4 `wip/` with stale
  "not committed" notes; 2 `wip/` with a wrong `Status:` header).
- True quick wins (actionable now): **1** (112). One more (039) is a quick win but blocked.
- Templates / no analysis: **1** (095).
- **needs-citation stop-points: 0** — every non-trivial method carries a public source (clean-room healthy).
- Blocked: the whole Stage-5 routing chain (034/035/036/037 → 039) and most of the 098 umbrella chain.

## Applied 2026-07-02 (this pass)

- **Moved to `completed/`:** 050, 052, 057, 085, 086 (visual gates accepted by author), 055 (Part 1 shipped,
  Part 2 dropped as superseded by 043), 089 (superseded by #113), 068 (merged into 070), 112 (quick win done).
- **Trimmed in place (`new/`):** 024, 025 (cores shipped — banner points to the thin remainder).
- **Progress notes corrected (`wip/`):** 083 (Part A committed `a3e4333`), 107 (Step 1 committed `f6310bc`).
- **Filing:** 095 `wip→new` (unstarted), 096 `Status: wip`. 070 marked primary + absorbed 068's REST fallback.
- Memory rule created (per #085 DoD): `visualize-features-through-probe`.
- Still open per author decision: the 038 DoD-premise reformulation (geomorph currently loses to naive);
  the Stage-5 routing chain; the 098 umbrella.

> **Git-date caveat:** nearly every file shows `2026-06-27` because the RU→EN translation (#109) rewrote
> the whole tree that day. Git mtime is therefore useless as a staleness signal; staleness below is judged
> by *content vs. actual repo state* (file existence + commit hashes verified), not by date.

---

## Stale / mis-filed

Highest-value section. These are done or superseded but still sit in `new/`/`wip/` with unstarted-looking
DoDs. Per CLAUDE.md a completed task is *rewritten into documentation* — that rewrite is the action.

| File | Reason | Recommendation |
|---|---|---|
| new/050_paraview_vtk_export | Implemented: `src/export/vtk_export.{h,cpp}`, `/view-paraview`, `docs/VIEWER_PARAVIEW.md`. Only the author's eyeball gate is open. | Eyeball gate → **move to completed** (rewrite to docs). |
| new/052_threejs_viewer_html | Implemented: `tools/viewer/viewer.html`, `src/export/viewer_json.cpp`, `/view`. Completed **106** is built on top of it. | Eyeball gate → **move to completed**. |
| new/055_surface_continuity_creases | Part 1 (crease-aware C1 / Clough-Tocher) is the **production default** (`main.cpp:278` `SurfaceMethod::CloughTocher`), committed + tested. Part 2 (Coons stitching) is undercut by completed **043** ("Coons does NOT beat P1"). | **Split:** Part 1 → completed (docs); Part 2 → drop as superseded by 043. |
| new/057_surface_self_test | Implemented + committed: `src/validate/surface_diag.{h,cpp}`, `tests/surface_diag_test.cpp`; used as the acceptance metric for 055/058. | **Move to completed** (rewrite to docs). |
| new/089_robust_feature_detection | First slice shipped (`feature_label.{h,cpp}`, `c068f28`/`ca8a533`). Classifier surface has since moved to **#113** (wip, today) + 108/114/115/116; JOURNEY 2026-07-02 notes the gate was showing a retired classifier. | **Supersede by #113** (or rewrite to docs); do not work as written. |
| new/024_perface_slope_aspect_gradient | Core (`faceSlope`/`faceSlopes` in `src/geomorph/slope.*`) shipped; file self-declares it "already done". Only a thin export/viewer/`dz/dn` layer remains. | **Trim** to the thin remainder or fold into umbrella 053. |
| new/025_tin_curvature_ridges_banks | Detector (`planCurvatureAt` in `src/geomorph/curvature.*`) shipped; remaining bank-lift mirrors completed **051**. Original `ridge_valley.*` line-extraction never built — replaced by coherent-components architecture (per STATUS.md). | **Refocus** on the bank-lift remainder; drop the retired line-extraction sub-scope. |
| wip/085_debug_draw_probe | All 6 commits landed (`4fd724d`, `860b947`, …); file still says commits 4–6 "uncommitted". Only `/view` gate open. | Update progress → gate → **move to completed**. |
| wip/083_thalweg_contour_skeleton | Part A committed (`a3e4333`: `skeleton.cpp` + 5 tests + `z_thalweg` layer); file omits it. B/C/D blocked on 085. | Update progress (A done); keep in `wip/` for B/C/D. |
| wip/086_thin_synthetic_scene | DP+Chaikin shipped + remeasured; awaiting eyeball since 06-27; scope being absorbed by 095/096. | Eyeball gate → **move to completed**; note absorption. |
| wip/107_coastline_land_at_zero | Step 1 (coastline→0) committed (`f6310bc`, bundled with #106); file says "not committed". Step 2 (quay height) needs an author A/B/C/D tagging decision. | Update progress (Step 1 done); keep `wip/` for Step 2 decision. |
| wip/095_cartographic_synthetic_chart_input | `Status: new` header, no `Start date`, no progress, pure spec — but filed in `wip/`. Genuinely unstarted. | **Roll back to `new/`** (or actually start it). |
| wip/096_reset_quality_budgets | `Status: new` header contradicts body (categorization + baseline RMSE table done 06-24). Blocked by 095. | **Fix header to `wip`**; keep. |

---

## Quick wins

| File | Goal | Module | Stage | Note |
|---|---|---|---|---|
| new/112_test_scratch_hygiene | Route test scratch files to a temp/build dir, not cwd | TESTS | 0/meta | **Actionable now** — no blockers, exact offending files enumerated. |
| new/039_article_assets_export | Package 6 gates + metrics + TIMELOG → `docs/article/` | DOCS | 6 | Quick but **blocked on 038** (and transitively on Stage 5). |

---

## Medium tasks

| File | Goal | Module | Stage | Note |
|---|---|---|---|---|
| new/032_depare_gap_real_vs_coded | Classify DEPARE-boundary Wall / Slope / Ambiguous | GEOMORPH | 4 | Startable (deps 028/029 done). Declared-block on 033 is moot (033 shipped). |
| new/038_quantitative_validation_metrics | Per-region RMSE/MAE/max + headline reduction | VALIDATE | 6 | **Code largely exists** (`error_metrics.h`, `headline_gate`). But DoD/invariant #4 ("geomorph beats naive") assumes a premise STATUS.md revised (real chart: geomorph −15.8%). **Revise DoD before coding the CSV wrapper.** |
| new/060_golden_crop_fixtures | Real-data golden crops for bank/pit loop case | TESTS | cross | Open; step 2 needs author approval. |
| new/064_spike_bank_overdetection | Why bank/pit detector over-fires on real tiles | GEOMORPH | 4 | Open spike; criterion choice deferred to DECISIONS (correct). |
| new/065_spike_ct_free_edge_folds | Why CT surface folds on 14/100 real tiles | GEOMORPH | 4 | Open spike; tension already refuted as cause. |
| new/068_real_chart_via_rest | Real chart via NOAA ENC REST JSON | INGEST | 1→4 | Overlaps 070 (see duplicates). |
| new/070_real_chart_via_gdal_s57 | Real S-57 .000 via GDAL/pyogrio | INGEST | 1→4 | Feasibility proven; blocks 071. |
| new/071_read_s57_properly | DEPARE ranges, walls on discontinuities, validation | INGEST | 1+4 | Blocked by 070. Compound scope — watch for hard. |
| new/093_revision_surface_refine_zoo | Classify legacy methods KEEP/QUARANTINE/REMOVE | INTERPOLATE | 4 | Cleanup; run isolated from the 087–091 chain. |
| new/114_classifier_why_overlay | Per-component "why" data in viewer | GEOMORPH | 4 | Surfaces a real bug: two divergent elongation formulas. |
| new/115_vertex_provenance_for_insertion | Tag source-vs-Steiner vertices | DCEL | 4 | Prerequisite for 098's surface wiring; #113 needs it. |
| new/116_contour_diag_surfacing | Surface contour angle/junction/levelfit diags | CONTOUR | 3-4 | Also removes ~24 MB stale generated viewer JS. |
| new/059_invalid_flat_methods_catalog | Catalog (not implement) flat-triangle fixes | CDT/DCEL | 3→4 | Reference doc; correctly cross-links completed 041/042. Complexity: n/a (reference). |
| wip/096_reset_quality_budgets | Re-arm RMSE/quality budgets for sparse input | TESTS | cross | Header mis-set (see stale). Blocked by 095. |
| wip/103_agent_section_probe | On-demand raw-seabed probe for self-check | VALIDATE | 4/6 | Stages 1-5/7 done; stage 6 wiring + doc open; addendum waits on #113/#115. |
| future/054_pin_isobaths_to_walls | z-double at wall edges | GEOMORPH | 4 | Node-based part already implemented (+4.8% at wall); edge-based part deferred behind 098. |

---

## Hard / blocked

| File | Blocker |
|---|---|
| new/034_passability_go_nogo | **`src/routing/` does not exist** (first Stage-5 task) + Stage-4 gate not closed. |
| new/035_three_mode_routing_figure | Blocked by 034 + gate 4. |
| new/036_ais_tracks_overlay | Blocked by 035 + gate 4. |
| new/037_stage5_gate_three_mode_panel | Blocked by 035, 036 + gate 4. |
| new/098_upscale_rebuild_umbrella | Umbrella; needs 095+096 (honest sparse input + baseline) or steps are unmeasurable. Chain 087→088→092→089→091→090. |
| new/088_robust_gradient_field | Umbrella step 2; depends 024 (done). Startable; blocks 089/090/091. Not started (no `gradient_field.*`). |
| new/092_contour_correspondence | Umbrella step 3; depends 083 (wip). Not started. |
| new/090_morphing_penalty_terms | Umbrella terminal consumer; depends 092/088/089/091 — most blocked of the chain. |
| new/091_hormann_c1_slope_line | Umbrella spike; depends 092/088/083. 090↔091 order unsettled. |
| new/108_morse_smale_channels | Deps 028/083/027 done → startable; target architecture for the classifier (feeds #113). |
| wip/063_spike_geomorph_worse_than_naive | Root cause (tension) found; **needs author fork decision** (4 options) on CT's role. |
| wip/084_data_dependent_triangulation | (A)(B) done+tested, uncommitted; **awaiting author threshold/weight review** before commit. |
| wip/113_flooding_persistence_classifier | Most active task (authored today); `merge_tree.{h,cpp}`+test untracked (stage A). Stage C → #108; insertion → #115. |
| new/025 / new/055 / new/089 | Hard as originally scoped but partly shipped — see Stale. |

---

## Without analysis / needs-citation

| File | What's missing |
|---|---|
| wip/095_cartographic_synthetic_chart_input | Pure spec — no `Start date`, no Progress section, no measurement. Only true template in the queue. Belongs in `new/`. |

**needs-citation: none.** All non-trivial methods carry a public source. Spot-checked: 108 (Morse-Smale)
cites Bremer/Edelsbrunner/Hamann/Pascucci 2004 + Edelsbrunner/Harer/Zomorodian 2003; 113 cites
Carr-Snoeyink-Axen 2003 + Cohen-Steiner 2007; 032's discriminator is a documented *frontier heuristic*
(resolved 2026-06-27, IHO S-4/S-57 + Guilbert 2016); 064 correctly defers its criterion choice to DECISIONS.

---

## Duplicates / related

| Files | Proposal |
|---|---|
| 068 ↔ 070 (↔ 071) | Same goal (real-chart ingest): REST-JSON vs GDAL-S57-direct. 068's own text calls 070 "truer". **Pick 070 as primary**, demote 068 to a documented fallback (or merge). 071 builds on 070. |
| 095 ↔ 096 | Companions ("cartographic sparse input"). Keep both; already cross-linked. Fix 096's header, roll 095 back to `new/`. |
| 050 + 052 (+ completed 106) | One viewer initiative (VTK → three.js → gallery). 050/052 engineering-done, awaiting gate; 106 already built on top. |
| 024 + 025 + 053 + 054 | 053 is the umbrella; 024/025 cores shipped, 054 node-part shipped & deferred. **Refresh 053's text** — it still describes 054 as "not started". |
| 087(done) / 088 / 092 / 089 / 091 / 090 under 098 | The upscale-rebuild chain. Keep as a chain; **089 is stale** (superseded by #113). |
| 055 Part 2 ↔ completed 043 | 043 already rejected Coons vs P1. **Drop 055 Part 2.** |
| 089 / 103 / 108 / 113 / 114 | Classifier evolution. **#113 (active) is the current surface**; 089 superseded; 108 is the target; 103's coherence stopgap is replaced by 113; 114 surfaces its "why". |
| 038 ↔ completed 033 / 069 | 038's metrics API already exists in `error_metrics.h` + `headline_gate` (header comment literally "033/038/069"). 038 = a thin CSV export + a **DoD premise fix**, not fresh design. |
| 059 ↔ completed 041 / 042 | 059 is a reference catalog that correctly points at shipped 041/042. Keep as reference. |

---

## Meta / research (not a pipeline task)

| File | State |
|---|---|
| wip/111_investigate_agent_task_softening | Research spun out of #110. Its own **CONCLUSION (2026-06-28)** says the core question is answered (softening is model-intrinsic; fix = external machine gate). Remaining is optional (more replications; fold into the writeup). **Candidate to close** once folded into the RCA/post, or keep `wip/` if replications continue. |
