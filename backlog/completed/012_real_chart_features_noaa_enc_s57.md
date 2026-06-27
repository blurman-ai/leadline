# 012 — Real chart features: ingest NOAA ENC (S-57)

- Stage: 1 (real-data)
- Module: INGEST (+ WALLS)
- Complexity: hard
- Depends on: 003, 008
- Blocks: 013 (M2)

## Goal

Feed **real** chart structure: true DEPARE polygons (with depth ranges), isobaths and
soundings from NOAA ENC (free S-57, US waters), so input looks like a real sparse chart,
not just synthetic (BRIEF §4).

## What to do

- Read S-57 via GDAL OGR (S-57 driver) at ingest boundary: DEPARE, DEPCNT (contours),
  SOUNDG (soundings), if present — coastline/quay line for wall.
- Conversion to internal immutable types on integer grid (module 003); DEPARE range
  attribute preserved (including 10–20 band from BRIEF §0.5).
- Map "hard" quay boundary → wall break-line (topology stub — Stage 2).
- S-57 already quantizes coordinates (COMF/SOMF) — do NOT round originals again.

## Acceptance (DoD)

- DEPARE (with ranges), contours, and soundings read from real ENC.
- All original vertices on integer grid, immutable, reproduced exactly.
- **Commit small S-57 cell clip** to `tests/fixtures/real/` + `SOURCE.md` (cell ID,
  URL, date, sha256; NOAA — public domain) — for offline S-57 read test.
- At least one area with range like 10–20 found and marked.
- GDAL — ingest boundary only, not core.

## Public sources

IHO S-57 ed.3.1 (public spec); NOAA ENC (free). GDAL OGR S-57 driver. BRIEF §3–§4.

## Clean-room notes

Object semantics — from public S-57 catalog. If correct reading of any object is
unclear from public spec — STOP, do not reconstruct from memory.

---

## Result (completed 2026-06-19)
- **Implemented:** `tools/ingest_s57.py` (NOAA ENC S-57 → sparse.chart via pyogrio+shapely), `tools/chartio.py` (common format parser), `tools/render_chart.py` (chart-only render); `render_stage1.py` moved to `chartio` (DRY).
- **How it works:** reads DEPCNT (contours, VALDCO), SOUNDG (soundings, Z), DEPARE (DRVAL1/DRVAL2), SLCONS (quays→walls, CATSLC 4/5/6); lon/lat projection to local metric frame, quantization to integer grid, write our format. Semantics — from public S-57 catalog. GDAL/OGR at ingest boundary only.
- **Verified:** US5NY1CM (New York Harbor) → 368 contours, 3464 soundings, 323 DEPARE, 402 walls; figure `gates/real_enc_chart_us5ny1cm.png` (characteristic quay ridge visible); C++ test `real_enc_s57_chart_reads_and_roundtrips` on committed subset. 25 tests green.
- **Data:** ENC zip in `data/` (gitignored); tiny subset chart + `SOURCE.md` (NOAA public domain) committed.
