# 191 — Restore derivative-aware height evidence as the canonical insertion contract

- Stage: 4
- Module: INTERPOLATE / VALIDATE
- Complexity: hard — scheduler/audit contract, height-source design, regression evidence, corpus gate
- Depends on: #190
- Blocks: #172 author verdict, any future canonical default promotion, #173, #174
- Wave: corrective architecture after the Stage-4 GR3CFQQK investigation
- Touches: src/interpolate/, src/densify.{h,cpp}, src/validate/, tests/, tools/crossband_bench.cpp, backlog/glm/derivative_height_contract/ (new evidence), DECISIONS.md
- Executor: agent design + implementation; author approves any default/promotion consequence
- Filed: 2026-12-08 (author found the GR3CFQQK shelf/pit artifact; git archaeology showed derivative-aware methods were quarantined out of insertion)

## Goal
Make it impossible for the product insertion path to silently drift back into “dense P1”. Canonical insertion may use coplanar P1 points only as explicitly labelled mesh-resolution scaffolding. Shape-bearing inserted heights must use explicit derivative-aware/geomorphological evidence — slope, normal, gradient, tangent, curvature, or a public spline/profile mechanism built from those quantities — and the scheduler must record which evidence class produced every height.

## Why (evidence)
Git/DECISIONS archaeology on 2026-12-08:

- 2026-06-21 commits introduced least-squares vertex gradients, edge-Hermite/Nielson, Clough–Tocher C1 and anti-ringing gradient tension (`13ca5d2`, `d8140a6`, `cb33b06`, `79df7b8`, `e1f0139`).
- 2026-12-03 `a0cf37c` / DECISIONS explicitly kept Coons and Clough–Tocher “quarantined” as surface/validation machinery, **not insertion operators**.
- 2026-12-04 `54249e4` implemented the canonical scheduler with `CoarseFace` height = barycentric P1 (surface-preserving, benefit 0) and only `FlatEar` as a non-P1 strip-profile source.
- 2026-12-04 `b2f1d95` promoted that scheduler to default on a tiny/noise-level corpus improvement even though the geometry-only `coarseonly` control explained much of it.
- 2026-12-06 `4fa6281` added `profileSpanning`, but it applies only under narrow strip/sounding/face conditions; large parts of canonical can still remain coplanar P1.
- Display/export paths have used Clough–Tocher in places while production contour slicing reads the TIN directly, so derivative-aware display machinery can be mistaken for derivative-aware product insertion.

The author’s GR3CFQQK shelf/pit observation is consistent with that drift: resolution may increase while surface shape remains effectively naive. Insertion is the product; “insert xy and keep the plane” is not a geomorphology mechanism.

## Scope
- First consume #190’s root-cause evidence. Do not duplicate its forensic work.
- Design a small explicit `HeightEvidence` contract for insertion candidates, at minimum distinguishing:
  - `p1_resolution_only` — coplanar P1, mesh resolution/scaffolding only;
  - strip/profile/spline/derivative-aware evidence;
  - global-spline/tension evidence where applicable;
  - deliberately clamped/constrained outcomes.
- Instrument the scheduler/audit so every inserted point records its evidence class and `z - zP1` (or an equivalent exact coplanarity measure). Summary output must expose counts/fractions; a run with no meaningful shape-bearing heights must say so loudly.
- Implement or wire at least one derivative-aware height source for canonical insertion using existing public/clean-room machinery where appropriate (Hörmann strip profile, edge-Hermite/Nielson/Clough–Tocher gradients, or tensioned spline). The exact mechanism must follow #190 evidence and cite public sources.
- Add a focused regression fixture where a slope entering a face must not collapse into an artificial flat shelf without a source constraint requiring it.
- Add corpus/ablation evidence comparing naive, geometry-only insertion (`coarseonly`), and the new canonical height mechanism on the shape objective. Geometry-only improvement must not be credited to the height mechanism.
- Do not flip defaults and do not close #172 in this ticket. Any promotion consequence remains an author decision.

## Definition of Done
- [ ] Every inserted candidate carries an explicit height-evidence class; audit/summary proves it.
- [ ] The fraction of coplanar/P1-resolution-only insertions is measurable on real charts, with GR3CFQQK included.
- [ ] At least one derivative-aware/geomorphological height mechanism is wired into canonical insertion or a precise blocker is documented; “CT exists elsewhere” is not closure.
- [ ] Focused slope-continuation regression test demonstrates that the artificial-shelf failure mode is detected rather than silently accepted.
- [ ] Corpus evidence compares against both `naive` and geometry-only insertion; the report states whether the height mechanism earns anything beyond mesh resolution.
- [ ] Debug `ctest` green; scoped lint green; evidence archived under `backlog/glm/derivative_height_contract/`.
- [ ] DECISIONS.md records the architectural result and any remaining author decision. #172 remains open unless the author separately accepts Stage 4.

## Rules
Work in branch `t/191-*` (own worktree). Stay inside **Touches**; report necessary deviations exactly. Do not merge, do not create a PR, do not push master. Commit and push only the `t/191-*` branch. Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
