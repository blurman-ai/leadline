# 013 — M2: Stage 1 gate on REAL public data

- Stage: 1 (real-data gate)
- Module: GATES (+ VALIDATE, TESTS)
- Complexity: medium
- Depends on: 010 (M1), 011, 012
- Blocks: Stage 2 start on real data

## Goal

Repeat Stage 1 gate on **real** public input: sparse chart (from EMODnet DTM and/or NOAA
ENC) over hillshade of real bathymetry. This is the second visible goal — first project
result on real seabed data, not synthetic.

## What to do

- Run Stage 1 on real source: 011 (EMODnet truth) + 012 (real DEPARE/contours/soundings)
  → render (009).
- Save `gates/stage1_real_sparse_over_truth.png`.
- Invariant test on real data: originals (soundings, contour vertices) reproduced exactly,
  on integer grid, immutable.
- Record in TIMELOG (time + iterations). Move to `completed/` with DoD sections.

## Acceptance (DoD)

- `gates/stage1_real_sparse_over_truth.png` exists; real contours, soundings, area with
  range ~10–20, and (if present) wall visible over real bathymetry hillshade.
- Invariant test green on real data (0 deviation on originals).
- Before showing author — "Self-verification" (CLAUDE.md): not a projection/unit artifact?
  Is topography plausible? What would look the same with broken S-57/DTM read?
- If data downloads only on author's machine — gate builds there; repo has instructions + code.

## Public sources

EMODnet/GEBCO, NOAA ENC, S-57 — BRIEF §4. Invariants — BRIEF §7.

## Clean-room notes

Public data only; judgment by result, not by method.

---

## Result (completed 2026-06-19) — M2 ACHIEVED
- **Implemented:** gate on real data `gates/stage1_real_sparse_over_truth.png` (EMODnet, Norwegian Trench): `ingest_dtm.py` → `leadline stage1-grid` → `render_stage1.py`.
- **How it works:** real DTM (83–305 m) → converter → SAME C++ pipeline (contours/soundings/DEPARE), levels/DEPARE chosen by real range; render puts extracted sparse input over real bathymetry hillshade.
- **Verified:** invariant `real_emodnet_grid_runs_pipeline_and_roundtrips` (round-trip originals exact on real field) + `real_enc_s57_chart_reads_and_roundtrips` (012). 25 tests green. Eyeball: trench and slope visible under extracted isobaths.
- **Second visible goal achieved:** project works on real public bathymetry and real ENC objects with same code as synthetic.
