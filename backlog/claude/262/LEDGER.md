# 262 — ledger

## 2026-12-25 — what held the bed up, and how far down it may go

| Fault | Cause | Rule now |
|---|---|---|
| bed cut at 9.1 m, US5VA1WE (1569, 2290), soundings 13.4 and 12.4 m | the solve is clamped to DRVAL1..DRVAL2 of the depth area | a bound that a sounding inside the area breaks moves to that sounding |
| slot with teeth, US5VA1VG (3750, 6200); sill, US5VA1WE (1270, 1235) | a free node may not leave the levels its first depth lies between, and that depth came from triangles the bed had cut | the node takes its first depth from the triangulation of the chart with its beds |
| 15.4 m beside a sounding of 14.0, US5VA1VF (2303, 4246); 14.2 beside 13.4, US5VA1WE | without the clamp the spline overshoots beside a charted sounding | a bed node is no deeper than the deepest sounding near it, the limit its target always had |
| new ridge of 56 m across a bay, JP34NC8G (61432, 23674) | the bed turns edges of the water beside it too | the node keeps the deeper of its two depths: a bed opens a dam and builds none |

The last two were made by the first two and found on the maps and in the list of the deepest changes, not in the table of errors. Product before is `4f7511f5`.

**Hidden soundings**, mean error in metres (rule of #254: no scored point stays in the chart). Charts without a change are left out.

| Chart | n | before | after |
|---|---:|---:|---:|
| US5VA1VG | 54 | 1.924 | 1.476 |
| US5VA1WE | 103 | 1.330 | 1.139 |
| US5VA1VF | 52 | 0.935 | 0.809 |
| NO5D1311 | 73 | 3.046 | 2.912 |
| US5BALAE | 23 | 0.851 | 0.764 |
| US5BALAF | 219 | 0.300 | 0.295 |
| JP54MOND | 31 | 0.710 | 0.705 |
| AU5HAS01 | 48 | 1.106 | 1.103 |
| JP44MONC | 420 | 0.843 | 0.840 |
| AU5HIN01 | 38 | 0.894 | 0.895 |

No chart is worse by more than 0.001 m. Wall-to-wall edges are the same on every chart (RU5NTL01 2, US5BALAF 2, US5VA1WE 1, the rest 0).

## The unsafe side: deeper than the product by more than 1 m

The mesh is the same before and after, so the vertices give the exact largest change. A vertex is carried if water no shallower than itself joins it to a charted sounding at least as deep. "Short" is how
much shallower the water gets on the best way to the first sounding.

| Chart | vertices | area, ha | carried | short by more than 1 m | worst |
|---|---:|---:|---:|---:|---|
| US5VA1WE | 222 | 14.3 | 146 | 10 | 1.75 m at (1610, 2155), 12.4 m between soundings |
| US5VA1VG | 140 | 33.4 | 128 | 1 | 1.17 m at (3712, 6359), 14.0 m |
| US5HPWCM | 92 | 19.2 | 89 | 1 | 1.14 m at (929, 2815), 24.2 m |
| US5VA1VF | 63 | 5.4 | 46 | 0 | 0.91 m |
| AU5HAS01 | 12 | 0.8 | 11 | 0 | 0.47 m |
| JP34NC8G | 645 | 860 | 610 | 19 | 7.22 m at (62188, 17258), 40.5 m beside 48 |
| US3EC08M | 102 | 1040 | 84 | 6 | 3.20 m at (23588, 266918): 14.1 m between 10.9 and 11.2 |
| GR4APP12 | 133 | 78 | 128 | 4 | 2.31 m at (22941, 31249), 68.4 m |
| GR3CFQQK | 42 | 58 | 42 | 0 | |
| AU439145 | 59 | 31.8 | 51 | 0 | 0.97 m |
| JP54NC8J | 8 | 1.5 | 6 | 1 | 2.78 m at (13125, 9394), 36 m |
| JP44MONC, NO5D1311, NO5E1209, GR5V6K03, GR5QQK01, AU5HIN01 | 42 | 37 | 42 | 0 | |

NO5D1311 has the largest change of these, 51 m at (2512, 44996): the area says 200 to 300 m, the sounding inside says 381. The other charts have no vertex 1 m deeper. NO3B1208 (scale of the whole coast,
886 vertices) was looked at on the map and in the hold-out gate only.

The place on US3EC08M is a real loss: DRVAL2 had hidden a dive of the spline in open water. That is #267, and the place is listed there.

**Hidden soundings met too deep by more than 1 m:** 370 -> 373 of 6311 (US5VA1WE 10 -> 12, US5VA1VF 2 -> 3). Too shallow by more than 1 m: 2146 -> 2133.

## Corpus and gate

32 charts: `dangling_interior_ends = 0`, `isobath_on_land = 0`. Hold-out gate of 12 pairs, [against the plain TIN](holdout/against_naive.md) and [against the product](holdout/against_product.md): shape
0.921 with the interval 0.833 to 0.991, rule MET; against the product 0.9991 (0.9967 to 1.0015), worst cell of depth 1.0007. No rule was chosen by it. The survey H13770 was not opened.

Every new test fails without its change: `depare_index_moves_the_bound_to_the_sounding_that_breaks_it`, `channel_bed_is_not_held_up_by_a_depth_area_that_the_soundings_break`,
`channel_bed_frees_the_nodes_beside_it_from_the_levels_of_the_dam`, `channel_bed_is_no_deeper_than_the_soundings_near_it`, `channel_bed_opens_a_dam_and_builds_none`.
