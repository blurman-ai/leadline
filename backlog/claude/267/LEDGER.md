# 267 — ledger

## 2026-12-25 — hollows and humps that no charted depth lies in

**The check** does not use the code of the limiter. Vertices enter from the deepest; joined ones make a hollow; the first charted vertex closes it, and the excess of a vertex is its depth past that rim. Humps are the same upside
down. Every edge of the finished mesh counts, also over land. 31 charts, product of #262 (`1606a8ce`) before.

Vertices by excess, in metres:

| Kind | >0.1 | >0.25 | >0.5 | >1 | >2 | >5 | places >0.5 m | ha |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| hollow, open water, before | 5378 | 4015 | 3152 | 2176 | 1418 | 655 | 425 | 9464 |
| hollow, open water, **after** | 7 | 3 | 2 | 0 | 0 | 0 | 2 | 16 |
| hump, open water, before | 2670 | 1819 | 1065 | 602 | 360 | 170 | 172 | 6228 |
| hump, open water, **after** | 2 | 0 | 0 | 0 | 0 | 0 | 0 | 0 |
| hollow with a bed in it, before | 2430 | 1797 | 1275 | 945 | 703 | 489 | 214 | 5739 |
| hollow with a bed in it, after | 2348 | 1721 | 1226 | 840 | 607 | 371 | 209 | 5500 |
| hollow inside a line, before | 816 | 727 | 635 | 513 | 448 | 377 | 41 | 1201 |
| hollow inside a line, after | 839 | 737 | 636 | 513 | 448 | 377 | 42 | 1223 |
| hump inside a line, before | 195 | 107 | 62 | 18 | 8 | 7 | 12 | 369 |
| hump inside a line, after | 223 | 121 | 67 | 20 | 8 | 7 | 14 | 415 |

