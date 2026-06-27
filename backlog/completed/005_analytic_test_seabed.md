# 005 — Analytic test seabed (ground truth)

- Stage: 1
- Module: INGEST
- Complexity: medium
- Depends on: 002, 003
- Blocks: 006, 007, 008, 009, 010

## Goal

Provide offline-reproducible "truth" with pronounced relief — **channel + bank + slope +
quay wall** — as a dense depth field. This is held-out ground truth (BRIEF §1, §4),
NOT pipeline input.

## What to do

- Analytic function z = f(x, y): gentle slope + incised channel (thalweg) +
  bank rise + one vertical wall (z discontinuity) at "quay".
- Sample on dense regular grid — **as truth only** (for hillshade and validation).
- Export truth to simple format for rendering (e.g., binary/`.npy`-like or
  CSV), path under `data/` (gitignored).

## Acceptance (DoD)

- Field is deterministic: same parameters → byte-identical export (CLAUDE.md, determinism).
- All four relief forms visible (verified on Stage 1 gate).
- Documented that grid is truth, not fed as pipeline input.

## Public sources

— (synthetic data; "dense DTM → coarse vector" technique described in BRIEF §4).

## Clean-room notes

Pure analytic seabed — no external data.

---

## Result (completed 2026-06-19)
- **Implemented:** src/seabed.{h,cpp} (analytic seabed: slope + channel + bank + wall), src/truth_field.{h,cpp} (`TruthField`, `GridSpec`, text export), command `leadline gen-seabed <out>`.
- **How it works:** `seabedDepth(x,y)` = slope along y + Gaussian channel along curved axis (deeper) + Gaussian bank (shallower) + step-wall on y range; `sampleSeabed(params, GridSpec)` → dense truth; `writeText` → text grid for rendering and contouring.
- **Verified:** tests/seabed_test.cpp (5 tests: determinism, channel deeper than flank, bank shallower, wall-discontinuity ≈ wallStep, field = function); `gen-seabed` 201×201 → depths 1.78–32.0 m; all gates green.
- **Connects to:** truth feeds 006 (contours), 007 (soundings), 009 (hillshade). This is held-out ground truth (BRIEF §1, §4), NOT pipeline input.
- **Diagnostics:** large file → `data/` (gitignored); render/contouring read from there.
