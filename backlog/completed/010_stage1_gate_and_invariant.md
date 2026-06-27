# 010 — Stage 1 gate + "originals preserved" invariant (FIRST VISIBLE MILESTONE)

- Stage: 1 (gate)
- Module: GATES (+ TESTS, VALIDATE)
- Complexity: medium
- Depends on: 006, 007, 008, 009
- Blocks: Stage 2 start

## Goal

Assemble Stage 1 gate image and close the stage per CLAUDE.md rules: visible + verified.
This is the **first visible milestone of the project** — author visually confirms "looks like a plausible
poor chart".

## What to do

- Run Stage 1 pipeline end-to-end: analytic seabed → sparse contours + soundings +
  DEPARE + wall → render.
- Save `gates/stage1_sparse_over_truth.png`.
- Invariant test: every original sounding and every contour vertex reproduced
  **exactly** (zero deviation), lie on integer grid, marked immutable.
- Record in TIMELOG.md (time + iterations). Move task to `completed/` with DoD sections.

## Acceptance (DoD)

- `gates/stage1_sparse_over_truth.png` exists; contours, soundings, 10–20 area,
  and wall visible over truth hillshade.
- Invariant test green: 0 deviations on originals.
- TIMELOG entry present. **Before showing to author — pass §"Self-check conclusions"** (CLAUDE.md):
  is the image plausible, what would look the same with broken logic.

## Public sources

— (integration); invariants — BRIEF §7.

## Clean-room notes

Gate — own result from public techniques; evaluation "by result, not method".

---

## Result (completed 2026-06-19) — M1 ACHIEVED
- **Implemented:** gate `gates/stage1_sparse_over_truth.png` (end-to-end `leadline stage1` → `render_stage1.py`); invariant tests in chart_test.
- **How it works:** `stage1` writes truth.grid + sparse.chart; render places truth hillshade with overlay — isobaths, DEPARE 10–20, soundings, wall.
- **Verified:** `chart_roundtrip_preserves_originals_exactly` (originals — positions and depths — exact, zero deviation) + `chart_vertices_within_grid_bounds` (all within `kGridMax`). 23 tests green, all gates green. Eyeball: channel/bank/slope/wall readable under plausible poor chart.
- **This is the first visible milestone of the project.** Next — M2 on real public data (011–013).
