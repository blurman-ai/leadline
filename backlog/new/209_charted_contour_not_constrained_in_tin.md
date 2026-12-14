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
- [ ] A named cause per offending contour class, printed by `crossing_audit` (not inferred).
- [ ] `naive_source_crossings_diff_level == 0` on GR3CFQQK and GR4APP12 with the corpus at
      `/home/localadm/projects/leadline/data-local/crossband_typed_194`; if a class must stay
      unconstrained, the audit prints it as `allowed` with the reason and the #172 census counts it
      separately.
- [ ] No surface behaviour change beyond the newly constrained edges: `headline_stage4` STATS on the
      three #172 windows before/after in `backlog/glm/ingest209/`.

## Rules
Ingest honesty first: never silently drop a charted line. If the fix changes the surface on real charts,
say so with the numbers and let #212/#208 land independently.
