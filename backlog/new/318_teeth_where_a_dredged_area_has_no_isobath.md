# 318 — Teeth in the computed isobaths where a dredged area has no charted isobath on its edge

- Stage: 4
- Module: INTERPOLATE
- Complexity: medium
- Filed: 2026-12-31, from the port frames of #259
- Relates: #286, #293, #303, #304

In the Cooper River below the bend (US5SC1LO, DRGARE "Range F" and "Range E", chart x 890-1350, y 1700-2570) the computed isobaths
run in teeth along the west quarter of the dredged channel and the bed beside it is uneven.

**What the chart holds.** The gap is in the ENC itself, not in the join of the two cells or in the drawing. On the west side the 9.1 m (30 ft)
`DEPCNT` ends at (916, 2474), on the corner of the dredged area, and the next piece starts at (1140, 2018): about 510 m without a charted isobath.
The 5.4 m line ends at (905, 2468) and starts again at (993, 2243). Between them the chart gives only the maintained depths of the quarters
(7.6, 11.3, 10.3 and 8.5 m from west to east) and no sounding in the west quarter; the bank beside it carries 2.1 to 4.2 m.

**What makes the teeth.** The floor of the dredged areas. The same chart without its `DRGARE` objects, same engine (branch `t/259-kink`,
688c9153), gives smooth lines there. Length of the computed isobaths in x 850-1500, y 1650-2750:

| Isobath | with DRGARE | without DRGARE |
|---|---|---|
| 21 ft | 2487 m | 2442 m |
| 24 ft | 2599 m | 2571 m |
| 27 ft | 3091 m | 2696 m |
| 33 ft | 2618 m | 1743 m |
| 36 ft | 2825 m | 1166 m |

The bed is deeper with the floor, so not all of the difference is teeth; the shape of the lines shows the rest.

**Likely mechanism, not proven.** `clampToDepare` / `clampOneFreeVertex` (`src/interpolate/tension_surface.cpp`) apply the dredged floor to one vertex
at a time, and only where the bracket of the charted lines and soundings around that vertex leaves room for it (#303). Of two neighbours one is
then held and the other is not.

**For the author.** Rule D4 says that `DRGARE` is no evidence of a depth or a landform. A repair must not break it: the floor may go, or hold in a
way that does not change from vertex to vertex, but the maintained depth must not become a charted depth.

## Acceptance

- [ ] The cause is shown on mesh vertices: which are held by the floor, which are not, and why.
- [ ] A general repair with a test that fails before it; rules C1, C2, S5, I1 before and after.
- [ ] The wide channel of #303 stays as it is (its tests and the matched frame).

## Reproduce

`tools/film/README.md` of the film repository, step 9, up to `leadline export`; for the second column delete the `DRGARE` blocks from `cooperport.chart` and export again.
