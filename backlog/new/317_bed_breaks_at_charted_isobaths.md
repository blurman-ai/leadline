# 317 — The bed breaks at every charted isobath

- Stage: 4
- Module: INTERPOLATE / CURVED SURFACE
- Complexity: medium
- Filed and started: 2026-12-31, the author's comment on frame 7 of the third storyboard (#259): "the break is too sharp"
- Relates: #259, #288, #298, #195
- Rules: S1, D1, D3 and I1 of `docs/SURFACE_RULES.md`

## Fault

Lituya Bay (US5AK1NB), from the sounding 3.2 m at (2512, 5661) to 38.4 m at (2644, 5527): the slope is 0.78 above and 0.16 below one point.
The point is the charted 18.2 m isobath, 11 m behind the 9.1 m one; the frame left its mark out because it stood close to the next.
The chart asks for a bend there and not for a break. The engine made the break:

1. `curveTin` gave a vertex on a charted line one slope for each side (#288).
2. The solve holds every charted line as a hinge, so the two sides do not feel each other (P1, `navierContours`).

It is everywhere: at 40 % of the places tried on the charted isobaths of US5AK1NB the slopes 1 m to either side differ by more than half of the
larger one, at 74 % on US5LMOEE. The path, a coarse triangle, the depth band and P2, P8, L6 are not the cause: with each of them off the corner stays.

## Repair

One slope across a charted isobath with water on both sides (`level_line_slope.*`), that of a monotone cubic through the vertex (Fritsch &
Butland 1984), at most three times the gentler side. No vertex moves. Shores, quays, ends and junctions of lines stay as they were.

It showed a gap: where a charted line ends, its level did not bound the faces beside it, and a test had passed by luck. Now it does.

**Not taken: the solve without hinges.** Smoother still, but it brings back 8 ft of the false trough of 16 ft at (2540, 5440), moves half of
all depths, and gives 3 pits for 1 on US5AK1NB and on US5LMOEE.

## Result

Numbers for five charts, the hold-out and the cost: `DECISIONS.md`, #317. Tests: `curved_tin_does_not_break_at_a_charted_isobath` (3.50 m over a
cell before, 0.00 after), `curved_tin_leaves_the_slope_at_a_shore_to_the_water`.

- [x] charted points exact, vertices unchanged, no new pit or hump on five charts, depths between the charted levels
- [x] fewer isobath turns over 90 degrees on every chart measured
- [ ] turns of 30 to 60 degrees grow by 12 % on US4AK5IP and 10 % on US4AK5RJ, in steep fjords
- [ ] the author's look
