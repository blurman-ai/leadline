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

| chart | channel/main/branch | km channel/depths/shape | isobaths crossed | sills | frame | bends over 60 | doubled | land / joins / overlap / cross / beside | climbs: isobath / over / spot / slope | false dams |
|---|---|---|---|---|---|---|---|---|---|---|
| 8T62B201 | 13/2/0 | 33.0/0.2/0.7 | 4 | 0 | 0 | 3 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 |
| 8T62BD06 | 12/1/0 | 7.5/0.0/0.0 | 3 | 0 | 0 | 6 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 |
| AU439145 | 154/128/38 | 279.9/58.2/179.7 | 250 | 0 | 0 | 168 | 0.1% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 1 / 2 | 26 |
| AU5CPT01 | 0/7/3 | 0.0/0.8/2.2 | 0 | 0 | 0 | 6 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 |
| AU5HAS01 | 13/19/7 | 8.3/2.3/8.1 | 12 | 0 | 0 | 15 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 2 |
| AU5HIN01 | 3/24/20 | 4.0/4.5/8.5 | 7 | 0 | 0 | 29 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 2 |
| GR3CFQQK | 17/64/8 | 106.0/51.8/110.5 | 27 | 0 | 0 | 64 | 0.0% | 0 / 0 / 0 / 0 / 1 | 0 / 0 / 0 / 1 | 22 |
| GR4APP12 | 7/37/4 | 15.4/29.8/30.6 | 10 | 0 | 0 | 31 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 3 |
| GR5QQK01 | 4/12/0 | 9.3/2.5/2.2 | 13 | 0 | 0 | 8 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 2 |
| GR5QQK08 | 13/60/11 | 13.8/11.1/13.9 | 25 | 0 | 0 | 54 | 0.2% | 0 / 0 / 0 / 0 / 1 | 0 / 0 / 0 / 0 | 5 |
| GR5V6K02 | 0/5/0 | 0.0/0.0/0.2 | 0 | 0 | 0 | 1 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 |
| GR5V6K03 | 1/16/3 | 8.8/4.3/3.6 | 8 | 0 | 0 | 13 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 3 |
| JP34NC8G | 33/84/36 | 121.2/49.4/249.8 | 49 | 0 | 0 | 117 | 0.5% | 0 / 0 / 0 / 0 / 2 | 0 / 0 / 0 / 2 | 9 |
| JP44MONC | 9/44/18 | 58.5/18.5/68.2 | 6 | 0 | 0 | 48 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 1 | 5 |
| JP54MONC | 0/8/1 | 0.0/0.6/1.8 | 0 | 0 | 0 | 4 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 |
| JP54MOND | 1/3/0 | 2.6/0.9/0.9 | 0 | 0 | 0 | 3 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 |
| JP54NC8H | 11/36/4 | 7.7/7.9/13.5 | 14 | 0 | 0 | 50 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 2 | 14 |
| JP54NC8J | 18/58/0 | 13.3/6.4/15.1 | 8 | 0 | 0 | 55 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 4 | 14 |
| NO3B1208 | 510/503/99 | 1822.8/153.5/1347.0 | 995 | 0 | 0 | 580 | 0.0% | 0 / 0 / 0 / 0 / 1 | 0 / 0 / 0 / 3 | 35 |
| NO5D1211 | 8/2/0 | 8.1/1.0/0.5 | 15 | 0 | 0 | 7 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 |
| NO5D1311 | 6/6/2 | 5.9/0.0/3.3 | 11 | 0 | 0 | 7 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 |
| NO5E1209 | 90/143/15 | 21.7/2.5/16.7 | 196 | 0 | 0 | 114 | 0.0% | 0 / 0 / 0 / 0 / 3 | 0 / 0 / 0 / 0 | 14 |
| RU5NTL01 | 29/22/4 | 31.5/1.3/5.1 | 23 | 0 | 2 | 32 | 0.0% | 0 / 0 / 0 / 0 / 1 | 0 / 0 / 0 / 2 | 2 |
| US3EC08M | 58/233/686 | 596.1/243.8/4570.1 | 33 | 0 | 0 | 837 | 0.0% | 0 / 0 / 0 / 0 / 3 | 0 / 0 / 0 / 3 | 22 |
| US5BALAD | 6/15/8 | 18.8/5.7/18.0 | 8 | 0 | 0 | 33 | 0.4% | 0 / 0 / 0 / 0 / 2 | 0 / 0 / 0 / 0 | 19 |
| US5BALAE | 1/4/1 | 4.6/1.2/4.0 | 0 | 0 | 0 | 6 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 |
| US5BALAF | 15/31/4 | 19.4/3.4/7.4 | 6 | 0 | 0 | 23 | 0.0% | 0 / 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 2 |

