# 024 — Per-face gradient / slope / aspect over TIN

> **Parked 2026-12-18: only the viewer-exposure remainder is open and it is not on the current surface path.**

> ✂️ **Trimmed 2026-07-02 — core shipped, only the thin remainder is open.** Per-face gradient/slope/aspect
> (`faceSlope`/`computeFaceSlopes` in `src/geomorph/slope.*`) is DONE and in production (inside `AnisoField`).
> **Do not re-implement the math.** Remaining scope = the "Re-focus 053" section at the bottom: expose
> slope/aspect in the viewer (VTK `CELL_DATA` + `viewer_data.json`) and a small `dz/dn` service for #025/#054.

- Stage: 4
- Module: GEOMORPH
- Complexity: medium
- Depends on: Stage 3
- Blocks: 025, 026, 030

## Goal
Lay Stage 4 foundation: for each TIN face from z of three vertices, recover gradient vector of piecewise-linear surface and from it — slope (deg/%) and aspect. Give optional attribute aggregation to vertex (weighting by area/angle) for smooth field. This is base layer on which curvature (025), flow (026), and geomorpho-validation/gate (030) stand.

## What to do
- New module `src/geomorph/slope.{h,cpp}` (one responsibility: per-face gradient/slope/aspect + vertex-aggregation). Geomorphology computed OVER TIN, via DCEL/half-edge; no raster.
- Structures (passive data carriers, fields without underscore):
  - `FaceSlope { double p, q;   // gradient (dz/dx, dz/dy), uphill, math axes
                 double slopeRad, slopeDeg, slopePct;
                 double aspectDeg; // compass downslope 0..360; -1 = flat
                 bool flat; }`
  - `VertexSlope { double slopeDeg; double aspectDeg; bool reliable; }`
- Per-face (main path, see §2.2/§2.4):
  - Face vertices in CCW (orient2d>0); normal `n = AB × AC` (formulas §2.2). Take z as-is, no rounding.
  - Orient upward (`nz := |nz|` or require CCW). `horiz = sqrt(nx²+ny²)`.
  - `slopeRad = atan2(horiz, nz)`; `slopePct = horiz/nz*100`; `p = -nx/nz`, `q = -ny/nz`.
  - aspect: one convention (compass, downslope, azimuth from north clockwise) by formula §2.2; always `atan2`, not `atan(ny/nx)`. Horizontal face (`horiz==0`) → `flat=true, aspectDeg=-1`, `slope=0`.
  - API: `[[nodiscard]] FaceSlope faceSlope(const Dcel&, FaceHandle) noexcept;` and pass `void computeFaceSlopes(const Dcel&, std::vector<FaceSlope>& out);` — O(F), one pass, deterministic.
  - Denominator `nz != 0` guaranteed by face non-degeneracy in plane (orient2d≠0 from CDT) — don't introduce protective epsilon "just in case"; treat degenerate face as invariant violation (assert/diagnostics), not silently fix.
