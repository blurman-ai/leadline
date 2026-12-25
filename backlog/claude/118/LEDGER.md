# 118 — ledger

## 2026-12-24 — what the older branches gave, and what was kept

Read: `bb/118-fixes-after-review-savant-thr_eiyqb929nj`, `bb/118-expected-thalwegs-savant-thr_c9hdw5ntfi`, their reviews, and the decisions on `t/254-shore-boundary`.
Not ported: about 4700 lines that build an axis per compartment of #119 and then repair it case by case. The author's rule is another construction: the flat region and its skeleton, from the
head out to the first triangle with depth. Its own ticket counts 25 / 605 / 1149 bends over 60 degrees on AU5HIN01 / GR4APP12 / NO3B1208 and 0 / 297 / 2193 crossed isobaths.
Kept as ideas: every stretch says what tells it; no two lines beside each other.

## 2026-12-25 — result

`src/geomorph/`: `flat_drain` (flat water and the way down), `channel_net` (one network of channel middles), `expected_thalweg` (lines), `charted_lines`, `water_faces`, `channel_middle` (moved out of
`channel_bed`, same line as the bed). Product output `<out>.iso.thalwegs`, on by default for `tension`.

`.iso` (but for the version in META) and `.iso.channels` are byte-identical to master `f79f75f` on all 27 charts.

`tools/audit_thalwegs.py` over `tools/expected_thalweg_probe` (same lines as the product):

| chart | channel/main/branch | km channel/depths/shape | coast crossed | isobaths crossed | climbs | sills | frame | bends over 60 | doubled | independent check |
|---|---|---|---|---|---|---|---|---|---|---|
| 8T62B201 | 13/2/0 | 33.0/0.2/0.7 | 0 | 4 | 0 | 0 | 0 | 3 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| 8T62BD06 | 12/1/0 | 7.5/0.0/0.0 | 0 | 3 | 0 | 0 | 0 | 6 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| AU439145 | 154/129/41 | 279.9/57.5/184.6 | 0 | 250 | 0 | 0 | 0 | 170 | 0.1% | 0 / 0 / 0 / 0 / 0 / 0 |
| AU5CPT01 | 0/7/4 | 0.0/0.4/2.6 | 0 | 0 | 0 | 0 | 0 | 11 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| AU5HAS01 | 13/20/7 | 8.3/2.4/8.2 | 0 | 12 | 0 | 0 | 0 | 14 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| AU5HIN01 | 3/24/20 | 4.0/4.7/8.5 | 0 | 7 | 0 | 0 | 0 | 29 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| GR3CFQQK | 17/65/8 | 106.0/45.5/109.5 | 0 | 27 | 0 | 0 | 0 | 66 | 0.0% | 0 / 0 / 0 / 0 / 0 / 1 |
| GR4APP12 | 7/36/3 | 15.4/19.2/28.9 | 0 | 10 | 0 | 0 | 0 | 27 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| GR5QQK01 | 4/12/0 | 9.3/2.5/2.2 | 0 | 13 | 0 | 0 | 0 | 8 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| GR5QQK08 | 13/59/13 | 13.8/10.5/13.6 | 0 | 25 | 0 | 0 | 0 | 55 | 0.1% | 0 / 0 / 0 / 0 / 0 / 0 |
| GR5V6K02 | 0/5/0 | 0.0/0.0/0.2 | 0 | 0 | 0 | 0 | 0 | 1 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| GR5V6K03 | 1/16/3 | 8.8/4.3/3.6 | 0 | 8 | 0 | 0 | 0 | 13 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| JP34NC8G | 33/86/38 | 121.2/46.1/260.8 | 0 | 49 | 0 | 0 | 0 | 118 | 0.4% | 0 / 0 / 0 / 0 / 0 / 2 |
| JP44MONC | 9/44/17 | 58.5/17.5/68.0 | 0 | 6 | 0 | 0 | 0 | 46 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| JP54MONC | 0/7/1 | 0.0/0.6/1.7 | 0 | 0 | 0 | 0 | 0 | 3 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| JP54MOND | 1/3/0 | 2.6/0.9/0.9 | 0 | 0 | 0 | 0 | 0 | 3 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| JP54NC8H | 11/36/5 | 7.7/6.9/13.1 | 0 | 14 | 0 | 0 | 0 | 49 | 0.2% | 0 / 0 / 0 / 0 / 0 / 0 |
| JP54NC8J | 18/59/1 | 13.3/8.1/15.2 | 0 | 8 | 0 | 0 | 0 | 54 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| NO3B1208 | 510/506/97 | 1822.8/153.1/1349.0 | 0 | 994 | 0 | 0 | 0 | 577 | 0.0% | 0 / 0 / 0 / 0 / 0 / 1 |
| NO5D1211 | 8/2/0 | 8.1/1.0/0.5 | 0 | 15 | 0 | 0 | 0 | 7 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| NO5D1311 | 6/6/2 | 5.9/0.0/3.3 | 0 | 11 | 0 | 0 | 0 | 7 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| NO5E1209 | 90/144/15 | 21.7/2.6/16.9 | 0 | 196 | 0 | 0 | 0 | 115 | 0.0% | 0 / 0 / 0 / 0 / 0 / 3 |
| RU5NTL01 | 29/23/3 | 31.5/1.4/5.4 | 0 | 23 | 0 | 0 | 2 | 32 | 0.0% | 0 / 0 / 0 / 0 / 0 / 1 |
| US3EC08M | 58/235/685 | 596.1/242.2/4579.7 | 0 | 33 | 1 | 0 | 0 | 835 | 0.0% | 0 / 0 / 0 / 0 / 0 / 3 |
| US5BALAD | 6/15/8 | 18.8/5.7/18.0 | 0 | 8 | 0 | 0 | 0 | 33 | 0.4% | 0 / 0 / 0 / 0 / 0 / 2 |
| US5BALAE | 1/4/1 | 4.6/1.2/4.0 | 0 | 0 | 0 | 0 | 0 | 6 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |
| US5BALAF | 15/31/4 | 19.4/3.3/7.4 | 0 | 6 | 0 | 0 | 0 | 22 | 0.0% | 0 / 0 / 0 / 0 / 0 / 0 |

