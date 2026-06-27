# 009 — Render tool: hillshade of truth + input overlay

- Stage: 1
- Module: TOOLS
- Complexity: medium
- Depends on: 005, 008
- Blocks: 010

## Goal

Provide gate visualization tool: hillshade of hidden truth + overlaid sparse input
(contours + soundings + DEPARE + wall). Python, **graphics only** (CLAUDE.md: logic in C++).

## What to do

- Script in `tools/`: reads truth export (module 005) and serialized input (006–008),
  computes nothing geometric — graphics only.
- Hillshade from truth field; overlay — contours, sounding points, DEPARE fill/boundary,
  highlighted wall-line.
- Output PNG to `gates/`.

## Acceptance (DoD)

- Running from clean export produces PNG without manual editing.
- Script contains no geometric logic (slope/contour/quantize) — I/O + rendering only.
- Parameters deterministic.

## Public sources

Hillshade — standard terrain visualization (public).

## Clean-room notes

Script only renders exported data.

---

## Result (completed 2026-06-19)
- **Implemented:** tools/render_stage1.py (Python, graphics ONLY), command `leadline stage1 <outdir>` (writes truth.grid + sparse.chart), self-describing chart (`META scale origin`), accessors `Quantizer::originX/Y`.
- **How it works:** render reads truth + chart, draws hillshade (matplotlib `LightSource`) with overlay — isobaths (by level), DEPARE 10–20 (red dashed), soundings with numbers, wall; grid→world via `META`. No geometry in Python.
- **Verified:** PNG generated from clean export with one command; eyeball check — reads as poor chart over truth (channel/bank/slope/wall visible, soundings plausible). All C++ gates green.
- **Connects to:** input — `stage1` export (005+008); output — Stage 1 gate (010).