The last three columns are the independent check, `tools/check_thalwegs.py`. It shares no code with the lines: it reads the output, the chart and the chart triangulation (`expected_thalweg_probe --tin`) and
answers with exact integers and fractions. "Land": a place of a line inside land, or a way through a coast, at a vertex too. "Joins": the last point is not a vertex of the line named. "Overlap": a line
repeats a place, meets itself or shares a stretch with another. "Cross": two lines cross where neither has a vertex. "Beside": nearer to another line than a quarter of the width for longer than the width; what
is left are forks at a sharp angle. "Climbs": the chart as triangulated is shallower, by more than 0.5 m + 1 %, than the deepest place reached before, here or upstream, by its cause; see the next section.

The other columns come from `tools/audit_thalwegs.py`, which the review found too weak: it saw a coast only where a line properly crosses it, and a climb only at an isobath. On the commit reviewed
(b1fbfa0) and the one after it (e3e0e81d) the independent check finds ways over the shallow side of an isobath, stretches laid twice, and ends beside the line they name; the rhombus of the review
let a line through land, or stopped it.

What was wrong, and the rule now:

- A way that met a coast or isobath exactly at a vertex passed. Now every touch but at its own ends counts, and all edges of land are a coast in the triangulation, also where the chart draws none.
- Beside an island in water deeper than the banks the way broke off. Now an island with the same water all around is a bank at any level, if it is not wider than the water beside it (a wider one would draw a line along its shore), and a quay shorter than the shortest line closes the isobath that ends on it.
- The last stretch into a channel looked only at isobaths. Now the triangulated depth along it, and along every link of a drain, is held against the depth it starts from, and since the second review against the deepest place reached.
- Two lines over one bridge had a place each. Now a bridge has one place for all lines, also for the drains of two levels.
- An end that another channel had come to stayed open and ran back along it. Now it is closed. Loops of a way around a bank are cut.
- Lines of two drains that cross are one from there on.

The 0 m of a coast vertex says where the water ends and not how deep it is beside a steep coast: in water where nothing shallower than d is charted, and something deeper is, it counts as d, in the lines and in the
check alike. The same beside a drying height, where the coast lies above it.

Time and memory of `leadline densify`, one process at a time, before (`f79f75f7`) and after. Mean of the runs that ended with a load under 10 on 20 cores: AU439145
three before and two after, NO3B1208 two and one. Under other load the same runs took up to twice as long.

| chart | wall before, s | after | user before, s | after | lines alone, s | memory before, GB | after |
|---|---:|---:|---:|---:|---:|---:|---:|
| AU439145 | 105 | 133 | 340 | 381 | 29 to 29 | 3.10 | 3.21 |
| NO3B1208 | 136 | 152 | 596 | 617 | 19 to 19 | 3.16 | 2.68 |

Memory differs by up to 0.5 GB from run to run of one program, so the lines add nothing that can be seen: the 3 GB are the product. Most of the time of the lines is two triangulations (insertion in the constrained Delaunay, building the half edges). `tools/product_perf_gate.cpp` does not measure it.

Rules were taken out one by one: 20 of 26 turn a test in `tests/expected_thalweg_test.cpp` red. Three more turn the independent check red on NO3B1208 or JP44MONC (loops around a bank, one place for two
drains, depth along links). Three are guards that change nothing on the seven charts tried: both ends of a bad link go back to the middle, an open end does not cross its own line, a link does not cross an undrawn coast.

## Second review: does the line climb? (2026-12-25)

The review found climbs along the plain triangulation on all 12 charts it tried. True, and the old check missed them: it held a depth against isobaths met before, not against the depth reached. Every climb now has a
cause, decided exactly. On those 12 charts:

| | before | after |
|---|---:|---:|
| over a shallower isobath | 3 | 0 |
| over a shallower sounding | 1 | 0 |
| beside a shallower sounding | 15 | 1 |
| slope off a bank, no shallower sounding or isobath | 18 | 14 |
| false dam: the side joins two charted lines of one depth | 168 | 161 |

The largest excesses of the review (GR3CFQQK 272 to 200 m, NO3B1208 173 to 100 m) and its worked example (JP44MONC, 7.0 to 5.0 to 7.1 m between two isobaths of 5 m) are false dams: no isobath is crossed, and between
two banks the chart tells only that the bottom is not above them. The line is not bent to them. The largest real one was US3EC08M (23709, 153222), 32.9 to 13.0 m.

Where the real ones came from, and the rule now:

- The last stretch into a channel passed a deep sounding and ended on the middle of the channel in less water. Now a place of the channel is taken that is reached without a climb. If there is none, the line ends in the
  deep place, as before any other rise.
- The way out was found without its direction. Now a link that climbs is not taken, so the way goes round where it can.
- A branch with a hole in it joined a line in less water. Now it ends in the hole.

