# #209 — charted contours in the TIN: cause, fix and promer

## Cause (instrumented, not inferred)

`cdtInputFromChart` committed every non-degenerate charted contour segment as a constraint on all 7 coarse
charts (`crossing_audit`: uncommitted 0, degenerate dropped 0, constraint-vs-constraint crossings 0).
The #172 crossings were **not** missing constraints. They were all on **mixed-depth constraints**: a
charted contour vertex is shared at one exact coordinate with another chart feature whose depth is
shallower, and the TIN has one node/height per coordinate.

On the real ENC corpus the dominant class is a **shared contour-level junction**: the lower contour passes
through the vertex (degree 2), the higher contour branch terminates on it (degree 1). `addNode` previously
kept the first-seen depth (file block order); on sorted chart blocks that gave the lower level, so the
higher contour branch's constrained edge carried `z` from the lower level to its own level. Intermediate
isobaths then cross that charted contour segment. Same mechanism, named per class by `crossing_audit`:

| chart | contour segs | committed | mixed-depth | shared contour-level vertices | shared sounding | shared wall/coastline |
|---|---:|---:|---:|---:|---:|---:|
| NO3B1208 | 130549 | 130549 | 47 | 6 | 0 | 41 |
| JP44MONC | 11951 | 11951 | 115 | 100 | 0 | 15 |
| JP34NC8G | 20367 | 20367 | 546 | 357 | 0 | 185 |
| GR3CFQQK | 51383 | 51383 | 760 | 294 | 0 | 465 |
| GR4APP12 | 30720 | 30720 | 1408 | 491 | 0 | 915 |
| AU439145 | 240119 | 240119 | 970 | 938 | 0 | 32 |
| US3EC08M | 33440 | 33440 | 12 | 10 | 0 | 2 |

All 7 also print `crossing pairs: 0`; raw audit output is in `crossing_audit_7_coarse.txt`.

## Fix

- `src/cdt_input.cpp`: shared exact coordinate resolves to the **shallower** depth (`min` of sounding,
  contour level(s), wall dry-side depth) — deterministic, independent of chart block order, shoal-safe.
  No charted contour segment is dropped; every non-degenerate segment stays a constraint.
- `auditChartIngest` (declared in `src/chart_audit.h`, assembled with the ingest path in
  `src/cdt_input.cpp`) names conflict causes (`ContourLevel`, `Sounding`, `Wall`) and counts
  committed/degenerate/uncommitted/mixed-depth segments.
- `tools/crossing_audit.cpp` prints the ingest census and names each `allowed` class with the reason.
- `tools/headline_stage4.cpp` classifies crossings on mixed-depth constraints separately as
  `*_source_crossings_allowed_mixed_depth_constraint`; `*_source_crossings_diff_level` counts only
  disallowed crossings.

## Promer — headline_stage4 before/after (`--surface tension`, same 3 #172 windows)

| scene | product diff_level before → after | naive diff_level before → after | allowed mixed-depth (P / N) | wall crossings | surface rows |
|---|---:|---:|---:|---:|---|
| trench_80 | 0 → 0 | 0 → 0 | 0 / 0 | 0 | identical |
| GR3CFQQK | 147 → **0** | 147 → **0** | 147 / 147 | 0 | identical except census STATS |
| GR4APP12 | 67 → **0** | 67 → **0** | 67 / 67 | 0 | identical except census STATS |

Rows (`before_*.rows`, `after_*.rows`) are in this directory. Segment/node counts, confidence, smoothness,
profile and GRID rows are identical before/after; the only diffs are the new allowed-census STATS lines
and the moved `*_diff_level` numbers. No geometry change beyond the explicit node-depth rule.

## Checks

- `leadline_tests`: 542 tests, 0 failed (new cases in `tests/cdt_input_test.cpp`: shared contour-level
  junction order-independent + audit cause, shared sounding shallower wins, shared wall dry depth, degenerate
  segment counted not silently dropped).
- `leadline densify GR3CFQQK /tmp/gr3_after.iso 1.0 50` → `dangling_interior_ends=0 isobath_on_land=0`,
  42 levels / 590673 segments / 102005 nodes; `iso_quality --iso` reproduces the #207 GR3 numbers
  (`breaks=7415 excused=1055 unexcused=6360`, `closed_loops=989 unsupported=42`).
- `scripts/check.sh`: green.
