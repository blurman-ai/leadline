# 285 — A main line ends in open water where the chart edge cuts its bank

- Stage: 4
- Module: GEOMORPH
- Complexity: medium
- Filed: 2026-12-26 (demo frame of Lituya Bay)
- Relates: #118, #255, #281
- Parked: 2026-12-26. Try the piece of chart edge in the channel outline (Hu et al. 2024) first; it can move beds.

On US5AK1NB the main line stops at (8023, 6588), about 670 m before the chart edge, over 141 m of water. The south bank is cut by the edge there. A channel ends on the straight line between the ends of its two banks. Where one bank is cut by the edge and the other ends earlier, that line runs askew and the middle stops short of the edge.

**How often** (27 charts and US5AK1NB, lines of #281). Of the free ends of main lines 57 lie at a mouth with one or both banks cut by the edge. In 47 the gap to the edge is below 1 % of the chart's length and is not seen. In 10, on 9 charts, it is larger; above 3 % only in 4: US5AK1NB (two), GR5QQK01, JP54MOND.

**Literature.** The edge of the data is a valid way out for flow (Garbrecht & Martz 1997; Priority-Flood, Barnes, Lehman & Mulla 2014, arXiv:1511.04463). A contour open only because it leaves the map tells nothing about what lies beyond (Rowland 1955). Hu et al. (2024) close regions with the edge of the DEM. None says how a centre line goes on to the edge.

**Tried, not kept** (prototype, no product code):

- Priority-Flood over the chart triangles from the edge: it looks for the deepest way out of the whole chart and leaves by the far side of it. With exits only near the mouth it zigzags between equal soundings on a flat floor (US5AK1NB: 2856 m of way for a gap of 674 m).
- Straight on to the visible place on the edge with the least climb, the shorter way if equal. Of the 10 ends it goes on in the direction of the line (within 45 degrees) in 3. In the other 7 it turns by 47 to 123 degrees and makes a corner at the mouth.
  - US5AK1NB: 869 m, turn 4 degrees, past a sounding of 143 m to one of 141 m on the edge. The triangles climb by 5.7 m on the way, because they lean on shallower soundings to the south, so a strict "no climbing" stops it after 152 m.
  - GR5QQK01: 942 m, turn 24 degrees, no climb, but 12 of 38 soundings near it are deeper, by up to 3 m: the deep water is farther north.
  - JP54MOND: 207 m, turn 15 degrees; the triangles end after 150 m, and one sounding lies nearby.

**Not tried:** taking the piece of the edge between the cut bank and the other one into the ring of the channel, as Hu et al. do, so that the middle itself runs to the edge. This changes the bed (#258) too unless only the line uses it.

**Done when** the line reaches the edge on US5AK1NB and GR5QQK01 through the deepest charted water, marked as open, no other line gets a corner at its mouth, and the surface is unchanged.
