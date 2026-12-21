# 038 — Quantitative validation vs held-out truth: per-region metrics and headline error-reduction

> **Closed 2026-12-21 as merged into #174 (`leadline report` C++ validation & benchmark CLI on the #161 surface registry).**

- Stage: 6
- Module: VALIDATE
- Complexity: medium — held-out-truth metrics/report generation against the #161 surface registry; re-estimated 2026-12-08, execution folded into #174
- Depends on: 033 (Stage-4 geomorphology layer) + Stage 3 (naive base, 020–022)
- Blocks: 039

## Goal
Turn "looks better by eye" into number. Compute via held-out bathymetry-truth RMSE / mean-abs / max error of synthetic surface per-region (channel / bank / slope / wall/flat), and project's headline number — error-reduction of geomorphology layer (Stage 4) over naive interpolation (Stage 3). Without this number can't claim geomorphology layer "earns its keep" (BRIEF §7, "Naive-vs-geomorph delta").

## What to do
- Module `src/validate/validate.{h,cpp}` — sole responsibility: compare TIN-surface with held-out DTM-truth and aggregate metrics. Logic in C++; truth raster read ONLY as control truth, NOT as pipeline input (BRIEF §1, §4).
- Truth sampling: for each cell/node of held-out DTM (x, y, z_true) find TIN face (point-location via DCEL) and take `z_synth` via existing interpolation on face (module `interpolate`, barycentric/Coons from Stage 3). Don't recreate interpolation — reuse. Points outside TIN convex hull and points on degenerate wall-faces (zero-plan-area) — separate branch: exclude from per-cell metrics, count separately (for wall, metric — vertical along break-line, not plane-triangle).
- Structures (passive carriers): `struct ErrorStats { double rmse; double meanAbs; double maxAbs; std::size_t n; };` and `struct RegionReport { std::string region; ErrorStats naive; ErrorStats geomorph; double reductionPct; };`. Regional mask (channel/bank/slope/flat/wall) comes ready from fixture/grid tags — `validate` doesn't compute it (not its responsibility).
- API: `[[nodiscard]] ErrorStats computeStats(span<const double> synth, span<const double> truth)` (on already-matched pairs) and `[[nodiscard]] std::vector<RegionReport> compareByRegion(const TruthSamples&, const SurfaceNaive&, const SurfaceGeomorph&, const RegionMask&)`. `reductionPct = (naive.rmse − geomorph.rmse) / naive.rmse * 100`.
- Export metrics table: `validate` writes deterministic CSV/JSON (`gates/stage6_metrics.csv`) — fixed region and column order, fixed number formatting (e.g., `%.4f`), no wall-clock and no hash-order dependency. This is input for plotter.
- Plotter `tools/plot_metrics.py` (Python — ONLY rendering, no geometry and no error computation): reads CSV and draws table/bar-chart "naive vs geomorph RMSE per region" + highlighted headline-number. No computation in Python.
- If truth-cell interval/anchoring or face-matching method not precisely defined in Stage 4 — mark sub-split: (038a) per-region mask+matching, (038b) aggregation+export, (038c) plotter. One commit — one responsibility, commit limits small.

## Acceptance (DoD)
- **Contribution to Stage-6 gate:** metrics table (RMSE/mean-abs/max per-region for naive and geomorph) + bar-chart with clearly highlighted headline error-reduction. Picture shows geomorph-RMSE lower than naive-RMSE in channel/slope (where layer should help), and final %-number visible. This is the article's headline number.
- **Invariant-test** (`tests/validate_test.cpp`, harness `LL_TEST`):
  1. *Metric correctness on known-input:* on synthetic array pair with pre-computed RMSE/mean-abs/max — `computeStats` gives exact expected values (not just "code ran").
  2. *Determinism:* two runs on same fixture → byte-identical exported CSV (one input → byte-identical output, BRIEF/AGENTS.md).
  3. *Consistency-sanity:* at nodes matching original soundings/contour vertices, error strictly 0 (surface reproduces originals — intersection with hard-invariant §7).
  4. *Direction of benefit:* on fixture with known "terraced" naive and smoother geomorph-surface `reductionPct > 0` in channel/slope (sign test, not specific number).
- (Project rule: stage doesn't exist without gate-picture AND invariant-test.)

## Public sources
- **BRIEF.md §7** "How to verify" — metric definitions (RMSE / mean-abs / max, overall and per-region: channel/bank/slope/flat) and "Naive-vs-geomorph delta" as headline number. Authoritative task statement for project validation.
- **Held-out truth (data):** `docs/GEOMORPHOLOGY_METHODS.md` §11.1 — EMODnet DTM 2024 (~1/16 deg; license per-dataset, check metadata; emodnet.ec.europa.eu/en/bathymetry), GEBCO_2024 (public domain; DOI:10.5285/1c44ce99-0a0d-5f4f-e063-7086abc0ea0f), NOAA BlueTopo (per-node vertical uncertainty in RAT — natural public source for confidence; nauticalcharts.noaa.gov/data/bluetopo.html). All marked `verified`.
- RMSE / mean-absolute-error / max-error — standard accepted statistics; separate citation not needed (general engineering knowledge, not proprietary-method). If article needs canonical reference on RMSE vs MAE distinction (e.g., Willmott & Matsuura 2005) — `needs-citation` (no verified record in docs, don't make up).

## Clean-room notes
- Method public and general engineering: comparing reconstruction with held-out ground truth and aggregate error statistics — standard engineering practice.
- TIN-only held: truth raster used EXCLUSIVELY as held-out control (BRIEF §1/§4), not as input and not as pipeline primary structure. `validate` does NOT build and does NOT resample grid for pipeline.
- No new vertices introduced at all: validation only reads existing TIN-surface via already-existing interpolation on faces; original nodes untouched (consistency-test checks this — error 0 in originals).
- Exact predicates: point-location of truth-samples by TIN faces uses existing exact orient2d (module `predicates`/`dcel`), no float-predicates and no epsilon-tuning.