- Vertex-aggregation (for smooth field, §2.5): traverse 1-ring via half-edge `he = twin(he).next`; `N(v) = normalize(Σ w_f · n̂_f)`. Start weight scheme — by angle at vertex (Thürmer–Wüthrich 1998) or Max 1999 (edges **squared**, see §2.2); don't use equal weights (bias to small faces). Open 1-ring at constrained-edge (shore/wall/contour) — **don't average normals across wall**; `|N(v)|~0` (fold/saddle) → `reliable=false`.
- Fix aspect convention choice and vertex-normal weight scheme in `DECISIONS.md` (project rule from §2.6/§2.7).
- Gate plotting — Python in `tools/` (only reads exported per-face attributes and colors; doesn't compute geometry/gradients). Export attributes from C++.
- Size: one module, but per-face and vertex — two responsibilities; if commit exceeds limits (≤~50 lines, ≤2 files), **cut into sub-tasks** (024a per-face + gate/test; 024b vertex-aggregation + test).

## Acceptance (DoD)
- Gate-picture: TIN, faces colored by `slopeDeg` (slope) and separate panel — `aspectDeg` with cyclic palette (flat-faces separate color, not false north). Clear that steep faces — on slopes/walls, gentle — on bank/channel; downslope arrows consistent with aspect. Skeptic-pass before showing: check by hand 2–3 faces (input z of three vertices → expected slope/aspect).
- Invariant-test (`tests/slope_test.cpp`, `LL_TEST(...)`):
  - **Plane analytics.** On face of known plane `z = a*x + b*y + c` per-face gradient gives exactly `(p,q)=(a,b)`, `slopeDeg`/`slopePct` match formula (exact expectation within float-tol).
  - **Aspect convention.** Slope falling strictly east → `aspectDeg ≈ 90`; south → ≈180 (test from §2.8).
  - **Flat-face.** Horizontal face → `flat=true`, `aspectDeg=-1`, `slope=0` (no false 0=north).
  - **Orientation.** CW-traverse doesn't invert slope/aspect sign (take CCW or `nz:=|nz|`).
  - **Determinism.** Same TIN → byte-identical export of per-face attributes.
- (project rule: stage doesn't exist without gate-picture AND invariant-test.)

## Public sources
- docs/GEOMORPHOLOGY_METHODS.md §2 "Slope and aspect (slope / aspect) over TIN" — formulas §2.2, algorithms §2.4/§2.5, sources §2.6, clean-room §2.7, pitfalls §2.8.
- Per-face normal via cross product — general mathematical fact of plane geometry (no authorship claimed); confirmed by several independent sources (§2.7).
- **Thürmer, G. & Wüthrich, C.A. (1998).** Computing Vertex Normals from Polygonal Facets. *Journal of Graphics Tools*, 3(1), 43–46. DOI:10.1080/10867651.1998.10487487. (verified)
- **Max, N. (1999).** Weights for Computing Vertex Normals from Facet Normals. *Journal of Graphics Tools*, 4(2), 1–6. DOI:10.1080/10867651.1999.10487501; escholarship.org/uc/item/7657d8h3. (verified — formula with squared edge lengths)
- **Jin, S., Lewis, R. & West, D. (2005).** A comparison of algorithms for vertex normal computation. *The Visual Computer*, 21(1–2), 71–82. DOI:10.1007/s00371-004-0271-1. (verified)
- **Pike, R.J., Evans, I.S. & Hengl, T. (2009).** Geomorphometry: A Brief Guide. In Hengl & Reuter (eds.), *Developments in Soil Science* 33, Elsevier. DOI:10.1016/S0166-2481(08)00001-9. (verified)
- **De Smith, M.J., Goodchild, M.F. & Longley, P.A.** Geospatial Analysis — Gradient, slope and aspect. spatialanalysisonline.com/HTML/gradient__slope_and_aspect.htm. (verified)
- **ESRI.** How Slope works — ArcGIS Pro Spatial Analyst. doc.esri.com/en/arcgis-pro/latest/tool-reference/spatial-analyst/how-slope-works.html. (verified — compass aspect convention)
- ITC Living Textbook (U. Twente), ltb.itc.utwente.nl/498/concept/81723 — **uncertain**, only as conceptual support (slope/aspect derivation from TIN poorly explained), not as primary source of method.
- Raster Horn (1981, DOI:10.1109/PROC.1981.11918) and Zevenbergen–Thorne (1987, DOI:10.1002/esp.3290120107) — **not** for this task; only held-out DTM in validation (030), don't use here.

## Clean-room notes
- Method public: per-face normal via cross product — basic plane geometry; vertex-normal weighting — published in *Journal of Graphics Tools* (Thürmer–Wüthrich 1998, Max 1999). No placeholder source needed, no needs-citation.
- TIN-only held: all computed OVER faces/half-edge DCEL, raster not introduced as primary structure. Raster Horn/ZT strictly aside (validation only).
- Task does NOT create new vertices — works on already-built Stage-3 TIN; invariant "new vertices only inside faces / on constrained edges" doesn't apply directly, but isn't violated.
- slope/aspect — float attributes, not predicates; exact predicates remain only for CDT topology. Denominator `nz≠0` ensured by orient2d≠0 from CDT — no epsilon-tuning (banned by project constitution).
- Logic in C++, plotting in Python (tools/), Python doesn't compute geometry/gradients.

File path: /home/localadm/projects/leadline/backlog/new/024-geomorph-per-face-slope-aspect.md

---

## Re-focus 053 (direction 1: "gradients — bring to use and visibility")

Part of umbrella [053](053_geomorph_surface_umbrella.md). Per-face gradient computation
**already done** (`faceSlope`/`faceSlopes` in [slope.h](../../src/geomorph/slope.h), lives
inside `AnisoField`). What remains by author priority — NOT new math, but **make
gradient visible and usable as general input** for 054 (walls) and 025 (banks):

- **Visibility in viewer (050/052), not just Python-gate.** Face color by `aspect`
  (cyclic palette, flat — separate color) and/or downslope arrows; export
  per-face `slope`/`aspect` to VTK (`CELL_DATA`) and `viewer_data.json` alongside
  already-exported scalars. Layer toggle in viewer.
- **Service dz/dn for 025.** Expose normal depth derivative across
  given edge/direction (by per-face gradient) — exactly what's needed for
  "outward sign consistency" rule at bank confirmation. Small function atop
  `faceSlope`, no duplication.
- Gate for this direction — **gradient layer in viewer** (author spins, sees steep
  faces on slopes/walls, gentle on bank/channel), not separate PNG.

Gradient invariant-test already specified above; for re-focus add only test
of determinism of slope/aspect export to viewer and dz/dn consistency with slope sign.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current (already trimmed 2026-07-02); no contradictions with #117.
CHECK SOUNDING: /view slope/aspect layer (the deliverable IS the check sounding's display) + parity check against
`inspect_at` normals (it already prints slope/aspect from central differences at any point —
the two readings must agree within tolerance at probe spots). Regression guard: existing viewer
layers byte-stable.