A slope off a bank does not stop a line. A first form of the rule let it: the line of a harbour of JP34NC8G (49031, 26139) then ended in mid-water, because one triangle joins a quay to a sounding of 20 m.

Taken out one by one, 8 of 9 rules turn a test red. One, trimming a line that a channel refuses back to its deep place, changes two charts of the three tried and turns nothing red.

**The second measure: the surface of the product of #267** (`749e6d50`, `scratch/product_tin.cpp` and `scratch/product_profile.py`), climbs over the uncertainty along the lines of 12 charts:

| chart | lines | chart: lines that climb, worst excess m | product: lines that climb, worst excess m |
|---|---:|---|---|
| 8T62B201 | 2 | 0, 0.0 | 1, 0.0 |
| AU439145 | 166 | 24, 5.9 | 25, 5.8 |
| AU5HIN01 | 44 | 2, 0.3 | 3, 0.6 |
| GR3CFQQK | 72 | 20, 68.8 | 27, 64.2 |
| GR5QQK08 | 71 | 5, 4.2 | 6, 3.5 |
| JP34NC8G | 120 | 11, 6.2 | 22, 10.9 |
| JP44MONC | 62 | 6, 2.0 | 8, 2.6 |
| NO3B1208 | 602 | 35, 70.8 | 60, 62.8 |
| NO5E1209 | 158 | 12, 15.8 | 15, 4.8 |
| RU5NTL01 | 26 | 3, 2.8 | 3, 1.1 |
| US3EC08M | 919 | 22, 2.8 | 35, 8.0 |
| US5BALAD | 23 | 10, 0.7 | 3, 0.7 |

The product does not free the lines of dams. It opens them in channels between two isobaths (#258), and most of these lines run in bays: 24 of 150 lines that climb on the chart do not on the product. Along the others it is lower than the plain
triangulation, and still a dam. Worst places: GR3CFQQK (25444, 14349) 272 to 205 m, NO3B1208 (20676, 49714) 258 to 201 m, NO3B1208 (42986, 122522) 155 to 100 m. New climbs come from hollows the product makes on one
stretch and not on the next, and at the ends in channels: NO3B1208 (34992, 35995) 186 to 121 m, US3EC08M (16449, 175151) 33 to 24 m. There the product is shallower at the middle of the channel than at the sounding beside it, a case for #265.
So this measure tells about the surface, not about the lines; opening these dams is #252.

## Known defects

- RU5NTL01 (6320, 6045) to (5940, 5620): the river line stops where the river opens into a basin, 570 m before the fairway. Left open on purpose: the best way over the charted depths goes 10.1, 12.7, 14.0,
  11.0, 10.1, so the two ends lie on both sides of a hole and a line between them would climb 3.9 m.
- AU5HIN01 (-480, 2270): the lines of the upper bay end at a depth of -0.5, the channel begins at (50, 2180). Left open on purpose: the best way between them goes over -1.4, the ground rises by 0.9 m.
- One climb beside a shallower sounding: AU439145 (5870, 48899), 33.0 to 32.0 m beside a sounding of 31 m, 0.13 m over the uncertainty.
- 20 climbs on slopes off a bank, where no shallower depth is charted, by up to 5.0 m over the uncertainty: GR3CFQQK (69281, 96887) 29.7 to 23.9 m, JP34NC8G (49031, 26139) 4.7 to 1.0 m. The chart does not decide them.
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

## 2026-12-26 — third review, and master's surface work merged

The review found an end that nobody read: NO3B1208 (34992, 35995), a place on a channel inside the triangle 100/186/100, 108 m after a sounding of 186. `ChartedLines::descent` now reads the way at its end inside a triangle too, so the last
stretch to a channel (`ChannelNet::from`) keeps to the same rule: soundings of the triangle tell of a climb, corners on charted lines do not. A place within the rounding of the grid from a side is on the side.
`check_thalwegs.py` reads every vertex of a line inside a triangle, with the cause by the corners, and reads nothing where land parts the place from a corner (JP44MONC (24143, 18964): the triangle lies across an island).

The lines of the second review under the new check on 27 charts had more climbs at soundings, the worst US3EC08M (16350, 175113), 32.6 to 20.8 m. Now, after merging `4c625654` (#261, #262, #266, #267, #268):
land 0, joins 0, overlap 0, cross 0, isobath 0, over 0, spot 1 (AU439145, 0.13 m, accepted), slope 34, false dams 199, beside 14. The place on NO3B1208 is one of the slopes: both shallow corners are on the isobath of 100 m. Slopes are
accepted: the chart does not decide them.

Test `thalweg_way_that_ends_inside_a_triangle_is_read_there_too`; it fails without the new reading.
