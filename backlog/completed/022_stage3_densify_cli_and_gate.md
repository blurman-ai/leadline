# 022 — densify CLI + .iso + Stage 3 gate

- Stage: 3
- Module: TOOLS / GATES
- Complexity: medium
- Depends on: 020, 021
- Blocks: —

## Goal

Visible Stage 3 gate: **before/after/truth** — sparse input vs naive dense isobaths vs
truth; deliberately show terraces/kinks (motivation for Stage 4).

## What to do

- Command `leadline densify <chart> <out.iso> [interval]`: readChart → cdtInputFromChart →
  delaunayConstrained → resolveWallNodeDepth → buildTinField → `contourLevels` at fine levels
  strictly BETWEEN source levels (default 1 m) → `writeIso`.
- Format `.iso` (like writeTin): `ISO scale ox oy`, then per level `L <level> <n>` and `n` rows
  `ax ay bx by` (double, world via scale/origin). Unstitched segments.
- `tools/render_stage3.py` (plotting-only): panel A — source contours+walls from `.chart`;
  B — dense `.iso` over faded TIN skeleton, walls black (terraces visible, NO small ring at wall);
  C — `contour()` truth `truth.grid` at same levels (smooth reference, gate-only).

## Acceptance (DoD)

- `gates/stage3_naive_isobaths.png` built; B noticeably more angular than C (if B smooth as
  C — bug, not success). Wall has no "bull's eye".
- Densify levels do not overlap source levels (clean before/after contrast).
- **Skeptic pass before showing:** manually 2–3 (face, level), violations=0 by counter, isobaths
  correctly nested between source contours. **Author reviews gate** — Stage 4 does not start.

## Public sources

— (rendering; plotting-only). Method — DECISIONS 2026-06-20.

## Clean-room notes

Truth only for panel C (held-out validation), not pipeline input.

---

## Result (completed 2026-06-20)
- **Implemented:** command `leadline densify <chart> <out.iso> [interval]` + `.iso` writer (main.cpp);
  rendering `tools/render_stage3.py` (triptych + zoom row).
- **How it works:** densify computes levels strictly between source levels (default 1 m), runs full
  Stage 3 path and writes `.iso` (double grid-coords + META scale/origin). Rendering: row 1 —
  before/after/truth (full domain); row 2 — zoom on sparse middle: naive / truth / overlay
  naive(red)+truth(gray), where terraces visible.
- **Gate:** `gates/stage3_naive_isobaths.png` (analytics: 8 levels, 4657 segments). Naive angular
  with terraces, truth smooth; wall has no "bull's eye"; caveat "advisory, NOT navigational".
- **Verified (skeptic):** manual slice case exact; bracket=0; **caught bug** — writeIso silently failed
  without directory (now throw + exit 3). Correctness — invariant test [021].
- **Connected to:** visualizes [020]/[021]; **author reviews gate** — Stage 4 does not start.
- **Diagnostics:** if naive at zoom smooth as truth — too dense input (Stage-1 parameter),
  not Stage 3 bug.
