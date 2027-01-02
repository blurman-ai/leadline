cmake_minimum_required(VERSION 3.18)
project(leadline LANGUAGES CXX)

# Target standard is C++20. On the Astra toolchain (g++ 8.3) this resolves to -std=c++2a
# (partial C++20); the code stays within that subset. STANDARD_REQUIRED OFF lets old
# compilers fall back instead of hard-failing configuration.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED OFF)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug)
endif()

# For clang-tidy and other tooling.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_compile_options(-Wall -Wextra)

# Configure-time provenance stamp for output headers. Plain `--always` also works in
# repositories without tags; the macro remains a fixed string for one compiled binary.
execute_process(
  COMMAND git describe --always --dirty
  WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
  OUTPUT_VARIABLE LEADLINE_GIT_DESCRIBE
  OUTPUT_STRIP_TRAILING_WHITESPACE
  ERROR_QUIET
)
if(NOT LEADLINE_GIT_DESCRIBE)
  set(LEADLINE_GIT_DESCRIBE "unknown")
endif()
# Only the files that print it. As a global definition it changed the command line of every file, so each
# commit rebuilt the whole project.
set_source_files_properties(src/cli/commands.cpp src/params/param_schema.cpp PROPERTIES
  COMPILE_DEFINITIONS "LEADLINE_GIT_DESCRIBE=\"${LEADLINE_GIT_DESCRIBE}\"")

# Experimental lab/gate executables are opt-in; the default build contains only the core library,
# the product CLI, and tests.
option(LEADLINE_BUILD_LABS "Build experimental lab and gate executables" OFF)

# Scoped profiler (src/profile/profiler.h): measures wall-clock, diagnostic only,
# does not affect pipeline output. Off by default → LL_PROFILE_* macros become no-op.
# Off by default: a precompiled header hides a missing #include, so the gates build without it (#305).
option(LEADLINE_PCH "Precompile standard headers for a faster edit loop" OFF)

option(LEADLINE_PROFILE "Enable LL_PROFILE scoped timing instrumentation (diagnostic only)" OFF)
if(LEADLINE_PROFILE)
  add_compile_definitions(LL_PROFILE)
endif()

# Coverage instrumentation — GCC/Clang only, off by default. Driven by scripts/check_coverage.sh,
# which configures a dedicated build/coverage tree (never the normal Debug build). -O0 -fno-inline
# keep gcov line/branch data faithful. See archcheck scripts/check_coverage.sh for the gate.
option(LEADLINE_ENABLE_COVERAGE "Build with gcov/lcov coverage instrumentation (GCC/Clang only)" OFF)
if(LEADLINE_ENABLE_COVERAGE)
  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    message(FATAL_ERROR "LEADLINE_ENABLE_COVERAGE requires GCC or Clang")
  endif()
  add_compile_options(--coverage -O0 -fno-inline)
  add_link_options(--coverage)
endif()

