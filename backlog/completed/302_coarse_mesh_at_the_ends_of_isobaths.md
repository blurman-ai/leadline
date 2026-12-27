# 302 — The mesh was too coarse where a held isobath ends

- Stage: 4
- Module: INTERPOLATE
- Complexity: easy
- Filed: 2026-12-27 (author: "there are no detail points here, hence the bend")
- Relates: #288, #300, #301

Since #300 an isobath may end in the water. The seabed bends there as at a bank, but the mesh had cells of 20 m and more beside the
end, and the computed isobaths between it and the next line made a beak, (3365, 6605) and (1152, 5369) on US5AK1NB.

**Done.** Such an end is a fine place, like the top of a bank (`placesOfLineEnds`); so is the end of an isobath that the chart itself
breaks off in the water. Ends on the rim of the chart count for nothing. The cell is a third of the gap to the nearest charted line of
another depth, at least a third of the cell of a bank there. Where the gap has no room for that cell, nothing is asked. Test:
`mesh_is_finer_where_a_held_isobath_ends`. An ordinary sounding that lies beside such an end is in the finer cells too: the end draws
them and not the sounding (M4).

| chart | vertices | turns of 1 m isobaths over 30 / 60 / 90 degrees per km, within 40 m of the ends |
|---|---|---|
| US5AK1NB | 41992 -> 43266 | 4.5 / 0.6 / 0.2 -> 3.1 / 0.2 / 0.0 |
| US5VDZGF | 47045 -> 47601 | 2.2 / 0.1 / 0.1 -> 2.1 / 0.1 / 0.0 |
| NO5D1211 | 41778 -> 49049 | 3.7 / 0.3 / 0.0 -> 2.3 / 0.2 / 0.0 |
| AU5HIN01 | 46112 -> 47743 | 12.0 / 3.0 / 1.6 -> 10.2 / 2.3 / 0.8 |
| JP44MONC | 121386 -> 138676 | 10.5 / 2.0 / 0.6 -> 6.9 / 1.8 / 0.6 |

**Cost.** The solver takes about three times as many steps on JP44MONC (1090 -> 3156 when measured first). The gaps are found by looking at every charted side, 0.1 s for 200
ends and 50 000 sides. Free vertices that stand more than 0.5 m out of their neighbours: 327 -> 450 on US5AK1NB, 1642 -> 1985 on
US5VDZGF, 628 -> 733 on NO5D1211, 43 -> 81 on AU5HIN01, 140 -> 142 on JP44MONC: there are more vertices at the steep ends. No new hollow
or hump over 0.1 m but two old ones on JP44MONC, 8 -> 12 cm and 10 -> 12 cm. No computed isobath on land or across a charted side of
one depth.

**Tried and not taken.** The cell of a bank: the beak at (1152, 5369) stays. A third of the gap without a limit: half as many vertices again
on NO5D1211. A quarter of the cell of a bank: the solver ran out of steps on JP44MONC once.
