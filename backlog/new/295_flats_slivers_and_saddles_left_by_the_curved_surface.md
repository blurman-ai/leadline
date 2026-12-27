# 295 — What the curved surface still draws badly: a sliver ring, saddles, a flat floor, a beak

- Stage: 4
- Module: INTERPOLATE / CONTOURS
- Complexity: medium
- Filed: 2026-12-26 (from #288)
- Relates: #288, #271, #280, #294
- Rules: D3 of `docs/SURFACE_RULES.md`

Seen on the maps of #288. Places are metres from the corner of the chart.

1. **JP44MONC, near (32250, 9300):** a thin ring like a splinter in the 28 m isobath, with a turn of 180 degrees.
2. **Saddles on a level.** Turns of 1 m isobaths over 30 degrees (10 m chords) within 30 m of a saddle, master -> #288:
   JP44MONC 73 -> 167, AU5HIN01 20 -> 82, NO5D1211 17 -> 28; US5AK1NB does not get worse (27 -> 19). First question: are these true
   saddles of the seabed that more vertices now show, or ripples of the solve that happen to lie on a whole metre?
3. **NO5D1211, basin near (250, 1050):** the floor lies at exactly 50 m, so the 50 m isobath draws the outline of the flat.
4. **NO5D1211, near (870, 3530):** isobaths run into a beak at the edge of the data. Perhaps the same cause as #294.
5. **JP44MONC, dredged areas:** the limiter fills hollows, and a few vertices end up shallower than the charted least depth
   (2 vertices, at most 0.74 m; on master 1 vertex, 0.45 m).

**Done when** each of the five is explained with a map; those that are faults are repaired by a general rule, with no constant for one
chart, and the count of point 2 is not above master where the saddle is not in the data.