# --- product/library boundary ---------------------------------------------
# Product binaries link only leadline_product. Modules consumed solely by lab
# executables or tests live in leadline_lab; the dependency is one-way.
add_library(leadline_product
  src/quantizer.cpp
  src/log.cpp
  src/params/param_schema.cpp
  src/predicates.cpp
  src/seabed.cpp
  src/interpolate/hormann_profile.cpp
  src/truth_field.cpp
  src/contour_extract.cpp
  src/contour_generalize.cpp
  src/chart.cpp
  src/chart_curve.cpp
  src/interpolate/source_spacing.cpp
  src/interpolate/graded_mesh.cpp
  src/interpolate/line_bend.cpp
  src/depare_contour.cpp
  src/cdt.cpp
  src/cdt_input.cpp
  src/dcel.cpp
  src/tin_field.cpp
  src/land_mask.cpp
  src/contour_tin.cpp
  src/densify.cpp
  src/stage4.cpp
  src/export/viewer_data.cpp
  src/export/vtk_export.cpp
  src/export/viewer_json.cpp
  src/export/probe_json.cpp
  src/export/tension_recompute.cpp
  src/export/classifier_scene.cpp
  src/export/gallery_export.cpp
  src/export/glb_writer.cpp
  src/export/quay_skin.cpp
  src/export/fgb_writer.cpp
  src/export/geojson_writer.cpp
  src/export/iso8211.cpp
  src/export/s101_writer.cpp
  src/export/s57_writer.cpp
  src/export/enc_contours.cpp
  src/interpolate/sample.cpp
  src/geomorph/slope.cpp
  src/geomorph/flow_direction.cpp
  src/geomorph/anisotropy.cpp
  src/interpolate/aniso_estimator.cpp
  src/interpolate/clough_tocher.cpp
  src/interpolate/curved_tin.cpp
  src/interpolate/level_line_slope.cpp
  src/interpolate/local_quad.cpp
  src/interpolate/refine.cpp
  src/interpolate/depare_index.cpp
  src/interpolate/strip_refine.cpp
  src/interpolate/strip_relax.cpp
  src/interpolate/insert_scheduler.cpp
  src/interpolate/correction_loop.cpp
  src/interpolate/ddt.cpp
  src/interpolate/local_relax.cpp
  src/interpolate/local_relax_qp.cpp
  src/interpolate/local_relax_qp_global.cpp
  src/interpolate/insert_generators.cpp
  src/interpolate/tension_surface.cpp
  src/interpolate/channel_bed_mesh.cpp
  src/interpolate/bounded_quadratic.cpp
  src/interpolate/extremum_limiter.cpp
  src/interpolate/closed_contour_guide.cpp
  src/interpolate/contour_hinge.cpp
  src/validate/error_metrics.cpp
  src/validate/iso_eye.cpp
  src/geomorph/confidence.cpp
  src/geomorph/distance_confidence.cpp
  src/geomorph/charted_triangles.cpp
  src/geomorph/depth_evidence.cpp
  src/export/confidence_attributes.cpp
  src/export/support_midpoints.cpp
  src/geomorph/curvature.cpp
  src/geomorph/feature_label.cpp
  src/geomorph/feature_support.cpp
  src/geomorph/merge_tree.cpp
  src/geomorph/corridor.cpp
  src/geomorph/quay_depths.cpp
  src/geomorph/quay_seam.cpp
  src/geomorph/wall_zdouble.cpp
  src/geomorph/bank_pit.cpp
  src/geomorph/landform_objects.cpp
  src/geomorph/contour_loop.cpp
  src/geomorph/contour_graph.cpp
  src/geomorph/contour_correspondence.cpp
  src/geomorph/segment_index.cpp
  src/geomorph/contour_slope_line.cpp
  src/geomorph/thalweg.cpp
  src/geomorph/flat_correct.cpp
  src/geomorph/skeleton.cpp
  src/geomorph/channel_axes.cpp
  src/geomorph/channel_axes_chart.cpp
  src/geomorph/chart_forms.cpp
  src/geomorph/hard_lines.cpp
  src/geomorph/isobath_breaks.cpp
  src/geomorph/channel_bed.cpp
  src/geomorph/channel_chords.cpp
  src/geomorph/channel_middle.cpp
  src/geomorph/channel_net.cpp
  src/geomorph/channel_ways.cpp
  src/geomorph/charted_lines.cpp
  src/geomorph/thalweg_meetings.cpp
  src/geomorph/water_faces.cpp
  src/geomorph/flat_drain.cpp
  src/geomorph/expected_thalweg.cpp
  src/geomorph/charted_faces.cpp
  src/geomorph/isobath_channels.cpp
  src/geomorph/ring_topology.cpp
  src/geomorph/shore_crossings.cpp
  src/geomorph/water_junction.cpp
  src/geomorph/water_mesh.cpp
  src/geomorph/water_reach.cpp
  src/validate/isobath_invariants.cpp
  src/validate/isobath_land_check.cpp
  src/validate/sounding_spikes.cpp
  src/routing/passability.cpp
  src/routing/route.cpp
  src/routing/tide_curve.cpp
  src/routing/tide_window.cpp
  src/validate/holdout.cpp
  src/validate/line_deviation.cpp
  src/debug/probe.cpp
)
target_include_directories(leadline_product PUBLIC src)

