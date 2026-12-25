# 257 — ledger

## 1. The field before the change (measured first)

Area of assumed places (flat in a triangulation of the charted lines alone) with the old confidence above a limit:

| chart | assumed, share of water | mean confidence there | above 0.55 | above 0.75 |
|---|---|---|---|---|
| AU5HIN01 | 62 % | 0.50 | 49 % | 35 % |
| US5BALAF | 51 % | 0.83 | 89 % | 75 % |
| AU5CPT01 | 28 % | 0.68 | 71 % | 49 % |
| GR5QQK01 | 64 % | 0.15 | 13 % | 8 % |
| GR5V6K02 | 57 % | 0.13 | 10 % | 5 % |

The suspicion of the ticket holds: creeks and coves were green because a shore is near. On 6922 hidden soundings of five tune charts neither the old number nor the plain distance ranked the error
(rank correlation 0 to 0.1); slope times distance did (0.3 to 0.47).

## 2. What is published and what is ours

Published: error grows with distance to the nearest sounding, thinner soundings and rougher ground, and distance alone is not enough (Amante & Eakins 2016). 1 m + 2 % is the depth accuracy of CATZOC
A2 and B (IHO S-57). A source class beside every value (GEBCO TID). Colour value reads as uncertainty (MacEachren et al. 2012).
Ours: the composition, green from 2/3 and amber from 1/3, the 135 degree bend (limit of #119), the hold of one local width, the triangulation of lines alone.

## 3. Hidden soundings

Every 8th sounding hidden, 8 folds, soundings on one spot together, soundings on a charted line not scored (rule of #254). Mean absolute error in m.

Tune charts (AU5CPT01, GR5QQK01, GR5V6K02, JP54NC8H, US5BALAD), 6922 points: old green/amber/red 1.17 / 1.60 / 1.72, new 0.49 / 0.74 / 1.78.

Charts not used for tuning, one run with the model frozen at 6ee3136, 14 charts, 20246 points, 95 % bootstrap interval:

| | green | amber | red |
|---|---|---|---|
| old | 1.18 [1.15, 1.22], n 11043 | 1.59 [1.49, 1.69], n 3138 | 2.72 [2.58, 2.86], n 6065 |
| new | 0.44 [0.42, 0.47], n 3902 | 0.71 [0.68, 0.74], n 3287 | 2.33 [2.27, 2.41], n 13057 |

Rank correlation with the error, mean of the 14 charts: 0.06 -> 0.29. Per chart the order does not always hold. Green is not the best band on AU5HAS01 (1.27 / 0.87 / 1.06, 34 green points),
NO5D1211 (20 green), NO5D1311 (5 green, 4.62 m), NO5E1209 (32 green) and by a hair GR5QQK08 (0.84 / 0.78 / 1.32) and 8T62BD06 (0.32 / 0.31 / 1.32). The old field ranked better on AU5HAS01, NO5D1211 and NO5E1209.

Seen before the run, therefore apart: AU5HIN01 0.97 / 0.89 / 0.89 (no order), US5BALAF 0.25 / 0.34 / 0.46.

The maps then showed a flat triangle of 15 ha without a sounding, green at 0.76 because a sounding 230 m away was in sight (8T62BD06, around x 478, y 941). Rule added: where the chart's own
triangle is flat between lines and touches no sounding, assumed ground stays below 2/3. It can only lower a value and has no fitted number, but it was made after the blind run. Second run, same
points: green 0.44 [0.42, 0.47] n 3885, amber 0.72 [0.69, 0.75] n 3169, red 2.32 [2.24, 2.39] n 13192.

## 4. Flat pockets on every chart

`confidence_probe --rows pockets`: product faces where the chart's own TIN is flat between lines and no corner is a sounding. 28 charts, 849 587 faces.
Before the rule above 4208 of them were green because of a sounding in sight, 1379 of these also bends. After it, none of the wide ones: what is green is the bend of a line (angle over 135 degrees, 60812 faces), which
belongs to the strip in front of it, and 199 faces beside an isobath, a median of 2 to 27 m and at most 58 m from it with the next level farther (seven charts measured), where a sounding
turned the chart triangles.

## 5. The bed of #258

The class is taken from charted lines, so an estimated bed never counts. Points every 5 m along the beds, share of green: AU5HIN01 0.76 -> 0.19, and no green point is farther than 58 m from a sounding;
US5BALAF 0.75 -> 0.50, green in open flat water beside soundings and the 1.8 m line, red in creeks.

## 6. No depth changes

28 charts, `7ccefc9` against the branch: vertex positions, depths and triangles of the GLB, geometry and levels of the isobath and axis GeoJSON, coordinates and order in `.iso` are the same bytes. Only
confidence and evidence differ. The FGB was compared by size only (it grows by the new column).

## 7. Mutations

Each of these changes makes a test fail: assumed counted as bounded, coast counted as an isobath, line of sight ignored, no bend rule, flat triangle beside a sounding, vertex not the least, land not
known, no possible miss, no departure, service without the layer, service without the split of isobaths.

## 8. Open

- On steep charts almost all water is red (GR4APP12 96 %): with 1 m + 2 % as the ruler a slope of 1:10 is lost after 10 m. That is what the hidden soundings say as well, but the map is little help there.
- Triangles outside the charted water (hull of the TIN) are drawn, red.
- The river scene of the tests is slow because the channel search of the product takes seconds even on a few hundred nodes; not caused here.
- The web client still starts with the method `canonical`, not with the product default `tension`.
