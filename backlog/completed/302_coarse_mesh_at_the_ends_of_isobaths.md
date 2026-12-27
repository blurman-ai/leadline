# 302 — The mesh was too coarse where a held isobath ends

- Stage: 4
- Module: INTERPOLATE
- Complexity: easy
- Filed: 2026-12-27 (author: "there are no detail points here, hence the bend")
- Relates: #288, #300, #301

Since #300 an isobath may end in the water. The seabed bends there as at a bank, but the mesh had cells of 20 m and more beside the
end, and the computed isobaths between it and the next line made a beak, (3365, 6605) and (1152, 5369) on US5AK1NB.

**Done.** Such an end is a fine place, like the top of a bank (`placesOfLineEnds`). Its cell is a third of the gap to the nearest charted
line of another depth, at least a third of the cell of a bank there. Where the gap has no room for that cell, nothing is asked. Test:
`mesh_is_finer_where_a_held_isobath_ends` (6 vertices beside the end before, 36 now).

| chart | ends | vertices | turns of 1 m isobaths over 30 / 60 / 90 degrees per km, within 40 m of the ends |
|---|---|---|---|
| US5AK1NB | 12 | 41992 -> 43204 | 4.1 / 0.6 / 0.1 -> 2.8 / 0.1 / 0.0 |
| US5VDZGF | 9 | 47045 -> 47463 | 2.7 / 0.1 / 0.1 -> 2.4 / 0.3 / 0.0 |
| NO5D1211 | 109 | 41778 -> 48897 | 3.6 / 0.3 / 0.0 -> 2.5 / 0.2 / 0.0 |
| AU5HIN01 | 20 | 46112 -> 47743 | 12.2 / 2.6 / 1.2 -> 10.8 / 2.2 / 0.9 |
| JP44MONC | 170 | 121386 -> 137748 | 10.8 / 1.9 / 0.6 -> 7.6 / 1.9 / 0.6 |

**Cost.** JP44MONC takes 3156 steps of the solver instead of 1090. Free vertices that stand more than 0.5 m out of their neighbours:
327 -> 450 on US5AK1NB, 1642 -> 1987 on US5VDZGF, 628 -> 726 on NO5D1211, 43 -> 81 on AU5HIN01, 140 -> 147 on JP44MONC: there are more
vertices at the steep ends. No new hollow or hump over 0.1 m but two old ones on JP44MONC, 8 -> 12 cm and 10 -> 12 cm.

**Tried and not taken.** The cell of a bank: the beak at (1152, 5369) stays. A third of the gap without a limit: half as many vertices again
on NO5D1211. A quarter of the cell of a bank: the solver runs out of steps on JP44MONC.