add_library(leadline_lab
  src/seabed_verif.cpp
  src/sounding_sample.cpp
  src/preprocess/contour_collapse.cpp
  src/geomorph/flow_accum.cpp
  src/geomorph/channel_init.cpp
  src/interpolate/nielson.cpp
  src/interpolate/coons.cpp
  src/validate/lab_scene.cpp
  src/validate/label_components.cpp
  src/validate/geometry_check.cpp
  src/validate/point_probe.cpp
  src/validate/scoreboard.cpp
  src/validate/face_set.cpp
  src/validate/profile_chain.cpp
  src/validate/geometry_inspection_case.cpp
  src/validate/geometry_inspection_export.cpp
  src/validate/geometry_profile.cpp
  src/geomorph/feature_coherence.cpp
  src/geomorph/contour_morph.cpp
  src/geomorph/sounding_constraint.cpp
  src/geomorph/carve.cpp
  src/geomorph/sliver.cpp
  src/validate/surface_diag.cpp
  src/validate/section_probe.cpp
  src/validate/kink_audit.cpp
  src/validate/iso_quality.cpp
  src/validate/isobath_corners.cpp
  src/geomorph/embayment.cpp
  src/geomorph/coast_headlands.cpp
  src/geomorph/shore_turn.cpp
  src/validate/upscale_audit.cpp
  src/validate/geometry_snapshot.cpp
  src/validate/faces_csv.cpp
  src/validate/strip_bench.cpp
)
target_include_directories(leadline_lab PUBLIC src)
target_link_libraries(leadline_lab PUBLIC leadline_product)

# --- binary ---------------------------------------------------------------
add_executable(leadline
  src/main.cpp
  src/cli/commands.cpp
  src/cli/product_registry.cpp
  src/cli/gen_seabed.cpp
  src/cli/stage1.cpp
  src/cli/stage1_grid.cpp
  src/cli/triangulate.cpp
  src/cli/cdt.cpp
  src/cli/densify.cpp
  src/cli/params.cpp
  src/cli/stage4.cpp
  src/cli/vtk_export.cpp
  src/cli/viewer_export.cpp
  src/cli/viewer_export_chart.cpp
  src/cli/gallery_export.cpp
  src/cli/route.cpp
  src/cli/route_tide.cpp
  src/cli/export_cmd.cpp
  src/cli/enc_export.cpp
  src/cli/report.cpp
  src/cli/tin_export.cpp
  src/cli/display_mesh.cpp
  src/cli/strip_scene.cpp
)
target_link_libraries(leadline PRIVATE leadline_product)

# --- #241: whole-chart product timing and peak-RSS gate (product build, no lab) ---
add_executable(product_perf_gate tools/product_perf_gate.cpp)
target_link_libraries(product_perf_gate PRIVATE leadline_product)

# --- #289: test of spikes at soundings on the product surface ---
add_executable(sounding_spikes tools/sounding_spikes.cpp)
target_link_libraries(sounding_spikes PRIVATE leadline_product)

if(LEADLINE_BUILD_LABS)

add_executable(leadline-lab
  src/cli/lab_main.cpp
  src/cli/commands.cpp
  src/cli/lab_registry.cpp
  src/cli/upscale_audit.cpp
  src/cli/insert_demo.cpp
  src/cli/steps_demo.cpp
  src/cli/viewer_export_insert.cpp
  src/cli/viewer_export_verif.cpp
  src/cli/demo_tin_json.cpp
  src/cli/probe_scene_utils.cpp
)
target_link_libraries(leadline-lab PRIVATE leadline_lab)

# --- demo: Clough-Tocher smoothing on a 4-point square (visual gate) -------------
add_executable(ct_square_demo tools/ct_square_demo.cpp)
target_link_libraries(ct_square_demo PRIVATE leadline_lab)

# --- gate: bank/pit lift on real seabed (CT vs CT+domes) ---------------------------
add_executable(bank_render tools/bank_render.cpp)
target_link_libraries(bank_render PRIVATE leadline_lab)

# --- audit: run full pipeline on a real bathymetry .grid, report anomalies ----------
add_executable(audit_grid tools/audit_grid.cpp)
target_link_libraries(audit_grid PRIVATE leadline_lab)

# --- gate: thalweg/ridge network over analytic seabed ------------------------------
add_executable(thalweg_render tools/thalweg_render.cpp)
target_link_libraries(thalweg_render PRIVATE leadline_lab)

# --- gate: per-face flow direction (026) over analytic seabed -----------------------
add_executable(flow_dir_render tools/flow_dir_render.cpp)
target_link_libraries(flow_dir_render PRIVATE leadline_lab)

# --- gate: flow accumulation + channel-init (027) over analytic seabed ---------------
add_executable(flow_accum_render tools/flow_accum_render.cpp)
target_link_libraries(flow_accum_render PRIVATE leadline_lab)

