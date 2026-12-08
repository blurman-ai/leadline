# 171 — Confidence travels with every depth-bearing output (BRIEF §0.5)

- Stage: 4
- Module: GEOMORPH / EXPORT / CONTOUR
- Complexity: medium — geomorph/confidence.{h,cpp}, densify .iso writer, export/probe_json, viewer surface material
- Depends on: #162
- Blocks: #172, #173, #180
- Wave: 3 (start when every "Depends on" ticket is merged)
- Touches: src/geomorph/confidence.*, src/densify.cpp (.iso v2 body), src/export/probe_json.cpp, tools/viewer/viewer.js (material)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
The product's own outputs carry confidence: per-vertex confidence on the exported surface, per-segment confidence on synthetic isobaths, and a visible encoding (transparency/hatching) wherever depth is drawn.

## Why (evidence)
BRIEF §0.5 makes uncertainty a built-in property of every depth-bearing output. Today confidence exists as a grid written by the `stage4` demo command (`confidence.grid`) and as viewer layers on the analytic scene; `leadline densify`'s `.iso` has no confidence at all, so the shipped artifact asserts depths with no trust measure.

## Scope
- Confidence evaluated on the product TIN (not a grid) for whichever surface #161 builds.
- `.iso` v2: per-segment mean/min confidence column; reader stays backward-compatible.
- Scene export: per-vertex `confidence` attribute; viewer encodes it (opacity + hatching below a threshold).
- Document the confidence model in GLOSSARY (inputs: distance to constraint, strip width, morphology ambiguity).

## Definition of Done
- [ ] Test: confidence is 1 at original vertices, monotone non-increasing with distance in a synthetic strip.
- [ ] Gate image: same chart with and without confidence encoding.

## Rules
Work in branch `t/171-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
