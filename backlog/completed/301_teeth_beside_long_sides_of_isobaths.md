# 301 — Teeth of computed isobaths beside a long side of a charted one

- Stage: 4
- Module: INTERPOLATE
- Complexity: medium
- Filed: 2026-12-27
- Relates: #288, #298, #300

Where a side of a charted isobath is much longer than the cells beside it, the triangles on it are long and thin, because the mesh
was not allowed to put a vertex on the line. Computed isobaths crossed them in a row of teeth, (6444, 6609) and (6000, 7140) on
US5AK1NB.

**Done.** Such a side gets a vertex in its middle, again and again, until its pieces are no longer than two of the cells beside it
(Ruppert 1995; Shewchuk 2002). The vertex has the depth of the line and lies on it, to one step of the integer grid. It is held like the
line, but it is no point of the chart: `originalNodes` counts the chart alone, `fixedNodes` counts both. Test:
`mesh_puts_vertices_on_a_long_side_of_an_isobath_and_leaves_it_in_place`.

**Turns of 1 m isobaths over 30 degrees** (10 m chords), #300 -> here: US5AK1NB 664 -> 639, US5VDZGF 1645 -> 1661, NO5D1211 1221 -> 1215,
AU5HIN01 877 -> 886, JP44MONC 1787 -> 1848. Free vertices that stand more than 0.5 m out: 326 -> 327, 1662 -> 1642, 617 -> 628, 42 -> 43,
145 -> 140. So the gain is in the rows of teeth, seen on the maps, and not in the count over a chart.

**Cost.** 2 to 10 % more fixed vertices; 3 to 9 s more of processor time on four of the charts, on a busy machine (#247).

**Left.** The beak at (3330, 6600) and the corner at (1152, 5369) on US5AK1NB have another cause.
