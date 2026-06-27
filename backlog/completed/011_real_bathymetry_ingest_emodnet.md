# 011 — Real bathymetry: ingest EMODnet / GEBCO DTM

- Stage: 1 (real-data)
- Module: INGEST
- Complexity: medium
- Depends on: 003, 006, 007
- Blocks: 013 (M2)

## Goal

Feed the pipeline a **real public** dense DTM (EMODnet Bathymetry; global fallback —
GEBCO) as a truth source so the sparse-source trick (006/007/008) works not just on
analytics but on real seabed topography. This is not training — it's real input +
held-out truth for validation (BRIEF §4).

## What to do

- Read real DTM tile (GeoTIFF/NetCDF) at the **ingest boundary** via GDAL (permissive —
  record solution in DECISIONS.md, dependency in THIRD_PARTY.md). GDAL — ingest only,
  geometric core remains free of it.
- Conversion to internal types: dense depth field → held-out truth; coordinates to
  integer grid (module 003).
- Reuse the same 006/007/008 with source = real (not analytic): extract rough isobaths,
  sample soundings, DEPARE.
- Choose tile with pronounced topography (channel/bank/slope), path under `data/` (gitignored).
- If download domain is blocked in build-env — task executes on author's machine; commit
  only ingest code and download instructions to repo, not the data itself.

## Acceptance (DoD)

- Real DTM tile reads and converts to internal truth without loss of originals.
- Pipeline 006–009 runs on real source and yields sparse input.
- **Commit tiny GeoTIFF clip** to `tests/fixtures/real/` + `SOURCE.md` (URL, bbox,
  date, sha256, EMODnet attribution) — for offline ingest test. Bulk tile → `data/` (gitignored).
- Source, data license, and download command documented (DECISIONS/THIRD_PARTY).
- GDAL does not leak into geometric core (ingest boundary only).

## Public sources

EMODnet Bathymetry (free DTM, Europe); GEBCO (global grid). BRIEF §4. GDAL/OGR — permissive (MIT/X11).

## Clean-room notes

Public datasets only (BRIEF §0, §4).

---

## Result (completed 2026-06-19)
- **Implemented:** `tools/ingest_dtm.py` (GeoTIFF → truth.grid via rasterio, ingest boundary), `TruthField::readText` (C++ reads grid), command `leadline stage1-grid <in.grid> <out.chart>` with `deriveOptions` (round levels/DEPARE by depth range), refactored `buildSparseChart` (source-agnostic, caller adds wall), generalized render (isobath color by level, adaptive hillshade).
- **How it works:** real EMODnet tile (Norwegian Trench, 432×336, 82–305 m) → converter → C++ pipeline (contours/soundings/DEPARE) — same modules 006–008 as for synthetic.
- **Verified:** tests/real_ingest_test.cpp on committed fixture `tests/fixtures/real/trench_80.grid` (144–286 m): pipeline yields isobaths, round-trip originals exact. 24 tests green, all gates green.
- **Data:** bulk tile in `data/` (gitignored); tiny fixture 80×80 + `SOURCE.md` (EMODnet attribution) committed.
- **Decisions:** rasterio at ingest boundary (DECISIONS/THIRD_PARTY); GDAL does not leak into core.
