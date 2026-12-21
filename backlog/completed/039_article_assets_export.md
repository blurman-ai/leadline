# 039 — Export article-ready assets: gates, metrics, stage log

> **Closed 2026-12-21 as merged into #244 (Stage-6 article asset package, gate regeneration, and TIMELOG digest).**

- Stage: 6
- Module: DOCS
- Complexity: quick_win — packaging existing gates/metrics/time log once #038/#174 outputs exist; re-estimated 2026-12-08, execution folded into #174
- Depends on: 038
- Blocks: —

## Goal
Gather in one reproducible set all article artifacts: gate-pictures of all six stages, summary validation metrics table and per-stage time/iteration log (TIMELOG — body of article). Set emphasizes honest framing: this is advisory-reconstruction, not navigational depth, and uncertainty shown visually.

## What to do
- Add `tools/export_article_assets.py` (Python — reading and composing only, no geometry/math, per project rule). Script:
  - copies/symlinks canonical set of gates from `gates/` to `docs/article/figures/` under stable names (`stage1.png … stage6.png`, plus confidence-overlay of stage 4/8 and naive-vs-geomorph comparison of stage 4);
  - reads exported VALIDATE-metrics table (CSV/JSON written by C++ from task 038 — RMSE / mean-abs / max per-regions + headline-number "error-reduction Stage-4 geomorphology over Stage-3 naive") and renders to `docs/article/metrics_table.md` (Markdown-table) without number recalculation;
  - extracts per-stage records from `TIMELOG.md` (time/iterations/conclusions) into `docs/article/timelog_digest.md`.
- Source of truth for metrics — C++/VALIDATE artifact (deterministic export from 038); Python computes nothing, only formats. If metric fields absent — script fails with explicit error, not placeholder substitution.
- Add `docs/article/README.md` — manifest of set: what file, from which stage/task, which gate and which invariant-test confirms it; header — disclaimer (advisory-only, not nav-depth, confidence shown).
- Register build target for set (`scripts/` or CMake custom target `article_assets`), so one call reproduces whole `docs/article/` from current `gates/` + metrics exports.
- Determinism: stable file/row order (sort by stage name), no wall-clock in output files.
- Volume within commit limit (one script + manifest). If metrics-table render from 038 needs its own C++-side export format — that's separate sub-task in VALIDATE, don't expand here.

## Acceptance (DoD)
- Visible: directory `docs/article/` with six stage gate-pictures + confidence-overlay + naive-vs-geomorph, `metrics_table.md` with headline error-reduction number, `timelog_digest.md` and `README.md` with advisory-disclaimer. This is final "showroom" contribution to Stage-6 gate (article), itself assembled from previously accepted gates.
- Invariant-test (`tests/export_assets_test.*` or smoke in CI): after exporter run (a) each expected filename present in `docs/article/figures/`; (b) `metrics_table.md` contains all region rows and headline-field, numbers byte-identical to 038 input artifact (no recalculation in Python); (c) re-run gives byte-identical output (determinism). Absence of any source → explicit error, not silent placeholder.
- Project rule: stage doesn't exist without gate-picture AND invariant-test — here gate = assembled set, test = completeness/determinism/metric-transfer correctness check.

## Public sources
- Honest/advisory framing and mandatory uncertainty display — internal project canon: `BRIEF.md §0.5`, `AGENTS.md` (constraint §5), `docs/GEOMORPHOLOGY_METHODS.md §1.4 (Advisory-framing)` and §8 (confidence field). This is composition-documentation task — no external scientific source needed for export itself.
- Context of confidence-number origin (for disclaimer/manifest text), all from docs §8 / §12: Calder & Mayer (2003), CUBE — per-cell vertical uncertainty, domain-language, DOI:10.1029/2002GC000486; Etherington (2020), cross-validation error-distance, *PeerJ Computer Science*; NOAA BlueTopo (NBS) per-node vertical uncertainty (RAT) as public analog of confidence field — nauticalcharts.noaa.gov/data/bluetopo.html. These citations — for picture/manifest caption, not new method.
- No visualization method/new algorithm introduced → separate needs-citation not needed.

## Clean-room notes
- Pure composition of already-accepted artifacts: no geometry, no predicates, no geomorphology computed here. TIN-only not affected — no new vertices created, graph untouched.
- Python remains in role "read and draw/compose": all metric math already computed in C++/VALIDATE (038); exporter obliged to transfer numbers unchanged (byte-identity test guards it).
- Stop-point: if for article want to copy someone else's showroom (composition/figure-set from non-public source) — STOP, out of clean-room; composition dictated only by our §6-stages and accepted gates.