"Independent check": `tools/check_thalwegs.py`, land / up / joins / overlap / cross / beside. It shares no code with the lines: it reads the output, the chart and the chart triangulation
(`expected_thalweg_probe --tin`) and answers with exact integers and fractions. "Land": a place of a line inside land, or a way through a coast, at a vertex too. "Up": the chart as triangulated is shallower,
by more than 0.5 m + 1 %, than an isobath met before. "Joins": the last point is not a vertex of the line named. "Overlap": a line repeats a place, meets itself or shares a stretch with another. "Cross": two
lines cross where neither has a vertex. "Beside": nearer to another line than a quarter of the width for longer than the width; what is left are forks at a sharp angle.

The other columns come from `tools/audit_thalwegs.py`, which the review found too weak: it saw a coast only where a line properly crosses it, and a climb only at an isobath. On the commit reviewed
(b1fbfa0) and the one after it (e3e0e81d) the independent check finds ways over the shallow side of an isobath, stretches laid twice, and ends beside the line they name; the rhombus of the review
let a line through land, or stopped it.

What was wrong, and the rule now:

- A way that met a coast or isobath exactly at a vertex passed. Now every touch but at its own ends counts, and all edges of land are a coast in the triangulation, also where the chart draws none.
- Beside an island in water deeper than the banks the way broke off. Now an island with the same water all around is a bank at any level, if it is not wider than the water beside it (a wider one would draw a line along its shore), and a quay shorter than the shortest line closes the isobath that ends on it.
- The last stretch into a channel looked only at isobaths. Now the triangulated depth along it, and along every link of a drain, may not be shallower than the depth it starts from.
- Two lines over one bridge had a place each. Now a bridge has one place for all lines, also for the drains of two levels.
- An end that another channel had come to stayed open and ran back along it. Now it is closed. Loops of a way around a bank are cut.
- Lines of two drains that cross are one from there on.

The 0 m of a coast vertex says where the water ends and not how deep it is beside a steep coast: in water where nothing shallower than d is charted, and something deeper is, it counts as d, in the lines and in the
check alike.

Time of the lines alone: under 1 s on small charts, 1 to 10 s on the middle ones, 15 to 30 s (45 s with four runs side by side) on AU439145, NO3B1208 and US3EC08M. That is up to three times the time before the review: a second triangulation with the edges of
land, and the depth along every link. `tools/product_perf_gate.cpp` does not measure it.

Rules were taken out one by one: 20 of 26 turn a test in `tests/expected_thalweg_test.cpp` red. Three more turn the independent check red on NO3B1208 or JP44MONC (loops around a bank, one place for two
drains, depth along links). Three are guards that change nothing on the seven charts tried: both ends of a bad link go back to the middle, an open end does not cross its own line, a link does not cross an undrawn coast.

## Known defects

- RU5NTL01 (6320, 6045) to (5940, 5620): the river line stops where the river opens into a basin, 570 m before the fairway. Left open on purpose: the best way over the charted depths goes 10.1, 12.7, 14.0,
  11.0, 10.1, so the two ends lie on both sides of a hole and a line between them would climb 3.9 m.
- AU5HIN01 (-480, 2270): the lines of the upper bay end at a depth of -0.5, the channel begins at (50, 2180). Left open on purpose: the best way between them goes over -1.4, the ground rises by 0.9 m.
- US3EC08M (44606, 121456): the one climb in the table. The line goes by a corner of the 0 m isobath of an islet, after a branch of it has met the 0 m isobath of the next islet: 0 m after 0 m, in water of 0.3 to 0.6 m.
- RU5NTL01 (3725, 4490) and (3940, 4846): "frame 2" in the table is no line on the edge of the chart. Two short lines, 95 and 185 m, lead out of docks between piers, where a side of a depth area is shared with nothing.
- RU5NTL01 (3970, 7640): the canal line begins 230 m below its head.
- AU5HIN01 (2100 to 2450, 3000 to 3400): two bays, north and south of the shoal, still have a line each. They do not meet.
- Sharp turns where the line goes from sounding to sounding in open water.
- Near the edge of the chart a bay whose only way out is cut by the edge gets no line.
- Straits without isobaths and without a head get no line.
- `.iso.channels` (#238) stays: outputs of #238 rest on it. It is evidence of a trough in the TIN, not a line to draw.

## What #252 would need

Depths on the lines: nothing is known on a stretch of source `Shape` but that the bottom is not above its banks. DEST (eq. 1) gives a slope from the bank level at the head to the first charted
depth. In leadline that can only be a soft target like the bed of #258, never a fixed depth. The nodes must go into the mesh along the line, else edges from bank to bank stay. It changes depths, so
it needs the hold-out gate of #161, and it can close a new isobath around a bay: count these.
