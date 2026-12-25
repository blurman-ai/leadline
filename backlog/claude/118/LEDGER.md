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

| chart | channel/main/branch | km channel/depths/shape | coast crossed | isobaths crossed | climbs | bends over 60 | doubled |
|---|---|---|---|---|---|---|---|
| 8T62B201 | 13/2/0 | 33.0/0.2/0.7 | 0 | 4 | 0 | 3 | 0.0% |
| 8T62BD06 | 12/0/0 | 7.5/0.0/0.0 | 0 | 3 | 0 | 7 | 0.0% |
| AU439145 | 154/146/46 | 279.7/65.0/200.6 | 0 | 255 | 6 | 195 | 0.6% |
| AU5CPT01 | 0/7/5 | 0.0/1.2/2.4 | 0 | 0 | 0 | 6 | 0.0% |
| AU5HAS01 | 13/16/9 | 8.3/2.6/9.1 | 0 | 13 | 1 | 21 | 0.0% |
| AU5HIN01 | 3/25/20 | 4.0/5.4/9.6 | 0 | 10 | 0 | 33 | 0.0% |
| GR3CFQQK | 17/63/11 | 106.4/46.8/119.1 | 0 | 34 | 3 | 66 | 0.0% |
| GR4APP12 | 7/34/3 | 15.4/23.9/28.0 | 0 | 11 | 0 | 28 | 0.0% |
| GR5QQK01 | 4/10/1 | 9.5/1.0/2.0 | 0 | 9 | 0 | 9 | 0.0% |
| GR5QQK08 | 12/49/13 | 14.3/11.3/12.6 | 0 | 32 | 6 | 56 | 0.0% |
| GR5V6K02 | 0/5/1 | 0.0/0.0/0.3 | 0 | 0 | 0 | 1 | 0.0% |
| GR5V6K03 | 1/21/2 | 8.8/5.4/4.0 | 0 | 13 | 1 | 16 | 0.0% |
| JP34NC8G | 37/75/10 | 119.9/51.6/175.5 | 0 | 44 | 0 | 109 | 1.0% |
| JP44MONC | 9/31/9 | 58.5/17.2/29.0 | 0 | 6 | 0 | 35 | 0.0% |
| JP54MONC | 0/2/0 | 0.0/0.5/0.3 | 0 | 0 | 0 | 3 | 0.0% |
| JP54MOND | 1/4/1 | 2.6/1.1/1.5 | 0 | 0 | 0 | 3 | 0.0% |
| JP54NC8H | 11/29/3 | 8.1/6.7/11.8 | 0 | 13 | 0 | 37 | 0.0% |
| JP54NC8J | 20/44/2 | 13.3/7.9/10.9 | 0 | 8 | 0 | 36 | 0.2% |
| NO3B1208 | 511/562/105 | 1841.9/185.3/1475.3 | 0 | 1026 | 6 | 647 | 0.2% |
| NO5D1211 | 8/2/0 | 8.1/1.0/0.5 | 0 | 15 | 0 | 6 | 0.0% |
| NO5D1311 | 6/3/2 | 5.6/0.0/3.0 | 0 | 9 | 0 | 4 | 2.7% |
| NO5E1209 | 91/169/21 | 22.0/3.1/20.8 | 0 | 212 | 2 | 145 | 0.7% |
| RU5NTL01 | 28/17/0 | 30.1/0.8/3.3 | 0 | 29 | 2 | 20 | 1.8% |
| US3EC08M | 58/260/729 | 611.3/267.6/4841.3 | 0 | 44 | 8 | 915 | 0.1% |
| US5BALAD | 6/19/13 | 18.8/9.7/26.9 | 0 | 10 | 0 | 46 | 0.1% |
| US5BALAE | 1/4/1 | 4.6/1.2/4.1 | 0 | 0 | 0 | 7 | 0.0% |
| US5BALAF | 15/32/3 | 19.4/3.3/8.1 | 0 | 6 | 0 | 26 | 0.9% |

"Climbs": a line from a head crosses an isobath that is not deeper than one it has crossed before. "Doubled": share of the length within a quarter of the width of another line.
Isobaths are crossed downwards by design; the older branch crossed them in any direction, so the counts do not compare one to one.

Time of the lines alone: under 1 s on small charts, 2 to 4 s on the middle ones, 9 to 25 s on AU439145, NO3B1208 and US3EC08M on a loaded machine.

Every test in `tests/expected_thalweg_test.cpp` for a rule was checked by taking the rule out: stop at the next deep place, land without a coast, longer than wide, way around a bank, joining a
channel, farthest head first, middle of the bridge, channel line equal to the bed line. Each time the test for it failed.

## Known defects

- RU5NTL01 (6320, 6045) to (5940, 5620): the river line stops where the river opens into a basin, 570 m before the fairway. No walls there, so no channel (#255), and no head, so no thalweg.
  Same at the mouth of the canal (4103, 6898).
- RU5NTL01 (3970, 7640): the canal line begins 230 m below its head.
- Lines along the edge of the chart where isobaths are cut: NO5E1209 (0, 1950), US5BALAD (6480, 5500), RU5NTL01 (8740, 8335), NO3B1208 (0, 65000).
- Sharp turns where the line goes from sounding to sounding in open water: US5BALAD (6200, 2130), JP44MONC (29200, 19000).
- Straits without isobaths and without a head get no line.
- `.iso.channels` (#238) is still written beside the new file. It is evidence of a trough in the TIN, not a line to draw; merging the two needs a decision.

## What #252 would need

Depths on the lines: nothing is known on a stretch of source `Shape` but that the bottom is not above its banks. DEST (eq. 1) gives a slope from the bank level at the head to the first charted
depth. In leadline that can only be a soft target like the bed of #258, never a fixed depth. The nodes must go into the mesh along the line, else edges from bank to bank stay. It changes depths, so
it needs the hold-out gate of #161, and it can close a new isobath around a bay: count these.
