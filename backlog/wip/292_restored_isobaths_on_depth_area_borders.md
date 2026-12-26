# 292 — Restored isobaths on depth-area borders

- Stage: 2 / 4
- Module: CHART MODEL / CDT INPUT / CLASSIFIER / VALIDATE
- Complexity: hard
- Started: 2026-12-26
- Relates: #263, #270, #289, #293
- Rules: D1, D3, D4, I4, M1 of `docs/SURFACE_RULES.md`

## Change needed and why

Rule D4 (author, 2026-12-26): the border of two depth areas with a common limit `L` counts as an isobath of `L`
where the chart draws none and no sounding contradicts. Build those missing pieces and let them hold the surface as
isobaths, visibly marked as restored rather than charted evidence. This closes false open water where a charted line
ends but the depth-area boundary continues the same level.

The source case is `data/demo259/sites/lituya/source/US5AK1NB.000` in the main checkout: the 5.4 m isobath is absent
beside foul ground (`OBSTRN`), while the border of the depth areas 0–5.4 and 5.4–9.1 continues along that edge.
Picture: `scratch/view3d/foul.png`. Earlier diagnostic material is on branch `t/292-isobath-ends-on-shore`
(`backlog/new/292_isobath_ends_on_the_shore.md`); its offset-contour method is superseded by D4.

## Required behaviour

1. Restore pieces of shared edges of two `DEPARE` polygons where `zmax` of one polygon exactly equals `zmin` of the
   other at `L`, subtracting charted isobaths of `L`. Include `L = 0` beside drying ground when the chart draws no
   zero line there. Never restore chart-frame edges.
2. Remove a piece when a sounding lies on the wrong side beside it; report that sounding and piece.
3. Enter the chart model with a `restored` mark. The pieces constrain and hold the surface like isobaths, but outputs
   never pass them off as source isobaths, and confidence on them is lower than on charted isobaths.
4. The classifier of open isobaths (#289) may use them: a chain closed by a restored piece is closed.
5. Neighbouring areas whose ranges do not meet are #293. The `coinciding_isobaths` module belongs to #293; do not
   merge it here.

## Tests first

- A gap in an isobath between two areas is closed.
- The piece along foul ground continues to the shore.
- Ranges that do not meet produce nothing.
- A contradicting sounding removes its piece.
- A charted line is never doubled.
- A chart without `DEPARE` is unchanged.

## Measurement

Measure on the five corpus charts: restored pieces (count and metres per level), 1–5 m isobaths of Lituya inside the
0–5.4 area (share of their length outside it before and after; target about 0), breaks, corners, vertices past bounds,
and time. Render before/after maps of window x 3900–4800, y 2350–2850 and of the largest change on each chart; copy
them to `scratch/restored292/` in the main checkout and inspect them.

## Constraints

Keep `src/interpolate` untouched where possible because #288 lands first or immediately after. Do not change the
product default outside this ticket's evidence. Small commits; no push.
