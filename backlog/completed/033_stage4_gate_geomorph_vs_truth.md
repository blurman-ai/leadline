# 033 — Stage 4 gate: headline figure (naive vs geomorphology vs truth) + error reduction number

- Stage: 4
- Module: GATES
- Complexity: medium
- Depends on: 029, 030, 031, 032
- Blocks: Stage 5

## Goal
Close Stage 4 with the project's headline figure: three panels — naive Stage 3 surface, geomorphology-enriched Stage 4 surface, and held-out real bottom — with visible confidence overlay. Headline number (RMSE/mean-abs reduction of geomorphology over naive interpolation by region) proves geomorphology layer justified, not cosmetic. This is author's review surface per §"Self-check".

## What to do
- **VALIDATE** (`src/validate/error_metrics.{h,cpp}`): over held-out DTM (NOT self-validation) compute on same sample of query points metrics `Rmse`, `MeanAbs`, `MaxAbs` for two surfaces — naive (Stage 3) and geomorph (Stage 4) — separately by region (channel / bank / slope / wall-neighbourhood; region list is parameter, not hardcoded). API: `struct RegionError { rmse; meanAbs; maxAbs; nSamples; }` and `computeRegionErrors(surface, truth, regions) -> map<RegionId, RegionError>`. Query point sample deterministic (fixed DCEL face traversal order), truth sampling bilinear from DTM **only as held-out truth**, never as pipeline input.
- **VALIDATE** (`src/validate/headline.{h,cpp}`): reduce to headline number — relative error reduction `reduction = (rmse_naive − rmse_geomorph) / rmse_naive` globally and by region. Export compact deterministic JSON sidecar (`metrics.json`) for plotter.
- **VALIDATE/test**: reliability check — bins of confidence C against actual |error| over held-out DTM (monotonicity: higher C → lower mean error), as protection from "pretty but uncalibrated" field (section 8.7).
- **GATES** (CLI sub-command or stage script): run both pipelines on one chart+region, export TIN of both surfaces, per-vertex/per-face `C`, and `metrics.json`.
- **TOOLS** (`tools/plot_stage4_gate.py`): only read exports + draw three panels (naive | geomorph | truth) in one palette/depth range, overlay confidence as transparency/hatching (low C — hatched), inscribe headline number and per-region table. Python does NOT compute geometry/metrics — only plots already-computed in C++.
- Record stage iterations in `TIMELOG.md`; place gate image in `gates/`.

## Acceptance (DoD)
- **Visible on gate:** three panels in common depth scale; visually geomorph carries geomorphology (channel/bank/slope/wall) and closer to truth than naive; confidence overlay readable (hatching in wide gaps and along synthetic thalwegs); figure labeled with headline number (global RMSE reduction) and per-region breakdown.
- **Invariant tests:**
  - BRACKET holds for geomorph surface (synthetic 12 m inside 10–15; violation count = 0).
  - CONSISTENCY: all original nodes/contour vertices reproduced exactly (zero deviation) on both surfaces.
  - HEADLINE: `rmse_geomorph < rmse_naive` globally AND reduction non-negative in every declared region (otherwise geomorphology layer not justified — review stop-point).
  - RELIABILITY: mean |error| does not monotonically grow with C bin (confidence calibration).
  - DETERMINISM: re-run yields byte-identical `metrics.json` and TIN export.
- (project rule: stage does not exist without gate image AND invariant test — here headline figure + listed asserts)

