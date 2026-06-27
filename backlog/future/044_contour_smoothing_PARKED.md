# 044 — Synthetic isobath smoothing (equivalent to correcting sharp angles) — ❄️ PARKED (BRIEF §8.3, post-v1)

- Stage: 6 / post-v1
- Module: CONTOUR (output post-processing)
- Complexity: medium
- Status: ❄️ **PARKED — DO NOT START in v1** (BRIEF §8.3 "hydrographer's look"; CLAUDE.md "out of scope v1")

## Why filed (this is NOT an active task)

Record a public method and solution, so that when moving beyond v1, the source is already at hand
rather than searched for from scratch.

## Essence (when unfrozen)

Natural seabed does not produce sharp angles; isobath angularity is an artifact of discretization/linear
interpolation. Smooth **output only** synthetic isobaths via spline/generalization:
- original vertices immutable;
- bracket holds (smoothed 12m line does not leave [10,15]);
- excessive smoothing kills narrow channels/ridges — balance required, hence cosmetic and post-v1.

## Public sources

- docs/GEOMORPHOLOGY_METHODS.md §14.4.
- **Simplification of contour lines, based on axial splines, with high-quality results.**
  *Int. J. Geographical Information Science* (2023). DOI:10.1080/13658816.2023.2193969. (verified)
- (classic) B-spline modeling of isobaths / cartographic generalization;
  locally-adjusted curve approximation (JOSIS) — overview.

## Clean-room notes

- Method is public. Smoothing **output only**, not source data; bracket + originals-exact
  mandatory.
- **Do not start** without explicit author decision to move project beyond v1 scope.
