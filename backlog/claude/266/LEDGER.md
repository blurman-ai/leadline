# 266 — ledger

## 2026-12-25 — why the levels stopped, and what is drawn now

**Why.** #022 took levels strictly between the contours to compare before, after and truth; #082 added the cap of 50 m and the thinning for sparse data. Nothing was decided about the water below the
deepest contour: neither the tickets nor `DECISIONS.md` name it, and no cones are mentioned.

**What the maps showed**, first with every level down to the deepest sounding:

| Seen | Cause | Now |
|---|---|---|
| eight nested rings round 26.3 m, US5HPWCM (933, 2667); four at 10 to 13 m round each deep sounding of US5VA1WE and US5VA1VF | the vertices beside the sounding are held up by the depth area, the rings are the outline of its triangles | not drawn; the cause is #262 |
| a target of rings to 50 m, JP54NC8H (12000, 15700), with no sounding in it; the deepest beside it is 43 | the spline dives to 52.9 m where no contour stops it | not drawn below 43 m; the depths are #267 |
| 192 loose ends on 8T62B201 after the first form of the rule | a vertex exactly at the level was put on the other side than the isobath had put it | the rule asks the isobath, `vertexBelowLevel` |

**New levels** (segments now, levels before -> now, #261 as the start):

| Chart | Deepest contour | Levels | Segments |
|---|---|---|---|
| US5VA1WE | 3.6 | 2 -> 7 with lines | 5548 -> 13345 |
| US5VA1VG | 5.4 | 3 -> 16 | 5202 -> 12250 |
| US5VA1VF | 3.6 | 2 -> 7 with lines | 2582 -> 4594 |
| US5HPWCM | 9.1 | 6 -> 15 with lines | 6581 -> 8276 |
| 8T62B201 | 4 | 1 -> 20 | 1354 -> 26013 |
| US3EC08M | 18.2 | 16 -> 41 | 106643 -> 112720 |
| JP34NC8G | 30 | 25 -> 45 | 358180 -> 415771 |

Also new: AU5HAS01, AU5HIN01, JP44MONC, JP54MOND, JP54NC8H, JP54NC8J, US5BALAE, US5BALAF. The other charts have no sounding below their last contour that leaves room for a level, or a last contour at the cap or
below it. On the 20 charts whose last contour is above the cap every level that was drawn before is the same byte for byte, and so are the channel axes and the counts of nodes and clamps.

**Which levels are printed.** Between two contours the steps start at the upper one: contours 1.8 and 3.6 m give 2.8 m, 5.4 and 9.1 give 6.4, 7.4 and 8.4. On charts with contours in whole metres these are whole
metres. On charts made from feet (US) and those with a contour at 0.5 m (NO5) they are not, and the same water gets 2.8 m on US5BALAF and 3 m on US3EC08M. Left as it is: whole metres would draw 9 m
beside a charted 9.1 and 2 m beside 1.8, and dropping those leaves gaps of nearly two metres. It is a choice for the author. Below the last contour there is no such pair, so whole multiples are used.

**Who takes the levels**

| User | Effect |
|---|---|
| `densify`, `export` (GeoJSON, FlatGeobuf), service worker, viewer export | new isobaths; all go through `sliceChartSurface` |
| live recompute of the viewer (`tension_recompute`), step 2 m | new isobaths, same rule |
| `report` (#174), the table for the article (#244) | segments, length, sharp turns, turn per km and confidence change; depths, errors against truth, axes and invariants do not |
| `headline_stage4`, `surface_smoothness`, `product_perf_gate` | same: they count what is drawn, figures made before are not comparable |
| hold-out and hidden-isobath benches | nothing: they take the hidden level itself and run with a cap of 0 |

No table of `report` is in the repository yet, so no printed number is wrong. `report`, product:
US5VA1WE length 70.5 -> 153.1 km, turn 817 -> 1034 deg/km, mean confidence 0.78 -> 0.44;
US5VA1VG length 94.4 -> 220.0 km, turn 740 -> 867 deg/km, mean confidence 0.51 -> 0.27;
US5HPWCM length 110.1 -> 147.2 km, turn 578 -> 533 deg/km, mean confidence 0.48 -> 0.45. The low confidence is right: the new lines lie where the chart has a sounding every few hundred metres.

**Not cured here.** Teeth of the new lines at US5VA1VG (3700..4000, 5300..6450) and (0..1700, 6300..6900): the bed as a slot, #262. The bed of US5VA1WE stops at 9 m beside soundings of 13.4 m: #262.
Some rings round one sounding remain where the surface is a round hollow and not a cone (US5BALAE, 15.5 m; JP54NC8H).
