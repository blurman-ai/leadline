# 244 — Stage 6b: Article asset package, gate regeneration, and TIMELOG/JOURNEY digest

- Stage: 6
- Module: `docs/article/`, `tools/`, `scripts/`, `TIMELOG.md`
- Depends on: #174 (`leadline report`), #242 (Stage-5 gate figure)
- Complexity: quick_win / medium (≤ 1 agent-day)
- Touches: `TIMELOG.md`, `tools/export_article_assets.py` (new), `scripts/regen_gates.sh`, `docs/article/README.md` (new), `docs/article/journey_top10.md` (new), `tests/article_assets_test.py` (new), `CMakeLists.txt`

## Goal

Close Goal 2 of [BRIEF.md §0, §6 Stage 6](../../BRIEF.md) (*the story*): assemble a single, reproducible `docs/article/` package containing all six stage gate figures, the C++-generated metrics table from `leadline report` (#174), a completed `TIMELOG.md` digest, and a concise 1-page summary of the project's top-10 engineering and clean-room research turning points.

*(Absorbs legacy June spec #039 and the documentation half of #174.)*

## Scope

1. **Complete missing hour markers in `TIMELOG.md`.**
   - Fill any remaining `TODO` hour placeholders in `TIMELOG.md` using `git log` commit timestamps (explicitly tagged `(estimated from git timestamps)` so historical honesty is preserved).
2. **One-page `docs/article/journey_top10.md`.**
   - Distil `docs/JOURNEY.md` and `DECISIONS.md` into the 10 most instructive moments (exact integer predicates vs float failures, one-to-one S-57 ingest #133, why RMSE at sparse soundings was blind to shape #154, promotion of `tension` on blind hold-out #170/#172, confidence catching spline overshoot #208, retracting DRGARE leakage #233 → terrain-only channel axes #238, and Stage-5 advisory routing #173/#242). Keep the anchor advisory claim from `BRIEF.md §0.5` verbatim.
3. **Wire Stage 5 & Stage 6 into `scripts/regen_gates.sh` + `tools/export_article_assets.py`.**
   - Update `scripts/regen_gates.sh` so Stage 5 (`leadline route` + `plot_routing.py`) and Stage 6 (`leadline report`) regenerate alongside Stages 1–4.
   - `tools/export_article_assets.py` (pure formatting/copying, zero geometry or metric recalculation in Python):
     - verifies presence of Stage 1–5 gate images and copies/links them into `docs/article/figures/`;
     - copies `metrics.md` / `metrics.csv` from `#174` verbatim into `docs/article/`;
     - parses `TIMELOG.md` into a deterministic per-stage summary table `docs/article/timelog_digest.md`;
     - fails loudly if any required input artifact is missing (never invents placeholder numbers).
   - `docs/article/README.md`: manifest mapping each figure and table to the exact command and invariant test that backs it, headed by the advisory-only disclaimer.
4. **Automated test (`tests/article_assets_test.py` in `ctest`).**
   - Runs `export_article_assets.py` against a fixture report directory, asserts all expected files and disclaimers exist, numbers match `metrics.csv` byte-for-byte, and a second run is byte-identical.

## Definition of Done

- [ ] Zero `TODO` hour placeholders remain in `TIMELOG.md`.
- [ ] `docs/article/` (`README.md`, `journey_top10.md`, `timelog_digest.md`, `metrics.md`) builds deterministically via `tools/export_article_assets.py` and `scripts/regen_gates.sh`.
- [ ] `article_assets_test` passes in `ctest`; `scripts/doc_staleness.sh --strict` passes.