# --- gate: headline RMSE geomorph vs naive vs held-out truth (033/038/069) -------
add_executable(headline_gate tools/headline_gate.cpp)
target_link_libraries(headline_gate PRIVATE leadline_lab)

# --- gate: anisotropic interpolation along slope (030) ---------------------------
add_executable(aniso_gate tools/aniso_gate.cpp)
target_link_libraries(aniso_gate PRIVATE leadline_lab)

# --- gate: headline RMSE on REAL chart, held-out cross-validation (069) -----------
add_executable(headline_real tools/headline_real.cpp)
target_link_libraries(headline_real PRIVATE leadline_lab)

# --- Stage-4 closure: headline figure exporter (172) -------------------------------
add_executable(headline_stage4 tools/headline_stage4.cpp)
target_link_libraries(headline_stage4 PRIVATE leadline_lab)

# --- gate: carved thalweg depth profile (029) ------------------------------------
add_executable(carve_gate tools/carve_gate.cpp)
target_link_libraries(carve_gate PRIVATE leadline_lab)

# --- gate: per-cell confidence display (031) -------------------------------------
add_executable(confidence_gate tools/confidence_gate.cpp)
target_link_libraries(confidence_gate PRIVATE leadline_lab)

# --- probe: confidence against the error at hidden soundings (257) ----------------
add_executable(confidence_probe tools/confidence_probe.cpp)
target_link_libraries(confidence_probe PRIVATE leadline_lab)

# --- run the product on a REAL chart (sparse.chart from NOAA ENC S-57) --------------
add_executable(chart_audit tools/chart_audit.cpp)
target_link_libraries(chart_audit PRIVATE leadline_lab)

# --- gate: needle slivers (near-coincident contour vertices) export for render ----
add_executable(needle_slivers tools/needle_slivers.cpp)
target_link_libraries(needle_slivers PRIVATE leadline_lab)

# --- probe: why ridges in channels? (investigation, analytic seabed) ---
add_executable(thalweg_probe tools/thalweg_probe.cpp)
target_link_libraries(thalweg_probe PRIVATE leadline_lab)

# --- probe: landform object records (#251) ------------------------------------
add_executable(landform_object_probe tools/landform_object_probe.cpp)
target_link_libraries(landform_object_probe PRIVATE leadline_lab)

# --- gate: flat_gate (secondary wave) ---
add_executable(flat_gate tools/flat_gate.cpp)
target_link_libraries(flat_gate PRIVATE leadline_lab)

# --- gate: ddt_gate (084 DDT ABN swap) — TIN before/after diagonal swap along features ---
add_executable(ddt_gate tools/ddt_gate.cpp)
target_link_libraries(ddt_gate PRIVATE leadline_lab)

# --- harness: ddt_truth (084) — RMSE vs truth + morphological adequacy, parameter sweep ---
add_executable(ddt_truth tools/ddt_truth.cpp)
target_link_libraries(ddt_truth PRIVATE leadline_lab)

# --- diag: channel_probe (084 D) — channel underdive + why cross-edges don't swap ---
add_executable(channel_probe tools/channel_probe.cpp)
target_link_libraries(channel_probe PRIVATE leadline_lab)

# --- diag: contour_density (086) — isobath vertex density: synthetic vs real ENC ---
add_executable(contour_density tools/contour_density.cpp)
target_link_libraries(contour_density PRIVATE leadline_lab)

# --- diag: wrinkle_diag (063) — overshoot vs oscillation of CT-surface with tension ON/OFF ---
add_executable(wrinkle_diag tools/wrinkle_diag.cpp)
target_link_libraries(wrinkle_diag PRIVATE leadline_lab)

# --- gate: membership_gate (secondary wave) ---
add_executable(membership_gate tools/membership_gate.cpp)
target_link_libraries(membership_gate PRIVATE leadline_lab)

# --- gate: refine_gate (stage4 finale) ---
add_executable(refine_gate tools/refine_gate.cpp)
target_link_libraries(refine_gate PRIVATE leadline_lab)

# --- lab: upscale_lab (117, bake geomorph z into Steiner points) ---
add_executable(upscale_lab tools/upscale_lab.cpp)
target_link_libraries(upscale_lab PRIVATE leadline_lab)

# --- lab: point_lab (122, point-insertion microscope: insert ONE point, score its window) ---
add_executable(point_lab tools/point_lab.cpp)
target_link_libraries(point_lab PRIVATE leadline_lab)

