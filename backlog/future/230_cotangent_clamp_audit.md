# 230 — Audit the clamped cotangent weights in the tension solve

> **Parked 2026-12-21 (product push): tension-operator R&D paused while shipping v1 product.**

- Stage: 4 product surface (engineering)
- Module: INTERPOLATE
- Complexity: medium

## Measured fact and question

`positiveHalfCot` (`src/interpolate/tension_surface.cpp`) clamps every half-cotangent to `[1e-5, 1e3]`.
Where the two angles opposite an edge sum to more than 180° — common next to constrained contour edges and
in fans of thin triangles — the true cotangent weight is negative and is replaced by 1e-5, so the operator
no longer reproduces a plane exactly. How often does this happen on the corpus meshes (canonical scheduler
and `tension`), does it move heights at the worst x-ray sites, and does the intrinsic-Delaunay cotangent
Laplacian (Bobenko & Springborn 2007, cited in the code; Sharp & Crane) remove it without changing the mesh?

## Check

Plane-reproduction unit test on a mesh with obtuse pairs (fails now if the clamp matters); counts of clamped
weights per chart; before/after on the frozen sites. Behind a flag.
