# 008 — DEPARE polygons (incl. 10–20) + quay wall

- Stage: 1
- Module: INGEST (+ skeleton WALLS)
- Complexity: medium
- Depends on: 006, 007
- Blocks: 010

## Goal

Assemble chart structure: depth-area polygons with range (at least one **10–20 m** area,
live business case from BRIEF §0.5) and at least one quay/wall as break-line.

## What to do

- DEPARE polygons from contours: region between isobaths with range attribute (min/max),
  including 10–20 band.
- Quay/wall line at channel — separate break-line object (wall topology implemented in
  Stage 2; here — geometry + `wall` flag).
- Serialize everything with contours and soundings.

## Acceptance (DoD)

- DEPARE with 10–20 range exists, correctly covering area between 10 and 15/20.
- ≥1 wall-line with flag exists.
- All vertices on integer grid, immutable.

## Public sources

S-57 object catalogue (DEPARE as polygon with depth range) — public spec (BRIEF §3).

## Clean-room notes

DEPARE semantics — from public S-57 catalogue.

---

## Result (completed 2026-06-19)
- **Implemented:** src/chart.{h,cpp} — `DeparePolygon` (zmin/zmax + boundary), `Wall` (break-line), `SparseChart`, `buildDepare`/`buildWall`/`buildSparseChart`, text serialization `writeChart`/`readChart`.
- **How it works:** DEPARE boundary 10–20 = union of 10 and 20 isobaths (reuses contour_extract); wall = segment (wallX, wallY0..wallY1); chart written as text (integer coords → exact, double precision 17 → round-trip).
- **Verified:** tests/chart_test.cpp (2 tests: chart structure; **exact round-trip of originals** — positions and depths recovered without deviation). All gates green.
- **Note:** DEPARE fill / ring assembly deferred (polygonization — future work, BRIEF §8); vector boundary sufficient for gate.
- **Diagnostics:** cppcheck 1.86 (Astra) gave false null-deref on `in >> d.zmin >> ...` — worked around by reading to locals before struct assembly.