# --- lab: case1_field (123, full-field eye: case1 vs naive/geo per route bucket, worst-case guard) ---
# --- lab: case1_cv (123, real-chart held-out CV of naive/geo/hss/case1 by bank/pit/slope) ---
# --- lab: case1_profile (123, vertical cross-section: truth/naive/geo/case1 + classification) ---
add_executable(case1_profile tools/case1_profile.cpp)
target_link_libraries(case1_profile PRIVATE leadline_lab)

add_executable(case1_cv tools/case1_cv.cpp)
target_link_libraries(case1_cv PRIVATE leadline_lab)

add_executable(case1_field tools/case1_field.cpp)
target_link_libraries(case1_field PRIVATE leadline_lab)

# --- lab: worst_cell (125, per-cell worst-vs-naive: argmax naive error per cell, geo/hss/case1 there) ---
add_executable(worst_cell tools/worst_cell.cpp)
target_link_libraries(worst_cell PRIVATE leadline_lab)

# --- lab: profile_shape (127, is the between-contour profile learnable/self-similar: (t,znorm) cloud) ---
add_executable(profile_shape tools/profile_shape.cpp)
target_link_libraries(profile_shape PRIVATE leadline_lab)

# --- lab: geo_scoreboard (131, per-category fidelity + smoothness across the estimator zoo) ---
add_executable(geo_scoreboard tools/geo_scoreboard.cpp)
target_link_libraries(geo_scoreboard PRIVATE leadline_lab)

# --- lab: bridge_audit (139 L0, bridge faces: count/span/bed-corner + the naive error they own) ---
add_executable(bridge_audit tools/bridge_audit.cpp)
target_link_libraries(bridge_audit PRIVATE leadline_lab)

# --- lab: bed_densify_lab (139 L1, insert bed nodes along the channel axis, re-score per category) ---
add_executable(bed_densify_lab tools/bed_densify_lab.cpp)
target_link_libraries(bed_densify_lab PRIVATE leadline_lab)

# --- lab: dredged_axis_gate (140, channel-axis face-set промер: analytic vs recovered centerline) ---
add_executable(dredged_axis_gate tools/dredged_axis_gate.cpp)
target_link_libraries(dredged_axis_gate PRIVATE leadline_lab)

# --- lab: channel_profile_lab (142, cross-profile channel recognizer: rim-pair predicate + chaining) ---
add_executable(channel_profile_lab tools/channel_profile_lab.cpp)
target_link_libraries(channel_profile_lab PRIVATE leadline_lab)

# --- lab: fusion_lab (143, classifier fusion: independent per-face witnesses, sum-rule, no vetoes) ---
add_executable(fusion_lab tools/fusion_lab.cpp)
target_link_libraries(fusion_lab PRIVATE leadline_lab)

# --- probe: crossing_audit (129, who makes crossing constraints on a real ENC: ingest-only, sweepable) ---
add_executable(crossing_audit tools/crossing_audit.cpp)
target_link_libraries(crossing_audit PRIVATE leadline_lab)

# --- gate: coons_gate (stage4 finale) ---
add_executable(coons_gate tools/coons_gate.cpp)
target_link_libraries(coons_gate PRIVATE leadline_lab)

# --- gate: dome_gate (stage4 finale) ---
add_executable(dome_gate tools/dome_gate.cpp)
target_link_libraries(dome_gate PRIVATE leadline_lab)

# --- gate: skeleton_gate (083-A contour-skeleton) ---
add_executable(skeleton_gate tools/skeleton_gate.cpp)
target_link_libraries(skeleton_gate PRIVATE leadline_lab)

# --- gate: verif_gate (v2 verification scene: recoverable thalweg + nearshore Dean strip) ---
add_executable(verif_gate tools/verif_gate.cpp)
target_link_libraries(verif_gate PRIVATE leadline_lab)

# --- gate: isobath_gate (isobath eye: mid-level isobaths of naive/geomorph/truth) ---
add_executable(isobath_gate tools/isobath_gate.cpp)
target_link_libraries(isobath_gate PRIVATE leadline_lab)

# --- diag: label_components_dump (component table + summary, 100-audit) ---
add_executable(label_components_dump tools/label_components_dump.cpp)
target_link_libraries(label_components_dump PRIVATE leadline_lab)

# --- #100: inspection package CLI (smoke pre-gate -> select cases -> write package) ---
add_executable(geometry_inspection_export tools/geometry_inspection_export.cpp)
target_link_libraries(geometry_inspection_export PRIVATE leadline_lab)

