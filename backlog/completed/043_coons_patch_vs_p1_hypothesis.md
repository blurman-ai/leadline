# 043 — Coons patch as interpolant on faces: honest hypothesis vs P1

- Stage: 4
- Module: INTERPOLATE / VALIDATE
- Complexity: hard
- Depends on: 020 (TIN depth surface), validate/error_metrics (RMSE vs truth), 040 (vertex insertion)
- Blocks: — (separate attempt to beat P1; not critical path)

## Context (read first)

DECISIONS 2026-06-20: **P1 on Delaunay TIN nearly optimal**; approximating operators (kernel-mean, MLS) naive **lost**. Coons—**different class**: transfinite, **interpolating** boundary (doesn't blur). Therefore worthy of separate controlled test—but **without promises**. Any outcome is a result; don't tune parameters for the number (stop-flag 030).

## What to do

- `src/interpolate/coons.{h,cpp}`—new estimator (Open/Closed: + 1 registration line, core cdt/dcel untouched). Bilinearly-blended Coons (Coons 1967; Farin 2002).
- **Triangle vs quad (catch):** choose one path and fix in DECISIONS: (a) triangular Coons (Side-Vertex/Side-Side, PLOS One 2020), or (b) quad from pair of adjacent faces.
- **Face quality** (where Coons safe)—**own public criterion** (min-angle / aspect ratio); concrete threshold without public source—calibrate, don't claim as method.
- Bracket-clamp; originals-exact; determinism.

## Continuous stitching of adjacent patches (critical—see 055)

Coons patch interpolates ITS boundary, but this **doesn't guarantee** compatibility with NEIGHBORING patch on shared seam: two independently computed patches give jump/crease on common edge—exactly the defect class the viewer measured on per-face add (68% edges, to 1.44 m). A batch of independently computed patches must be compatible on shared seams, not just computed in a pack.

- **C0 on seam:** adjacent patches use **common boundary curves** → values match.
- **C1 on seam (desired):** compatible **cross-boundary derivatives**—else seam visible as crease. Find and cite public smooth-stitching condition for Coons/Bézier patches.
- **DON'T stitch through crease/wall**—discontinuity there is legal (DCEL adjacency barrier; crease-edge mechanism set up in [055](055_surface_continuity_creases.md)).
- Full continuity treatment (per-vertex values, crease barriers, θ-axis trap, clamp by vertex range)—in **055**; here we keep only stitching invariant and don't duplicate.

## HONEST TEST (critical)

- Same RMSE validator vs held-out truth that revealed geomorph loss. Coons vs P1 on channel / bank / slope. Three outcomes (beats / doesn't / depends on form)—**all results**, don't tune parameters for picture.

## Acceptance (DoD)

- **Gate contribution:** section P1 vs Coons vs truth; honest RMSE table per-region.
- **Invariant tests** (`tests/coons_test.cpp`, `LL_TEST`):
  - *Boundary:* Coons passes exactly through boundary curves (interpolates—0 deviation on boundary).
  - *Linearity:* on linear data Coons == P1 (transfinite on linear boundary = plane).
  - *Stitching (C0):* on common non-crease boundary of two adjacent patches values match (jump < eps); through crease/wall discontinuity preserved. (Continuity-invariant, synchronized with 055.)
  - *Bracket* + *originals-exact* + *determinism*.
- (project rule: a stage doesn't exist without a gate image AND invariant tests)

## Public sources

- docs/GEOMORPHOLOGY_METHODS.md §14.3, §9.
- **Coons, S.A. (1967).** Surfaces for CAD of Space Forms. MIT Project MAC, MAC-TR-41. (verified)
- **Farin, G. (2002).** Curves and Surfaces for CAGD, 5th ed. Morgan Kaufmann. (verified)
- **C1 triangular Coons**…Side-Side/Side-Vertex operators. *PLOS One* (2020).
  DOI:10.1371/journal.pone.0231617. (verified—CC-BY)

## Clean-room notes

- Coons—public-domain CAGD classic, patent-clear: implement by formula.
- Criterion "where patch safe" (face quality)—own public (min-angle / aspect ratio); without source for concrete threshold don't claim as published method, calibrate by held-out DTM.
- Triangular-Coons formula **verify by text** in PLOS One before coding (stop-flag §13.16).
- TIN-only; new vertices strictly inside face / on constrained edge; bracket; per-commit limits.

## Plan (2026-06-23, agent 043—SPIKE)
Hypothesis: Coons/transfinite-patch surface between contours more accurate than P1 (naive). SPIKE—test and honestly record (any outcome is result). New src/interpolate/coons.{h,cpp} (stub ready, in CMake): implement bilinear Coons patch on face/between contour-segments (Coons 1967 / CAGD classic), compare RMSE vs P1 vs truth on analytic (like headline_gate). First ASSESS existing methods (clough_tocher, powell_sabin)—Coons might not be needed (CT already C1). Test: Coons linearly-exact (on plane = P1), originals exact, determinism. Gate tools/coons_gate.cpp (stub, in CMake): truth/P1/Coons + RMSE. Skeptic 2–3 points. HONESTLY: if Coons doesn't beat P1/CT—record negative (as 030/043 expects). ALLOWED: src/interpolate/coons.{h,cpp}, tests/coons_test.cpp, tools/coons_gate.cpp, tools/plot_coons.py, gates/. FORBIDDEN: CMake/JOURNEY/DECISIONS/core, refine.* (040), commit. Source Coons 1967.


## ✅ Completed (2026-06-23)
SPIKE: Coons does NOT beat P1 (0.354 vs 0.348), redundant (Nielson side-vertex already exists). Honest negative. 4 tests, gate coons_spike.
