# 214 — Literature survey and mathematical design for in-loop local TIN relaxation (BRIEF §1.1)

- Stage: 4 research / product surface
- Module: DOCS / INTERPOLATE design (no `src/` or `tests/` edits — `#215` owns `src/interpolate/local_relax.*` in parallel)
- Size: at most one agent-day
- Depends on: #200, #201, #203, #204, #207
- Blocks: #216 (`backlog/new/216_local_biharmonic_qp_relaxer.md`)
- Filed: 2026-12-15
- Closed: 2026-12-15

## Goal
Conduct a clean-room literature survey across four tracks (4th-order TIN solvers, overlapping Schwarz / box-constrained QP, contour slope targets & natural BCs, monotone local relaxation) and audit every method against Leadline's real ENC constraints (irregular CDT, immutable contours/soundings/walls, 100 m–15 km strips, 40–100k nodes) to produce a concrete mathematical recipe for `#216`.

## Deliverables (all completed)
1. **Literature digest:** `docs/refs/LOCAL_RELAXATION_BIHARMONIC_DIGEST.md` + index row in `docs/refs/README.md` (14 DOI-verified public works across all 4 tracks, each tagged `[search-snippet only]` per `docs/refs/README.md` provenance rules).
2. **Method audit & comparison ledger:** `backlog/glm/214/LEDGER.md` (10-method comparison table audited against Leadline's real data, separating viable local-relaxation building blocks from dead ends such as full iDT across barriers, explicit biharmonic Jacobi, standalone PSOR, full mixed-FEM Hessian in inner loop, and AMLE as primary elastic).
3. **Actionable engineering ticket:** `backlog/new/216_local_biharmonic_qp_relaxer.md` with exact variational formulas, boundary conditions (smooth contours, kink hinges, walls, isolated flat soundings), matrix-free PDAS + Jacobi-PCG solver, `O(1)` per-insertion complexity estimate (`~0.15–0.25 ms/insertion`), and check soundings on `GR4APP12`, `JP44MONC`, and `#207` `.iso` x-ray.

## Summary of key design conclusions
- **Planar CDT non-negative cotangents:** Because `LiveCdt` maintains Lawson Delaunay flips on all unconstrained edges, 100% of two-sided interior water edges automatically satisfy `w_cot >= 0` (Bobenko & Springborn 2007); clamping only one-sided barrier edges yields a symmetric M-matrix with exact P1 linear precision and zero iDT overhead.
- **Cascadic overlapping Schwarz via greedy insertion:** Using a topological `k`-ring / strip-scaled ball (`k = 3`, capped at `N_max = 128`) with a **2-ring frozen halo** turns BRIEF §1.1's coarse-to-fine insertion loop into a natural two-level/cascadic Schwarz hierarchy, solving the 3.7 km GR4APP12 embayment slope transfer during coarse early insertions (`30–80` nodes) and refining locally at `O(1)` cost afterward.
- **Unified slope transfer + zero fake rings:** Combining mixed-FEM tensioned biharmonic QP (Jacobson et al. 2010; Smith & Wessel 1990), spatially varying `L_t(x)` attenuated to `0` near flat soundings (`#204`/`#213`; Ciarlet & Raviart 1973), Fritsch-Carlson contour-slope edge penalties with kink-hinge release (BRIEF §0.1/§1.1), and Primal-Dual Active Set box constraints (Hintermüller, Ito & Kunisch 2002; Jacobson et al. 2011 BBW) resolves both cross-strip slope transfer and `#207` `level_mark` fake islands without post-clamp kinks.