# --- #100: measure at a viewer-selected world coordinate (feedback -> diagnosis) ---
add_executable(inspect_at tools/inspect_at.cpp)
target_link_libraries(inspect_at PRIVATE leadline_lab)

# --- #103 gate: reconstruct isobaths from DEPARE ranges (DEPARE-only charts) ---
add_executable(depare_contours tools/depare_contours.cpp)
target_link_libraries(depare_contours PRIVATE leadline_lab)

# --- #103 #6: seabed cross-section (profile) — TIN depth along a world line ---
add_executable(section_profile tools/section_profile.cpp)
target_link_libraries(section_profile PRIVATE leadline_lab)

# --- #145: strip lab (hidden-isobath bench + triptych data; plot with tools/plot_strip_lab.py) ---
add_executable(strip_lab tools/strip_lab.cpp)
target_link_libraries(strip_lab PRIVATE leadline_lab)

add_executable(lines_first_lab tools/lines_first_lab.cpp)
target_link_libraries(lines_first_lab PRIVATE leadline_lab)

# --- #157: naive worst-case probe (per-sample strip measurement rows for analyze_naive_worst.py) ---
add_executable(naive_worst_probe tools/naive_worst_probe.cpp)
target_link_libraries(naive_worst_probe PRIVATE leadline_lab)

# --- #195: slope-line profile-warp evidence probe (measurement only, no surface modification) ---
add_executable(slope_profile_probe tools/slope_profile_probe.cpp)
target_link_libraries(slope_profile_probe PRIVATE leadline_lab)

# --- lab: real DTM fixture -> sparse chart (trench_80 etc.) -------------------------
add_executable(grid_to_chart tools/grid_to_chart.cpp)
target_link_libraries(grid_to_chart PRIVATE leadline_lab)

# --- #220: synthetic morphology testbed baseline census -----------------------------
add_executable(regions_bench tools/regions_bench.cpp)
target_link_libraries(regions_bench PRIVATE leadline_lab)

# --- #238: channel-axis detector bench (whole chart, timing, reference grid dump) -----
add_executable(channel_disagreement tools/channel_disagreement.cpp)
target_link_libraries(channel_disagreement PRIVATE leadline_product)

add_executable(channel_axes_bench tools/channel_axes_bench.cpp)
target_link_libraries(channel_axes_bench PRIVATE leadline_lab)

# --- #119: water-compartment geometry probe (embayments/corridors, debug export) ---
add_executable(embayment_probe tools/embayment_probe.cpp)
target_link_libraries(embayment_probe PRIVATE leadline_lab)

# --- #255: channels and ridges between isobaths of one level ---
add_executable(isobath_channel_probe tools/isobath_channel_probe.cpp)
target_link_libraries(isobath_channel_probe PRIVATE leadline_lab)

# --- #118: the thalweg lines of a chart without building its surface ---
add_executable(expected_thalweg_probe tools/expected_thalweg_probe.cpp)
target_link_libraries(expected_thalweg_probe PRIVATE leadline_lab)

# --- #258: edges from wall to wall of a channel, before and after its middle line ---
add_executable(channel_bed_lab tools/channel_bed_lab.cpp)
target_link_libraries(channel_bed_lab PRIVATE leadline_lab)

# --- #149: Band 3/4 coarse chart vs Band 5 ENC truth --------------------------------
add_executable(crossband_bench tools/crossband_bench.cpp)
target_link_libraries(crossband_bench PRIVATE leadline_lab)

# --- #231: source isobath as a curve vs straight segments (decimation, turns, crossings) ---
add_executable(isobath_curve_probe tools/isobath_curve_probe.cpp tools/surface_smoothness.cpp)
target_link_libraries(isobath_curve_probe PRIVATE leadline_lab)

# --- #198: order-invariant isobath shape-quality measurer ---------------------------
add_executable(iso_quality tools/iso_quality.cpp)
target_link_libraries(iso_quality PRIVATE leadline_lab)
# --- #288: corners of the isobaths of a built surface ---
add_executable(isobath_corners tools/isobath_corners.cpp)
target_link_libraries(isobath_corners PRIVATE leadline_lab)
# --- #232: wrinkle separating tests (DDT flips and forced cavity vertex on frozen sites) ---
add_executable(wrinkle_lab tools/wrinkle_lab.cpp)
target_link_libraries(wrinkle_lab PRIVATE leadline_lab)


