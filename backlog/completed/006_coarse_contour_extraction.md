# 006 — Extraction of coarse isobaths (sparse-source)

- Stage: 1
- Module: INGEST
- Complexity: medium
- Depends on: 003, 005
- Blocks: 008, 010

## Goal

Extract **sparse** contours from dense truth (e.g., only 10 m and 15 m, drop everything between) —
this is part of sparse INPUT to pipeline (BRIEF §4, sparse-source trick).

## What to do

- Marching squares over truth field at given levels (10 m, 15 m).
- Contour polylines → quantize vertices to integer grid (module 003).
- Serialize contours as immutable originals (immutability flag).

## Acceptance (DoD)

- Exactly specified levels extracted; intermediate levels absent.
- All contour vertices lie on integer grid; marked immutable.
- Deterministic.

## Public sources

Marching squares — classic public algorithm; sparse-source trick — BRIEF §4.

## Clean-room notes

Extraction from truth — standard public technique; "poor chart" result obtained
independently, strictly from public sources.

---

## Result (completed 2026-06-19)
- **Implemented:** src/contour_extract.{h,cpp} — marching squares over `TruthField` at specified levels; `Segment`/`Contour`; `extractLevel`, `extractContours`.
- **How it works:** per cell, count case (4 corners ≥ level), emit segments by `kEdgeTable` (16 cases, saddles fixed); crossings linearly interpolated in world and quantized to integer grid via `Quantizer` → immutable chart vertices (sparse-source, BRIEF §4).
- **Verified:** tests/contour_test.cpp (3 tests: ramp → vertical x=L, level out of range → empty, requested levels). All gates green, clang-tidy clean.
- **Connects to:** input — truth (005); output — contours for chart assembly (008), rendering (009), invariant test (010).
- **Diagnostics:** segments not stitched into polylines (sufficient for gate); stitching — future if CDT constraints needed.
