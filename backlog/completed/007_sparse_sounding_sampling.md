# 007 — Sparse sounding sampling

- Stage: 1
- Module: INGEST
- Complexity: quick_win
- Depends on: 003, 005
- Blocks: 008, 010

## Goal

Collect a few sparse depth soundings from truth — second part of
sparse input (BRIEF §4).

## What to do

- Deterministic sample of N points (regular grid/stratified, no RNG, or
  with fixed seed per index).
- z value from truth, coordinates quantized to integer grid, marked immutable.
- Serialize soundings.

## Acceptance (DoD)

- Soundings on integer grid, immutable, reproduced exactly.
- Density "like poor chart" (visible on Stage 1 gate).
- Deterministic (no `Math.random`/wall-clock).

## Public sources

— (standard sampling).

## Clean-room notes

Sounding points — synthetic, not from real data.

---

## Result (completed 2026-06-19)
- **Implemented:** src/sounding_sample.{h,cpp} — `Sounding` (pos on grid + depth), `sampleSoundings(field, step, quant)`.
- **How it works:** regular subgrid every `step`-th truth node → position quantized to integer grid, depth taken from truth; deterministic (no RNG).
- **Verified:** tests/sounding_test.cpp (3 tests: subgrid count 5×5=25, depth=truth and pos=(0,0) at first, determinism). All gates green.
- **Connects to:** input — truth (005); output — soundings to chart (008), overlay (009), invariant (010).
