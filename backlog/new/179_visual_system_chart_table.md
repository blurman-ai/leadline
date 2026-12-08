# 179 — Visual system: light chart-table theme, perceptual depth ramp, multidirectional relief, S-52-like shades

- Stage: web
- Module: VIEWER / DOCS
- Complexity: medium — new tokens + shaders; depthColor() in viewer.js (HSL ramp) to be replaced
- Depends on: —
- Blocks: #178
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: web/tokens/ (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
A production-grade look: light paper-like canvas, perceptually uniform depth ramp, soft multidirectional relief shading, chart-convention typography for soundings and contour labels, confidence hatching, and an optional ECDIS-like 4-shade mode driven by draft/safety contour.

## Why (evidence)
The current viewer uses a dark `#11151c` background and an HSL ramp (`setHSL(0.58 − 0.45(1−t), …)`) which is not perceptually uniform (Thyng et al. 2016, *Oceanography* 29(3)). Mariners read depth by S-52 shades (shallow dark blue → light blue → grey → white, safety contour emphasised). Multidirectional hillshade reduces over-exposed and black areas (Esri, Imhof-inspired).

## Scope
- Lives in `web/tokens/` (its own package, consumed by #178): design tokens (light + dark-for-projector); colour ramp from a public perceptually uniform map (cmocean `deep`, MIT).
- Relief: multidirectional shading in the fragment shader from TIN normals (display only, no grid).
- Typography: italic numerals for soundings, inline contour labels along paths, tabular figures in panels.
- Confidence hatching is built against a mock `_CONFIDENCE` attribute; real data arrives with #171.
- S-52-like mode: shallow/safety/deep contour inputs; safety contour drawn bold; tie to #173 draft.

## Definition of Done
- [ ] Before/after screenshots on the three presets; author picks; tokens documented in docs/VISUAL_SYSTEM.md.

## Rules
Work in branch `t/179-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