The beds are kept on purpose. Of their vertices past 1 m 574 of 840 are on NO3B1208 (#269); on JP34NC8G 59 became 88, for the dive beside the bed is gone and the bed is seen alone. Water inside a line past its level is what the chart
says; 429 of 513 are on NO3B1208, where the dome goes to the next level, 50 m (#270). The largest leftover in open water is 0.9 m, US5BALAF (4172, 325).

**The named places.** JP54NC8H (12000, 15700), US3EC08M (23588, 266918), JP54NC8J (15921, 6885: 198.1 -> 59.6 m) and GR4APP12 are repaired. JP34NC8G (62188, 17258) is not a dive: the bed at 46.7 m runs 260 m from a
sounding of 48.0. JP34NC8G (59000, 22000): the zigzag bundle was the wall of a dive to 68.7 m. The dive is gone and the bundle is spread over the slope between the soundings of 55 and 31 m; a weak step is left.

## Largest changes on every chart

Vertices moved by more than 0.1, 1 and 5 m; the place that got shallower most, and the one that got deeper most (a false hump). No charted depth moved. Beds moved only by rule 5 of #262.

| Chart | >0.1 | >1 | >5 | shallower | deeper |
|---|---:|---:|---:|---|---|
| 8T62B201 | 581 | 94 | 5 | (4351,14011) 20.1->8.2 | (371,13429) 1.9->3.0 |
| AU439145 | 792 | 165 | 0 | (24273,75102) 9.2->5.0 | (5344,51201) 24.0->28.6 |
| AU5CPT01 | 308 | 57 | 0 | (796,100) 15.0->11.8 | (1475,1689) 10.0->12.8 |
| AU5HAS01 | 795 | 129 | 0 | (4087,1337) 14.5->10.8 | (3876,4377) 11.0->13.4 |
| AU5HIN01 | 76 | 5 | 0 | (2820,384) 9.3->7.6 | (2971,736) 5.4->6.8 |
| GR3CFQQK | 3911 | 2382 | 745 | (1105,65983) 359.4->280.4 | (26590,13624) 54.0->72.1 |
| GR4APP12 | 3005 | 2220 | 939 | (28836,36611) 185.3->158.4 | (26000,48212) 200.0->384.9 |
| GR5QQK01 | 2972 | 760 | 39 | (7197,91) 100.0->74.4 | (128,2654) 83.1->87.2 |
| GR5QQK08 | 2818 | 919 | 192 | (3999,176) 100.0->77.6 | (3601,68) 50.0->70.3 |
| GR5V6K02 | 261 | 99 | 42 | (1151,174) 100.0->75.2 | (998,263) 70.7->74.0 |
| GR5V6K03 | 3746 | 2186 | 536 | (7399,13420) 237.7->216.5 | (5849,13420) 100.0->155.5 |
| JP34NC8G | 7252 | 4439 | 1610 | (41558,8768) 76.3->38.4 | (57618,22206) 20.0->33.1 |
| JP44MONC | 3446 | 423 | 0 | (3043,5804) 14.7->11.9 | (6369,21105) 5.0->9.4 |
| JP54MONC | 448 | 55 | 0 | (12568,2231) 9.7->7.4 | (12768,651) 5.7->8.2 |
| JP54MOND | 836 | 120 | 0 | (104,1561) 11.8->10.5 | (1023,3251) 6.2->8.3 |
| JP54NC8H | 13640 | 6330 | 1350 | (10678,18317) 58.9->41.1 | (14693,4983) 5.0->24.3 |
| JP54NC8J | 19595 | 7778 | 1349 | (15921,6885) 198.1->59.6 | (15874,11908) 20.0->54.4 |
| NO3B1208 | 917 | 369 | 243 | (52827,100380) 172.4->97.8 | (1766,148166) 151.1->165.0 |
| NO5D1211 | 192 | 118 | 34 | (1222,17017) 147.9->139.4 | (792,16739) 40.0->49.3 |
| NO5D1311 | 567 | 448 | 200 | (11468,129) 300.0->218.5 | (9626,134) 100.0->116.6 |
| NO5E1209 | 184 | 141 | 106 | (69,4757) 87.2->72.4 | (4549,2408) 5.0->31.9 |
| RU5NTL01 | 1644 | 218 | 5 | (57,7439) 19.3->3.7 | (4005,5628) 0.0->3.3 |
| US3EC08M | 2373 | 429 | 21 | (11469,193263) 28.2->20.7 | (19572,21573) 5.4->9.8 |
| US5BALAD | 2010 | 22 | 0 | (1074,217) 5.9->5.0 | (2924,1168) 5.4->6.7 |
| US5BALAE | 615 | 31 | 0 | (2345,7972) 10.9->9.0 | (1422,8200) 6.2->6.9 |
| US5BALAF | 775 | 43 | 0 | (339,449) 9.0->7.3 | (1832,8082) 0.2->0.7 |
| US5HPWCM | 489 | 0 | 0 | (1625,6728) 7.1->6.2 | (3220,4864) 0.4->1.2 |
| US5VA1VF | 169 | 5 | 0 | (3154,3971) 9.3->6.8 | (4343,2679) 0.0->0.5 |
| US5VA1VG | 101 | 0 | 0 | (1504,4018) 1.0->0.9 | (4514,2141) 0.5->0.8 |

## Hidden soundings

Mean error in metres (rule of #254), before -> after: 8T62B201 1.610 -> 1.612, JP44MONC 0.840 -> 0.851, JP54MOND 0.705 -> 0.620, NO5D1211 2.871 -> 2.886, NO5D1311 2.912 -> 2.968, RU5NTL01 2.109 -> 2.102, US5BALAE 0.764 -> 0.839
(2 of 23 soundings changed), US5BALAF 0.295 -> 0.302, US5VA1VF 0.809 -> 0.811, US5VA1VG 1.476 -> 1.471, US5VA1WE 1.139 -> 1.124; the rest the same. Hidden real pits are a little shallower now, for nothing charted says that they are
there. Wall-to-wall edges are the same on every chart.

## Hold-out gate: where the depth moved

| Pair | places | moved | mean error there, m | >2 m too deep | >2 m too shallow |
|---|---:|---:|---|---|---|
| JP34NC8G, JP54NC8J | 3617 | 229 | 13.34 -> 15.40 | 175 -> 172 | 2393 -> 2397 |
| GR3CFQQK, GR5QQK08 | 2075 | 260 | 3.41 -> 3.73 | 396 -> 385 | 864 -> 884 |
| GR4APP12, GR5V6K03 | 1794 | 169 | 3.92 -> 5.55 | 355 -> 351 | 778 -> 816 |
| AU439145, AU5HAS01 | 417 | 21 | 1.17 -> 1.22 | 8 -> 8 | 33 -> 35 |
| NO3B1208, NO5D1211 | 402 | 1 | 5.43 -> 5.45 | 16 -> 16 | 349 -> 349 |
| AU439145, AU5HIN01 | 349 | 1 | 0.15 -> 0.21 | 0 -> 0 | 73 -> 73 |

The other four measured pairs did not move. A coarse chart shows the shallowest soundings of its water, so the real bottom between them is often deeper than all of them. A dive of the spline is sometimes nearer to it, but nothing on the chart says so.

**Tests.** Each new test fails under a mutant: humps not limited, lines not kept, ties at one level in any order, the harmonic function everywhere, beds not kept, no call in the product.

## After the second and third review

Run again on the last code: 31 charts, gate, hidden soundings. Hollows and humps past the rim by more than 1 m in open water: 0 and 0; by more than 0.1 m 7 and 2.

**Limit of the bed.** The water decides and not the straight line. 31 charts, 9878 bed vertices with a depth, against `749e6d50`: 3 changed, AU439145 (24273, 75102) 5.0 -> 9.2 m beside a sounding of 9.2; the bed only touches a ring of 5 m round a
shoal there. NO3B1208 (52827, 100380), (97600, 114480) and v193619 are as they were. Forms not taken: plain connection of the water, 65 vertices deeper, 52 of them on NO3B1208 by up to 41 m through gaps in lines; without the bound to
the part of the channel between the sounding and the place, 12, among them NO3B1208 (78356, 41899) through a gap of the 100 m line 20 km away.

**Isobath that ends on the shore.** Its last vertex has the depth of the shore. 6223 of 780411 pieces of isobath on 26 of 31 charts have such an end, 8 of them two. The line now has its own depth. No bed vertex of the 31 charts changed by it: no bed crosses one of
these pieces where a deeper sounding was near. It is a guard, shown by two tests.

**Limiter, rounds.** At most 38 of 100, never out of rounds. If it were, the water around gets the harmonic function inside the bounds, and the count is told (`LL_DIAG`).

**Limiter, bounds** (levels, areas, beds). As reviewed it broke them at 97 vertices on 14 charts, by up to 4.4 m. Kept without exception they leave 28 humps and 6 hollows of more than 1 m in open water: most are levels around the first guess of a vertex, as
"no deeper than 10" at JP34NC8G (35280, 29343) in an area of 20 to 200. So a bound yields where it makes the extremum itself: 591 of 103874 moved vertices, 334 on JP54NC8H, 92 on NO5E1209, 84 on JP54NC8J, 66 on JP34NC8G, at most 31.2 m. No limit of a bed is broken.

**Against `749e6d50`** 3771 vertices differ by more than 1 m, 2905 on JP54NC8H. Most lie past the edge of the data, where there is no water of the chart, (14693, 4983) for one; the bounds put them back to the old product. In the water between soundings the maps look the same.

**Two guesses of the third review.** A triangle (level, level, level + 10) is not a slope on purpose: its free edge joins two places of one line, and that is the way that the first finding asked for. A free vertex without weights exists (81 on JP34NC8G,
880 on NO3B1208, all in faces that touch the shore), but it has no neighbour in the graph, so it is in no extremum and in no water that is solved. No weight is zero or negative.
