# 061 — Shape of bank dome over REGION (research, don't implement yet)

- Stage: 4 (geomorphology), part of region-lift from [042](042_closed_contour_extremum_banks_pits.md) C/D
- Module: GEOMORPH / INTERPOLATE
- Complexity: — (research-first; implementation by study results)
- Depends on: 042 (detect bank region + sensible vertices), 025 (plan-curvature/membership), B4 visibility
- Blocks: connected bank construction (without form—only per-face dome, scattered bumps)

## Why (read first)

Established on real seafloor (JOURNEY 28): bank is a REGION (slopes + rare flat artifacts at points), not a connected spot of flat faces. So lift the ENTIRE region with single smooth dome to measured shallow (shoal-bias), not each face. **Open question—WHAT SHAPE dome** over irregular region defined by vertex/face set. This requires STUDY (author: "need to study the question"), not guessing.

## What to study (options + sources)

- **Radial basis function (RBF) / thin-plate spline** over sensible region vertices with measured shallow at peak: smooth but may exceed bracket; control—tension/clamp (see 055 tension).
- **Dome by medial axis / circumradius** (Thibault–Gold 2000, Dakowicz–Gold 2003, see 059 A2): skeleton-point height ∝ its empty-circle radius → natural form "dome with gentle summit". Looks like most "native" path (same geometry as "sensible" linking).
- **Coons/transfinite interpolation** inside closed boundary of region (if boundary exists).
- **Gaussian/polynomial profile** from peak to boundary by normalized distance (simple, but form imposed, not from data).

## Criteria for choosing (how to measure "good")

- Bracket holds (dome between contour level and measured shallow; originals-exact at boundary).
- Smoothness on free edges (metric §9.9: crease by normals; don't introduce new folds—see 055/057).
- Form plausible on real seafloor vs truth (RMSE over bank region drops, not rises).
- Determinism; per-commit limits.

## Order

1. Study options (this file) + read sources, record conclusion in DECISIONS/GEOMORPHOLOGY_METHODS.
2. Prototype 1–2 forms on ONE real bank, gate image + comparison with truth.
3. Choose form by criteria above, implement in 042 C/D.

## Links

- 042 C/D (region-lift: detect region + sensible vertices—INPUT for this form).
- 059 A2 (medial axis/circumradius), B4 (visibility—filter of legal vertices).
- 055 (tension/bracket—control of excess), 057 (self-test for folds—smoothness acceptance).
- Fisher–Wood–Cheng 2004 (region membership), Thibault–Gold 2000 (skeleton heights).

## Plan (2026-06-23, agent 061)
First ASSESS src/geomorph/bank_pit.{h,cpp} (per-face dome bankDomeAt—point bumps, constraint from 042 C/D) + contour_loop.{h,cpp} (loops, pointInLoop). OPEN: bank as CONNECTED dome-form over REGION of closed contour (not point per-face bumps). Implement region-lift: over region inside closed loop lift surface with dome (radial profile from loop center to contour, amplitude—shoal-bias from 042), smooth decay to boundary. Use contour_loop (pointInLoop) for region. Test: dome CONNECTED over region (not point), amplitude=shoal-bias, smooth to 0 at contour, originals exact, bracket, determinism. Gate tools/dome_gate.cpp (stub, in CMake) or bank_render: connected dome vs points. Skeptic 2–3 points. ALLOWED: src/geomorph/bank_pit.{h,cpp}, src/geomorph/contour_loop.{h,cpp}, tests/bank_pit_test.cpp, tests/contour_loop_test.cpp, tools/dome_gate.cpp, tools/plot_dome.py, gates/. FORBIDDEN: CMake/JOURNEY/DECISIONS/core, curvature.* (062), commit.


## ✅ Completed (2026-06-23)
regionDomeAt: connected dome over loop (pointInLoop), profile (1−t²)², amplitude shoal-bias, smooth to 0. 11183/11184 lifted. Form by medial axis/RBF—research (060). 2 tests, gate dome_gate.