# --- #153: insertion scheduler lab (candidate audit + insertion-map rows for plot_insertion_map.py) ---
add_executable(insert_lab tools/insert_lab.cpp)
target_link_libraries(insert_lab PRIVATE leadline_lab)

# --- elastic-kinks lab: patch crop + 2D edge-kink tension eyes -----------------------
add_executable(patch_lab tools/patch_lab.cpp)
target_link_libraries(patch_lab PRIVATE leadline_lab)

# --- #160: interactive tension knobs viewer recompute endpoint -----------------------
add_executable(tension_viewer_recompute tools/tension_viewer_recompute.cpp)
target_link_libraries(tension_viewer_recompute PRIVATE leadline_lab)

# --- lab: normal_gap (127b, are the thinned chart's spline normals wrong, and where?) ---
add_executable(normal_gap tools/normal_gap.cpp)
target_link_libraries(normal_gap PRIVATE leadline_lab)

# --- lab: curvature_gate (123, does sounding-distance predict ct overshoot? gate premise) ---
add_executable(curvature_gate tools/curvature_gate.cpp)
target_link_libraries(curvature_gate PRIVATE leadline_lab)

endif()

# --- #175: versioned compute-service worker (JSON-lines protocol v1) ------------------
# Product service component, not a lab; it stays in the default target set after #163.
add_executable(leadline_service_worker
  src/service/worker_main.cpp
  src/service/service_worker.cpp
)
target_link_libraries(leadline_service_worker PRIVATE leadline_product)

