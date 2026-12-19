# LEDGER — #229 C1 Clough–Tocher path with crease

> Measurement report and full tables: `backlog/glm/228/C1_ARM.md`. Product default unchanged
> (`--surface tension`, `--sched-placement-law 0`); C1 is opt-in behind
> `--surface clough-tocher` / `--variant clough-tocher`.

## Implemented

- `src/interpolate/clough_tocher.{h,cpp}`: corner-gradient patch API and generalized incenter-split
  reduced CT (`buildMicrosGeneral`), legacy centroid path preserved byte-for-byte in formula.
- `src/interpolate/c1_surface.{h,cpp}`: free-edge C1 sectors, source-contour tangent constraints,
  normal-derivative crease across constrained source isobaths, deterministic range-restricted
  gradient contraction (Schumaker & Speleers 2010; Kosinka & Cashman 2015; Speleers 2010).
- `src/interpolate/c1_contour.cpp`: analytic cubic micro-patch contouring with canonical shared
  edge roots, P1 symbolic ties on exact-level faces (#223/#151), masked variant for densify.
- `densify` registry entry `clough-tocher` and hidden-bench C1 flag; no parameter-schema or
  canonical/tension hash change.

## Proof status

- Unit tests `tests/c1_surface_test.cpp`: exact vertex/contour reproduction, zero tangential
  derivative, crease jump, C1 free-edge gradient match, range hull inside face corner range,
  deterministic gradients/contours, #151 invariants. Release `leadline_tests`: 598 passed,
  0 failed. Debug `ctest` and lint results are recorded in the final report / C1_ARM.
- Real probe: vertex error 0; source-contour value error 1.5e-12 m (JP44) / 1.4e-7 m (GR4 h30,
  floating evaluation), tangent ≤2.8e-14; control-range overshoot ≤2.2e-10 m; strip violations 0;
  free-edge value jump ≤1.2e-7 m and gradient jump ≤6e-12; crease gradient jump nonzero.
- #065: legacy pure CT is C1 (`1.8e-11 m` value jump on GR4APP12); historical free-edge folds are
  produced by `geomorphDepthAt` switching wall-touching faces to `wallBaryDepth` and flat faces
  to silence (GR4APP12 `50.0 m` worst on wall-involved free edges, `4.01 m` on flat faces; wall
  fixture `4.20 m`). C1 avoids that wrapper and has no free-edge folds (below 0.02 m threshold).
- #151: masked product xray all `0/0`; hidden GR4 h30 `0/0`; hidden JP44 h10 raw `dangling=0,
  land=14` (P1 baseline land=7, no rule change; masked product JP44 xray `0/0`).

## Experiment result

C1 is a working opt-in prototype, not a default promotion. Full hidden/xray tables and the P1 vs
C1 comparison are in `backlog/glm/228/C1_ARM.md`. Key verdict: on JP44 hidden, P1 mode 12/13 fix
the check corner and PASS, while C1 mode 12/13 worsen the crop to `unexc50=5`, max turn `166.87°`
near `(11126.6,11792.8)`; on GR4 hidden 30 m (forced 0) the placement-law ordering is unchanged.