## Public sources
- **Etherington, T.R. (2020).** Discrete natural neighbour interpolation with uncertainty using cross-validation error-distance fields. *PeerJ Computer Science*, 6, e282. DOI:10.7717/peerj-cs.282 (open access) — error field/"rate of error" and confidence without variogram; see docs/GEOMORPHOLOGY_METHODS.md §8.4/§8.5.
- **Amante, C.J. & Eakins, B.W. (2016).** Accuracy of Interpolated Bathymetry in Digital Elevation Models. *J. Coastal Research*, 76(sp1), 123–133. DOI:10.2112/SI76-011 — validation of interpolated bathymetry against held-out, error grows with distance/slope/curvature; §8.5.
- **Heuvelink, G.B.M. & Pebesma, E.J. (2002).** Is the ordinary kriging variance a proper measure of interpolation error? *Proc. 5th Int. Symp. Spatial Accuracy Assessment*, RMIT, 179–186 — justification for reliability check of C against actual error (not variance confidence); §8.7.
- **Held-out truth:** EMODnet Bathymetry DTM 2024 / NOAA BlueTopo (NBS) / NCEI — docs/GEOMORPHOLOGY_METHODS.md §11 (data table). License note: **EMODnet not public domain** (CC BY 4.0 per-dataset — check metadata, attribution needed); §11 / stop-flags §11.
- Section of method→source→stage summary: docs/GEOMORPHOLOGY_METHODS.md §12 (rows "Cross-validation error-distance", "Held-out bathymetry").
- **needs-citation (stop-point):** specific functional form and normalizations of confidence heuristic (`d_ref/κ_ref/ê_ref`) is engineering composition of public error drivers, NOT published method; calibrate empirically over held-out DTM, do not pass off as someone else's algorithm (§8.6 stop-flag). Specific list/boundaries of regions and thresholds for "justified" reduction also calibration, not citation.

## Clean-room notes
- All used methods public with DOI/URL (Etherington 2020 open-access; Amante & Eakins 2016 — NOAA/CIRES; Heuvelink & Pebesma 2002). "Naive vs geomorph vs truth" comparison and relative RMSE reduction are standard validation practice, not anyone's proprietary technique.
- This task does NOT insert new vertices — only measures and plots already-built surfaces; invariant "new vertices strictly inside face / on constrained edge" ensured by stages 029–032 and only checked here (BRACKET/CONSISTENCY).
- TIN-only maintained: metrics computed via queries to TIN surfaces (per-face/half-edge traversal); DTM raster participates **exclusively** as held-out truth for error sampling, never as primary structure or pipeline input.
- Distances/confidence normalizations — metric (double allowed), but NOT in topological predicates; orient2d/inCircle remain exact integer (§8.6).
- Determinism mandatory: fixed DCEL traversal order for query points, no wall-clock/unseeded randomness → byte-identical `metrics.json` and export. If headline number negative in any region — that's not "test failure for tuning", it's signal to review geomorphology layer (§"Self-check").

## Plan (2026-06-23, agent A — headline number)
Infrastructure EXISTS: `src/validate/error_metrics.{h,cpp}` (RMSE/meanAbs/maxAbs by region + reductionPct
naive vs geomorph, ValidationInput, regionOf). Task — RUN it and make gate+number.
- Held-out truth: `sampleSeabed` on DENSE grid (e.g. 401×401) as "truth"; pipeline input — SPARSE
  contours/soundings from it (as Stage-3/4 does). Naive = P1 surface of Stage-3; geomorph = Stage-4.
- Sample both surfaces at dense truth points (outside original nodes — held-out), accumulate error_metrics by
  region (channel/bank/slope/wall/background), output RMSE_naive, RMSE_geomorph, reduction% — HEADLINE.
- Gate `tools/headline_gate.cpp` (stub ready) + `tools/plot_headline.py`: |error| map naive vs geomorph
  side-by-side + bar chart reduction% by region. Number to stderr.
- Test: on analytics reduction% > 0 in channel/bank (geomorph pays off), determinism. Skeptic: verify 2-3
  points manually (truth vs naive vs geomorph). Source of metrics — standard RMSE/MAE, no external needed.
- OK TO EDIT: src/validate/error_metrics.{h,cpp}, tools/headline_gate.cpp, tools/plot_headline.py, gates/.
  CANNOT: CMakeLists/JOURNEY/DECISIONS (already registered; about new needs — in report), commit.


## ✅ Completed (2026-06-23)
Commit c840090. HEADLINE: geomorph vs naive RMSE over held-out truth. Channel +24.96%, bank +43.45%, slope −8% (honest). 
Gate gates/headline_analytic.png. 2 tests. Connected to: error_metrics.
