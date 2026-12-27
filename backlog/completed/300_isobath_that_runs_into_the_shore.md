# 300 — An isobath that runs into the shore held a slope as if it were a line

- Stage: 4
- Module: INTERPOLATE
- Complexity: easy
- Filed: 2026-12-27
- Relates: #292, #293, #230, #298

The last side of an isobath that ends on the shore has the depth of the isobath at one end and 0 m at the other (15 sides on
US5AK1NB, up to 125 m long). It was held in the mesh like a line of one depth, and every shallower isobath made a tooth where it
crossed it.

**Done.** The floor no longer holds such a side (`withoutSlopedLines`); its vertices keep their depths, and the classifier still sees
the line, so a channel does not pass through it. Test: `tension_surface_holds_no_side_with_two_depths`.

The same goes for an isobath that ends in a vertex of another one, 2 m in 5 m for instance: the levels between have to cross that side.
Sides to 0 m / between two isobaths: US5AK1NB 15 / 0, US5VDZGF 6 / 4, NO5D1211 139 / 28, AU5HIN01 45 / 12, JP44MONC 90 / 85. On
these charts no computed isobath crosses a side of a charted isobath of one depth, none lies on land, none ends in open water. JP44MONC
has two new hollows, 49 mm at (2692, 8581) and 22 mm at (533, 15566); its worst one, 0.13 m, is as before.

**Tried and not taken.** The side held at the depth of the isobath up to 1 m from the shore: all shallower isobaths are squeezed into one
wedge, turns near the shore on US5AK1NB 170 -> 245.

**Turns of 1 m isobaths over 30 degrees** (10 m chords), #298 -> here: US5AK1NB 666 -> 664, US5VDZGF 1654 -> 1645, NO5D1211 1198 -> 1221,
AU5HIN01 875 -> 877, JP44MONC 1927 -> 1787. Free vertices that stand more than 0.5 m out: 327 -> 326, 1660 -> 1662, 618 -> 617,
38 -> 42, 145 -> 145.

**Left.** Where the side is a few metres or less, (6045, 4685) and (6657, 6470) on US5AK1NB, isobaths still meet in one point.
