# 172 — Stage-4 headline gate and stage closure

- Stage: 4
- Module: GATES / VALIDATE
- Complexity: medium — tools/headline_real.cpp / plot scripts, two real charts + trench_80
- Depends on: #164, #166, #170, #171
- Blocks: #173, #174
- Wave: 4 (start when every "Depends on" ticket is merged)
- Touches: tools/headline_*.cpp, tools/plot_headline*.py, gates/MANIFEST.md (append), src/densify.cpp (default flag, only if #170 promoted), STATUS.md
- Executor: agent + author eyeball verdict
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
Close Stage 4 with the figure BRIEF §6 asks for: naive vs reconstruction vs real seabed (three panels) with confidence visible, on one synthetic-from-DTM chart (trench_80) and two real ENC pairs.

## Why (evidence)
STATUS still lists *product closure: 085 visual probe gate · 083 thalweg* and *validation/story* as open, and the only committed Stage-4 gate is the honest negative `stage4_honest_geomorph_vs_naive.png` from June. Stage 5 is gated on Stage 4's image by the project's own rule.

## Scope
- Panels: source chart, naive P1 isobaths, product surface isobaths (+ confidence hatching), truth isobaths; one cross-section strip under each.
- Numbers in the caption: shape geomean and guard from #170.
- Author verdict recorded in gates/MANIFEST.md.
- If #170 promoted tension: flip the `densify` default here, update STATUS.

## Definition of Done
- [ ] Author eyeballs and accepts; STATUS moves to Stage 5.

## Rules
Work in branch `t/172-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
