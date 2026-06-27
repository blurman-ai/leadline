# 069 — B: product RMSE on real chart vs INDEPENDENT truth

- Type: validation (variant B—full product test with number)
- Stage: 4 (validation on real data)
- Opened: author's critique "results don't test product" (2026-06-22, JOURNEY 33)
- Depends on: 068 (A) or 070 (GDAL)—need real chart as input
- Related: 033/038 (metrics), 063 (tension vs fidelity)

## Why

A/070 give product on real chart + invariants + picture, but NO accuracy number. Honest fidelity requires INDEPENDENT truth—DTM NOT derived from this same chart (else circular check, as in night audit).

## Key difficulty (and why separate task)

Truth independence from chart. In US waters:
- **NOAA NCEI CUDEM** (Continuously Updated DEM, 1/9″≈3 m)—high resolution but partially COMPILED from same surveys → independence incomplete, honestly mark.
- **GEBCO**—global but also partially from charts; coarse (450 m).
- Ideal—independent survey (multibeam) over region of different chart. Find one.

## What to do

1. Real chart (068/070) → densify (product).
2. Independent truth (CUDEM/other) on same bbox, align CRS/grid.
3. Metric—NOT areal RMSE over whole chart, but on point: profile along slopes/channels; error at banks; geo vs naive exactly where densify works. (051 already formulates shape-metric.)
4. Run with tension ON/OFF (063)—confirm conclusion on REAL chart.

## Honest outcome—any result

If densify of real chart beats naive vs independent truth—product thesis confirmed FOR FIRST TIME. If not—honest frontier. Main thing—truth independence and metric on point, not circular.

## Findings → JOURNEY mandatory.

## Plan (2026-06-23, agent 069—headline on REAL chart vs held-out)
Headline on analytic ready (033, commit c840090, headline_gate). OPEN: same on REAL NOAA ENC chart with INDEPENDENT truth. First ASSESS: how headline_gate/error_metrics work, what real data exists (data/enc/*.chart) and is there independent held-out depth source. Implement tools/headline_real.cpp (stub ready, in CMake): take real chart, build naive+geomorph, hold PART of soundings as held-out (cross-validation: exclude N% soundings from input, measure on them), RMSE naive vs geomorph. If no external truth—honestly cross-validate on chart soundings, mark limitation. Skeptic: 2–3 points by hand. Test: determinism + reduction computed. ALLOWED: tools/headline_real.cpp, tools/plot_headline_real.py, src/validate/error_metrics.{h,cpp} (if need to extend ValidationInput), tests/error_metrics_test.cpp, gates/. FORBIDDEN: CMake/JOURNEY/DECISIONS/core(cdt/dcel/predicates/stage4), commit.


## ✅ Completed (2026-06-23)
Commit 619b734. Headline on real NOAA ENC, cross-validation 20% held-out soundings. HONEST NEGATIVE: geomorph doesn't robustly beat naive (US5CA13M −15.8%). Limitation: CV on own soundings not fully independent (external multibeam—070).
