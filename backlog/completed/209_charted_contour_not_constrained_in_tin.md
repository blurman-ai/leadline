# 209 — a charted contour is present in the chart but not constrained in the TIN

- Stage: 2
- Module: INGEST
- Complexity: medium — `src/chart_reader.*` / `src/cdt_input.*` (which contours become constraints), `tools/crossing_audit.cpp` for the census, one fixture; the cause is unknown until the reader is instrumented
- Depends: —
- Blocks: nothing blocks on it, but it silently weakens every "the surface never contradicts the chart" claim
- Wave: 1 of the post-#172 wave (independent module)
- Touches: `src/chart_reader.cpp`, `src/cdt_input.cpp`, `tests/cdt_input_test.cpp` or `tests/chart_test.cpp`, `tools/crossing_audit.cpp`, `backlog/glm/ingest209/`
- Executor: agent
- Filed: 2026-12-14 from the corrected #172 audit
- Closed: 2026-12-14. Evidence in `backlog/glm/ingest209/REPORT.md`.

## Goal
Make every charted isobath a constrained edge of the TIN, or record why a specific one is deliberately not.
Today an intermediate isobath of the surface can pass **through** a charted contour: 147 such crossings on
GR3CFQQK and 67 on GR4APP12 in the #172 windows.

## Why (evidence, measured in #172)
- `STATS product_source_crossings_diff_level` and `naive_source_crossings_diff_level` are **identical**
  (147/147 and 67/67) — the reference surface crosses the same lines, so it is a property of the mesh the
  chart produces, not of a product surface.
- All crossings are at different levels, e.g. product isobaths 6/7/8/9 crossing a charted **10 m** contour
  near (38286, 52652) on GR3 — a charted contour that is in `chart.contours` but not a constrained edge.
- The first version of this census compared grid-space product segments with world-space chart segments and
  printed 0; the numbers above are after correcting the units (recorded in the #172 ticket).

## Scope
Instrument the reader/assembly path to answer, for the offending contour: is it dropped (degenerate,
duplicate, outside the chart's valid area, merged with a DEPARE boundary), or is it present but not
committed to `CdtInput` as a constraint? Then either constrain it or make the exclusion explicit and
audited.

## Definition of Done
- [x] A named cause per offending contour class, printed by `crossing_audit` (not inferred):
      `shared contour-level junction`, `shared sounding`, `shared wall/coastline` (audit output in
      `backlog/glm/ingest209/crossing_audit_7_coarse.txt`).
- [x] `naive_source_crossings_diff_level == 0` on GR3CFQQK and GR4APP12 with the corpus at
      `/home/localadm/projects/leadline/data-local/crossband_typed_194`; the mixed-depth-constraint class
      stays constrained but is printed as `allowed` with the reason and counted separately in the #172
      census (`*_source_crossings_allowed_mixed_depth_constraint`: 147 / 67).
- [x] No surface behaviour change beyond the newly constrained edges: `headline_stage4` STATS on the
      three #172 windows before/after in `backlog/glm/ingest209/` (surface rows identical outside the
      census lines).

## Rules
Ingest honesty first: never silently drop a charted line. If the fix changes the surface on real charts,
say so with the numbers and let #212/#208 land independently.


## Outcome (2026-12-14)

The #172 census's premise was slightly off: **no charted contour was missing from `CdtInput.constraints`**.
On all 7 coarse charts every non-degenerate charted contour segment is committed (0 degenerate, 0
uncommitted; `crossing_audit` constraint crossings 0). The 147/67 crossings were all on **mixed-depth
constraints**: `cdtInputFromChart` deduplicated exact coordinates and kept the first-seen depth; at a
charted contour-level junction the lower contour passes through and the higher contour branch ends on it,
so the higher branch's constrained edge carried the lower level at the shared node and intermediate
isobaths crossed it. `addNode` now resolves a shared coordinate to the **shallower** depth (min of
sounding / contour levels / wall dry-side depth), deterministic and order-independent. The audit names the
cause classes (`ContourLevel`, `Sounding`, `Wall`); `crossing_audit` prints them as `allowed` with reason
and counts; `headline_stage4` counts those crossings separately as
`*_source_crossings_allowed_mixed_depth_constraint` and leaves `*_source_crossings_diff_level == 0`.

## How it works

- `src/cdt_input.cpp`: `addNode` keeps one node per exact coordinate and takes `std::min` of incoming
  depths (sounding, contour level, wall dry-side depth); `addConstraint` still commits every non-degenerate
  contour/wall segment. `auditChartIngest(chart)` (declared in `src/chart_audit.h`) builds the feature
  map, checks every contour segment is present in the committed constraint set, counts
  degenerate/uncommitted/mixed-depth segments, and emits unique
  `ContourDepthConflict{pos, contourLevel, nodeDepth, shared}` records.
- `tools/crossing_audit.cpp`: after the constraint-vs-constraint sweep, `printIngestAudit` prints segment
  accounting and per-cause `allowed` counts with one example each.
- `tools/headline_stage4.cpp`: builds `NodeDepthMap` from the base input, marks a chart segment mixed when
  either endpoint node depth differs from its level, and classifies strict crossings on mixed segments as
  `allowedMixedDepthConstraint` instead of `differentLevel` / `sameLevel`.
- `tests/cdt_input_test.cpp`: shared contour-level junction (both block orders), shared sounding (shallower
  wins), shared wall (dry-side depth wins), and degenerate segment counted not dropped.

## What controls it

- Depth precedence at a shared exact coordinate: shallower wins — a stated ingest contract (DECISIONS
  2026-12-14), not a tunable spring constant.
- Census classification is derived from the actual `CdtInput` node depths; changing the precedence changes
  which contour branch becomes mixed-depth, so both the audit and the #172 census follow automatically.

## What it connects to

- `#172` headline `STATS` crossing census (`tools/headline_stage4.cpp`), `crossing_audit` ingest census,
  `#129` constraint-crossing guard in `src/cdt.cpp`, `#192` typed wall dry-side depth (`wallDryDepth`).
- Surface users of `cdtInputFromChart` (naive base TIN, `densify`, service worker, viewer export) all share
  the deterministic depth resolution; no module-specific fix.

## Diagnostics

- `./build/debug/crossing_audit <chart>` prints constraint crossings, committed/degenerate/uncommitted
  contour segment counts, mixed-depth segment count, and per-cause `allowed` vertex counts with examples.
- `headline_stage4` row `STATS` carries `product_source_crossings_diff_level`,
  `product_source_crossings_allowed_mixed_depth_constraint`,
  `naive_source_crossings_diff_level`, `naive_source_crossings_allowed_mixed_depth_constraint` (plus
  same-level and wall crossings).
- Before/after files and the 7-chart audit are in `backlog/glm/ingest209/`.
