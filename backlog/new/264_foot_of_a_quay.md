# 264 — Depth at the foot of a quay

- Stage: 4
- Module: CDT / CONTOUR
- Complexity: hard
- Filed: 2026-12-25 (found by #261)
- Relates: #261, BRIEF §6 stage 2 (walls with two depths)

A quay vertex holds the height of the top of the wall (3 m above datum where the chart gives none). A face from there to the first sounding is a slope from -3 m to, say, 11 m that nobody charted.
Sliced, it gives five isobaths side by side along the wall and zigzags between soundings: RU5NTL01 (4100..4500, 4200..4800). #261 therefore keeps isobaths off faces with a corner on a quay, as
before, and they end one face short of the wall.

BRIEF asks for walls with two depths, top and foot. The foot is not charted; the soundings next to the quay are the only evidence.

**Done when** isobaths reach a quay without a false slope at RU5NTL01 and 8T62B201, and hidden soundings within one face of a quay are met no worse than now.

**Note from #263 (2026-12-25):** On bare `LNDARE ∩ DEPARE` shore edges without `WALL`, setting the vertex foot depth to `max(0, DRVAL1)` of the adjacent `DEPARE`/`DRGARE` (shallowest across shared areas; shallower sounding wins) removed the fake port-wall stacks on `JP44MONC` and `RU5NTL01` and fixed the `#161` regressions on `GR3CFQQK__GR5QQK08` (`1.0246 → 0.9967`) and `AU439145__AU5HAS01` (`1.0233 → 1.0148`). The same rule may apply to known `WALL QUAY` edges if confirmed. Known limit: where a `WALL` partially overlaps a `LAND` edge (e.g. `(0,0)-(5,0)` on `(0,0)-(10,0)`), the uncovered tail stays unconstrained and is counted in `partial-shore` (0 on all 29 charts).

**The author, 2026-12-28 (#303):** a quay is a vertical wall and has laws of its own; the bottom beside it is deepened to the dredged depth.
The product does this only in part: in the scene of `tension_surface_p4_harbour_quay_wall_berth`, dredged to 12 m, the depth between two
soundings is 1.7 m at 2 m from the wall, 7.1 m at 6 m and 10.8 m at 10 m. The bottom should stand at its depth up to the wall.
