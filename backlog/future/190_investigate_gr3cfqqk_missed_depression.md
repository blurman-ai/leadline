# 190 — Investigate why canonical misses the GR3CFQQK truth depression

- Stage: 4
- Module: INTERPOLATE / VALIDATE
- Complexity: medium — forensic geometry/evidence investigation, possible small regression fix
- Depends on: #171, #172 evidence package
- Blocks: #172 author verdict, #173, #174
- Wave: immediate forensic investigation
- Touches: backlog/glm/stage4_gr3_depression/ (new evidence), tests/, src/interpolate/, src/validate/, tools/headline_stage4.cpp, tools/plot_headline_stage4.py
- Executor: agent diagnosis; author reviews the conclusion
- Filed: 2026-12-08 (author skepticism at the Stage-4 headline gate)

## Goal
Find the exact mechanistic reason the product/canonical surface does not descend into the independent-truth depression visible on the second-row GR3CFQQK cross-section of `gates/stage4_headline.png` at roughly 3.7–4.7 km along the profile. The author suspects an implementation defect: the reconstruction should plausibly smooth/deepen into that depression rather than remain on a flat shelf.

## Why (evidence)
In the Stage-4 headline profile the green truth line forms a distinct depression while the blue product line stays nearly flat and close to naive. The blue confidence shading is not a depth correction. The visible mismatch is large enough that the author rejected the current Stage-4 evidence as unexplained. Stage 4 must not be closed or counted while this behavior is unexplained.

## Scope
- Reproduce the exact location: identify the profile coordinates, nearby source contours/soundings/walls/DEPARE constraints, truth-chart samples, product/naive heights, inserted vertices, and contour brackets around the depression.
- Determine whether the cause is:
  1. an implementation bug;
  2. a missing/weak mechanism in the current canonical algorithm;
  3. a truth alignment/crop/exporter/plot artifact;
  4. a deliberate bracket/chart-preservation constraint.
- If it is a small implementation bug, fix it and add a regression test. If it is algorithmic, do not force a patch: document the precise failed precondition and the smallest credible mechanism needed.
- Produce a focused local figure/numbers for this location, not another broad headline render.
- Do not close or otherwise change the status of #172. Do not treat confidence visualization as depth evidence.
- Python is plotting/analysis only; no pipeline geometry in Python. Product geometry remains TIN-only with exact predicates.

## Definition of Done
- [ ] Exact coordinates and input evidence for the depression are identified and archived under `backlog/glm/stage4_gr3_depression/`.
- [ ] The verdict is explicitly one of `implementation_bug`, `algorithm_limitation`, `data_or_plot_artifact`, or `deliberate_constraint`, with enough evidence for the author to inspect it.
- [ ] If `implementation_bug`: a minimal fix and regression test are included, with Debug `ctest` green.
- [ ] If not a bug: the missing mechanism/precondition is named precisely enough to file a focused follow-up ticket without further forensic work.
- [ ] #172 remains open and Stage 4 remains uncounted pending the author's review of this investigation.

## Rules
Work in branch `t/190-*` (own worktree). Stay inside **Touches**; if you must edit another file, report it as a deviation. Do not merge anything, do not create a PR, do not push master. Commit and push only your own `t/190-*` branch. Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

## Superseded 2026-12-08

The author stopped the forensic investigation: the architectural drift is already clear enough that further
root-cause archaeology is not the next product action. The corrective work is #191 — rebuild the Stage-4
surface around derivative-aware spline/slope height evidence. This file remains useful background if the
exact GR3CFQQK mechanism needs later forensic detail.