# --- tests ----------------------------------------------------------------
enable_testing()
add_executable(leadline_tests
  tests/test_main.cpp
  tests/geometry_test.cpp
  tests/predicates_test.cpp
  tests/quantizer_test.cpp
  tests/surface_diag_aniso_test.cpp
  tests/profile_test.cpp
  tests/seabed_test.cpp
  tests/contour_test.cpp
  tests/contour_generalize_test.cpp
  tests/sounding_test.cpp
  tests/chart_test.cpp
  tests/depare_contour_test.cpp
  tests/cartographic_chart_test.cpp
  tests/real_ingest_test.cpp
  tests/cdt_test.cpp
  tests/cdt_input_test.cpp
  tests/contour_collapse_test.cpp
  tests/dcel_test.cpp
  tests/stage2_invariants_test.cpp
  tests/wall_depth_test.cpp
  tests/tin_field_test.cpp
  tests/contour_tin_test.cpp
  tests/chart_curve_test.cpp
  tests/source_spacing_test.cpp
  tests/graded_mesh_test.cpp
  tests/line_bend_test.cpp
  tests/shore_strip_test.cpp
  tests/surface_order_test.cpp
  tests/contour_hinge_test.cpp
  tests/contour_morph_test.cpp
  tests/sounding_constraint_test.cpp
  tests/densify_test.cpp
  tests/stage3_bracket_test.cpp
  tests/sample_test.cpp
  tests/coons_test.cpp
  tests/refine_test.cpp
  tests/slope_test.cpp
  tests/flow_direction_test.cpp
  tests/flow_accum_test.cpp
  tests/channel_init_test.cpp
  tests/anisotropy_test.cpp
  tests/aniso_estimator_test.cpp
  tests/clough_tocher_test.cpp
  tests/curved_tin_test.cpp
  tests/surface_comparison_test.cpp
  tests/nielson_test.cpp
  tests/bank_pit_test.cpp
  tests/landform_objects_test.cpp
  tests/landform_scenes_test.cpp
  tests/channel_axes_test.cpp
  tests/chart_forms_test.cpp
  tests/feature_label_test.cpp
  tests/feature_coherence_test.cpp
  tests/merge_tree_test.cpp
  tests/contour_loop_test.cpp
  tests/contour_graph_test.cpp
  tests/contour_correspondence_test.cpp
  tests/segment_index_test.cpp
  tests/contour_slope_line_test.cpp
  tests/thalweg_test.cpp
  tests/carve_test.cpp
  tests/flat_correct_test.cpp
  tests/ddt_test.cpp
  tests/sliver_test.cpp
  tests/error_metrics_test.cpp
  tests/label_components_test.cpp
  tests/geometry_check_test.cpp
  tests/geometry_snapshot_test.cpp
  tests/geometry_inspection_case_test.cpp
  tests/geometry_inspection_export_test.cpp
  tests/geometry_profile_test.cpp
  tests/confidence_test.cpp
  tests/confidence_scenes_test.cpp
  tests/curvature_test.cpp
  tests/corridor_test.cpp
  tests/embayment_test.cpp
  tests/channel_bed_test.cpp
  tests/channel_ways_test.cpp
  tests/expected_thalweg_test.cpp
  tests/bounded_quadratic_test.cpp
  tests/extremum_limiter_test.cpp
  tests/isobath_channels_test.cpp
  tests/water_reach_test.cpp
  tests/ring_topology_test.cpp
  tests/skeleton_test.cpp
  tests/seabed_verif_test.cpp
  tests/log_test.cpp
  tests/hormann_profile_test.cpp
  tests/wall_zdouble_test.cpp
  tests/surface_diag_test.cpp
  tests/section_probe_test.cpp
  tests/vtk_export_test.cpp
  tests/viewer_json_test.cpp
  tests/glb_writer_test.cpp
  tests/glb_fgb_writer_test.cpp
  tests/gallery_export_test.cpp
  tests/probe_test.cpp
  tests/upscale_test.cpp
  tests/upscale_audit_test.cpp
  tests/point_probe_test.cpp
  tests/scoreboard_test.cpp
  tests/strip_bench_test.cpp
  tests/depare_index_test.cpp
  tests/kink_audit_test.cpp
  tests/iso_quality_test.cpp
  tests/strip_refine_test.cpp
  tests/strip_relax_test.cpp
  tests/strip_pipeline_test.cpp
  tests/isobath_invariant_test.cpp
  tests/sounding_spikes_test.cpp
  tests/insert_scheduler_test.cpp
  tests/local_relax_test.cpp
  tests/param_schema_test.cpp
  tests/tension_surface_test.cpp
  tests/product_e2e_test.cpp
  tests/routing_test.cpp
  tests/route_cli_test.cpp
  tests/tide_window_test.cpp
  tests/product_export_test.cpp
  tests/enc_export_test.cpp
  tests/report_cli_test.cpp
  tests/service_worker_test.cpp
  src/service/service_worker.cpp
  src/cli/strip_scene.cpp
  src/cli/display_mesh.cpp
  src/cli/viewer_export.cpp
  src/cli/route.cpp
  src/cli/route_tide.cpp
  src/cli/export_cmd.cpp
  src/cli/enc_export.cpp
  src/cli/report.cpp
)
target_include_directories(leadline_tests PRIVATE tests)
target_compile_definitions(leadline_tests PRIVATE
  LEADLINE_FIXTURES_DIR="${CMAKE_SOURCE_DIR}/tests/fixtures"
  LEADLINE_DATA_DIR="${CMAKE_SOURCE_DIR}/data"
  LEADLINE_TEST_SCRATCH_DIR="${CMAKE_BINARY_DIR}/test_scratch")
target_link_libraries(leadline_tests PRIVATE leadline_lab)
add_test(NAME leadline_tests COMMAND leadline_tests --jobs 0)

if(LEADLINE_PCH)
  foreach(target leadline_product leadline_lab leadline leadline_tests)
    target_precompile_headers(${target} PRIVATE
      <algorithm> <array> <cmath> <cstdint> <cstdio> <fstream> <functional> <limits> <map> <memory>
      <numeric> <optional> <set> <sstream> <string> <tuple> <utility> <vector>)
  endforeach()
endif()

find_program(PYTHON3_EXECUTABLE python3)
if(PYTHON3_EXECUTABLE)
  add_test(NAME s57_slcons_filter COMMAND ${PYTHON3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/tests/s57_slcons_test.py)
endif()

# Parity of JS-profile with C++ golden (106): generate gallery from fixture-chart and verify sampleProfile against
# section-golden. Requires node (CI runs with node, without node — silently skipped, build not broken).
find_program(NODE_EXECUTABLE node)
if(NODE_EXECUTABLE)
  add_test(NAME gallery_profile_parity
    COMMAND bash ${CMAKE_SOURCE_DIR}/tests/gallery_profile_parity.sh
            $<TARGET_FILE:leadline>
            ${CMAKE_SOURCE_DIR}/tools/viewer/profile_parity_test.mjs
            ${CMAKE_SOURCE_DIR}/tests/fixtures/real/enc_us5ny1cm_sub.chart
            ${NODE_EXECUTABLE})
endif()
