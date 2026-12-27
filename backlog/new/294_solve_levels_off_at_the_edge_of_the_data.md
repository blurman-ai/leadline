# 294 — The solve levels off towards the edge of the data

- Stage: 4
- Module: INTERPOLATE
- Complexity: hard
- Filed: 2026-12-26 (from #288)
- Relates: #288, #280
- Rules: D3 of `docs/SURFACE_RULES.md`

A plane should come out as a plane. On a tilted plane with soundings 83 m apart and 3.4 m of depth between neighbours, the solved
surface is up to 0.64 m off near the rim of the triangulation. Inside it is right, and bending the faces adds nothing (under 1e-9 m).
Before #288 the plane was exact only because no vertices were added on such a chart.

**Cause.** The operator of the solve has a natural edge that prefers a level surface there: the last cells flatten between the last
soundings.

**Tried, both without success:**

| change | the plane | real charts |
| --- | --- | --- |
| exact cotangents and a free edge (Stein, Grinspun, Wardetzky & Jacobson 2018) | 0.64 -> 0.15 m | the surface runs away past the last soundings: JP44MONC turns over 30 degrees 1130 -> 100320, mean error at hidden soundings 0.62 -> 2.85 m |
| slope of the charted triangles as a condition on the edge | 0.64 -> 0.17 m | hidden soundings within noise; US5AK1NB turns over 30 degrees at the rim 31 -> 58 |

**Not tried:** the free edge with the tension kept strong outside the last soundings; a slope on the edge taken from a fit to several
soundings instead of one triangle; leaving the cells past the last soundings out of the solve.

**Done when** the plane is right to the rounding of the grid up to its rim, in a test, and on the five charts of #288 neither the hidden
soundings nor the turns at the rim are worse.
