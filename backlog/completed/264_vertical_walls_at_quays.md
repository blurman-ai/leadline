# 264 — A quay is a vertical wall: full depth right up to it

- Stage: 2 / 4
- Module: CDT / INTERPOLATE / CONTOUR / EXPORT
- Complexity: hard; split it into tickets once the first box is done
- Filed: 2026-12-25 (found by #261); widened 2026-12-28 on the author's word (#303)
- Relates: #261, #263, #291, #303, #054, BRIEF section 6 stages 2 and 3

**The author, 2026-12-28:** a quay is a vertical wall and has laws of its own. The bottom beside it is deepened to the dredged depth.

## What is wrong

A wall vertex has one depth: the height of the top (`wallDryDepth`; 3 m above datum where the chart gives none). So the face from the wall
to the first vertex in the water is a slope that nobody charted.

1. Shoal at the berth. Scene of `tension_surface_p4_harbour_quay_wall_berth`, dredged to 12 m, section x = 150 between two soundings:

| From the wall, m | Depth now, m | Should be, m |
|---|---|---|
| 2 | 1.7 | 12 |
| 6 | 7.1 | 12 |
| 10 | 10.8 | 12 |

   The test passes, because it looks only at mesh vertices more than 10 m from the wall.
2. False isobaths. Sliced, the slope gives five isobaths side by side along the wall and zigzags between soundings: RU5NTL01
   (4100..4500, 4200..4800). #261 keeps isobaths off faces with a corner on a quay, so they end one face short of the wall.

BRIEF stage 2 asks for walls as constrained edges with doubled vertices, top and foot, and stage 3 for isobaths that run along the wall.
The product does not do it. `src/geomorph/wall_zdouble.*` (#054) gives a wall vertex a depth on each side, but only when a surface is
read, not in the solved mesh. Begin by finding out whether it can be used.

## What to do

- A quay gets a top and a foot on the same line. The dry side goes to the top, the wet side to the foot, and the face between is vertical.
- The depth of the foot, in this order: the depth of the dredged area at the wall (DRGARE, DRVAL1); else the charted depths next to it
  (soundings, least depth of the depth area). A shallower sounding at the wall wins. It is a computed depth and marked so.
- Only true vertical walls: `WALL QUAY` of the chart file (CATSLC 4, 5, 6). A natural shore and a stone slope keep their slope.
- Where no depth is known beside the wall, say so; do not invent one.

## Acceptance

[Implementation and validation report](../../reports/264_VERTICAL_QUAYS.md). Closed 2026-12-30. The author moved the
visual criterion for isobaths at real quays to [#311](../new/311_isobaths_at_real_quays.md) (DECISIONS 2026-12-30).

- [x] First: list which steps take a wall vertex with one depth (mesh, solver, isobaths, router, confidence, GLB, web), and the plan.
- [x] A test fails now and passes then: in the scene above the depth is 12 m or more at 2, 6 and 10 m from the wall, between soundings too.
- Moved to #311, not met here: isobaths come up to the wall or run along it, no bundle and no zigzag at RU5NTL01 and
  8T62B201.
- [x] The wall is vertical in the GLB; matched pictures before and after.
- [x] No edge and no depth passes through the wall; piers with water on both sides have a foot on each side.
- [x] Charted soundings and isobaths exact (D1). Natural shores as they were.
- [x] Hidden soundings within one face of a quay are met no worse than now; hold-out run and written down (J5).

## Earlier notes

**Note from #263 (2026-12-25):** On bare `LNDARE ∩ DEPARE` shore edges without `WALL`, setting the vertex foot depth to `max(0, DRVAL1)` of the adjacent `DEPARE`/`DRGARE` (shallowest across shared areas; shallower sounding wins) removed the fake port-wall stacks on `JP44MONC` and `RU5NTL01` and fixed the `#161` regressions on `GR3CFQQK__GR5QQK08` (`1.0246 → 0.9967`) and `AU439145__AU5HAS01` (`1.0233 → 1.0148`). The same rule may apply to known `WALL QUAY` edges if confirmed. Known limit: where a `WALL` partially overlaps a `LAND` edge (e.g. `(0,0)-(5,0)` on `(0,0)-(10,0)`), the uncovered tail stays unconstrained and is counted in `partial-shore` (0 on all 29 charts).
