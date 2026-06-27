# 058 — Powell-Sabin to C1: exact internal ordinates of reduced-PS

- Stage: 4 (geomorphology / interpolation)
- Module: INTERPOLATE
- Complexity: hard
- Depends on: 055 (smoothness metric, CT as reference), `interpolate/powell_sabin` (framework, WIP)
- Blocks: — (CT alternative with less overshoot; NOT critical path)
- Related: 055, 043 (Coons), DECISIONS "Powell-Sabin C1—WIP 2026-06-21"

## Context (read first)

Powell-Sabin—C1 **quadratic** macro-element (6-split). Degree 2 (lower than CT cubic) → potentially **less overshoot** ("ringing"). This is its only advantage over CT; CT already gives C1/0° crease.

**Status (commit `6db6984`):** module `interpolate/powell_sabin.{h,cpp}` written.
- ✓ Linear accuracy (8.6e-12) and vertex interpolation (0.0)—**boundary correct** (tangent planes at vertices + `M_ij=(p_ij+p_ji)/2`).
- ✗ **C1 NOT achieved: edge crease 8.9°** (worse than naive 0.6°). Test `powell_sabin_edge_crease_vs_naive` marked WIP-measurement (not assert).

**Root of bug:** simplified INTERNAL ordinate formula—`Z = avg(s_i)`, `q_ij = (M_ij + Z)/2`—drags centroid Z (third vertex) into cross-boundary derivative along edge. For reduced-PS this derivative must be **edge-local and linear** (depend only on edge endpoints), else on neighboring faces it diverges between vertices → C1 breaks. Can't achieve this by averaging.

## What to do

- Replace internal ordinates (`Z`, `q_ij`, spokes `s_i`) with **exact C1 conditions** of reduced-PS: cross-boundary normal derivative linear along edge, determined by normal components of vertex gradients (like reduced-HCT, but for quadratic). Solve from C1 conditions of 6-split, don't average.
- Verify **exact public formula** before coding (clean-room): Powell & Sabin (1977) ACM TOMS 3(4); Lai & Schumaker "Spline Functions on Triangulations" (chapter on PS macro-elements, explicit B-ordinates); Speleers—normalized basis of reduced-PS. Enter exact formulas in GEOMORPHOLOGY_METHODS.md §9.8.
- **6-split compatibility:** centroid + edge midpoints good only for type-1; for general TIN—incenters + edge-point on line between neighbor incenters. Decide which (type-1 square sufficient; for real seafloor—check compatibility or take incenters).

## Acceptance (DoD)

- Gates (like CT): **linear accuracy** (PS≡P1 on affine, already ✓), **vertex interpolation** (already ✓), and MAIN—**C1: edge crease by analytical gradient → ~0** (now 8.9°), with creases on wall/contour preserved. Test `powell_sabin_edge_crease_vs_naive` restore to strict assert.
- Compare with CT by **overshoot** (metric 058-B / ringing task): PS must NOT ring more than CT.
- Determinism; per-commit limits.

## When to do (priority)

**Tested (test `clough_tocher_overshoot`, 2026-06-21): CT RINGS significantly**—worst overshoot **1.997 m**, at **17.3% faces** (275/1588) exceed [min,max] angle range > 1 cm. Real bracket violation. → **PS (quadratic, less ringing) justified.** BUT first cheaper to try **better vertex gradients** (weighted least-squares plan instead of area average)—some ringing from crude gradients; if LSQ-gradients tame CT-overshoot to acceptable, PS unnecessary. Alternative with no ringing—**Coons** (bilinear = convex combination of corners, overshoot=0 by design), but only on good quad. Order: (1) LSQ-gradients + remeasure CT overshoot; (2) if still rings—this PS; in parallel Coons on quads.

## Public sources

- **Powell, M.J.D. & Sabin, M.A. (1977).** Piecewise Quadratic Approximations on Triangles. *ACM TOMS* 3(4):316–325. DOI:10.1145/355759.355761. (verified-search)
- **Lai, M.-J. & Schumaker, L.L.** Spline Functions on Triangulations. CUP 2007 (PS macro-elements, explicit ordinates). (reference, primary text not read)
- Speleers—normalized basis of reduced-PS (CAGD). (reference)

## Clean-room notes

- Take formulas of internal C1 conditions from publication/textbook, don't derive "by eye" (first average attempt failed C1—documented). TIN-only; bracket; originals-exact; per-commit limits.


## ✅ Completed (earlier)
Powell-Sabin C1 quadratic macro-element (6-split) implemented: powellSabinAt + powellSabinGradAt (analytical gradient for C1 check). Tests powell_sabin_test (linear precision, interpolates vertices, edge crease vs naive). In surface-methods set.
