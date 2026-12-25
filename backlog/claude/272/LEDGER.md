# 272 — ledger

## 2026-12-26 — measurement, no product code

Question: where does the axis of a channel run over water shallower than soundings of the same sections agree on?

Axis: the channel lines of #118 at `78fe9f5e` (same middle as the bed of #258). Surface: product at `4c625654`. Scripts: `scratch/`.
A sounding counts if it is off the axis by more than 0.1 of the width W, deeper than the product surface on the axis beside it by more than 0.5 m + 1 %, and a shallower sounding lies within W/2 along
the channel. Three or more in a row, on one side, no more than W apart and less than 45 degrees off the axis, with no shallow sounding between them, make a trough. These numbers belong to the measure only.
"By chance": the same with the side of every sounding drawn at random, mean and largest of 10 draws. It says how often the sides agree by accident, not how sure one trough is.

Kilometres of axis with a trough beside it, each kilometre once:

| chart | axis km | trough km | by chance (mean / largest) |
|---|---|---|---|
| US3EC08M | 596.1 | 79.2 | 28.0 / 45.1 |
| GR3CFQQK | 106.0 | 17.8 | 2.5 / 4.1 |
| 8T62B201 | 33.0 | 6.5 | 1.3 / 2.2 |
| JP44MONC | 58.5 | 3.4 | 0.6 / 3.4 |
| GR4APP12 | 15.4 | 2.2 | 0.5 / 2.1 |
| GR5V6K03 | 8.8 | 1.5 | 0.8 / 1.4 |
| NO5D1211 | 8.1 | 1.0 | 0.6 / 1.1 |
| AU439145 | 279.9 | 0.8 | 0.2 / 0.8 |

Output of the first run (its kilometres count a place twice where two troughs overlap):

```
8T62B201  axis    33.0 km | trough beside    9.8 km in  19 (by chance   1.5) | shallower  2.0 m | worst 5.9 m at [7709, 13716] z 17.9 axis 12.0
8T62BD06  axis     7.5 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
AU439145  axis   279.9 km | trough beside    0.8 km in   1 (by chance   0.1) | shallower  2.1 m | worst 4.7 m at [28718, 79893] z 7.2 axis 2.5
AU5CPT01  axis     0.0 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
AU5HAS01  axis     8.3 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
AU5HIN01  axis     4.0 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
GR3CFQQK  axis   106.0 km | trough beside   17.8 km in   3 (by chance   3.2) | shallower  1.7 m | worst 3.3 m at [66416, 96880] z 35.0 axis 31.7
GR4APP12  axis    15.4 km | trough beside    2.2 km in   1 (by chance   1.2) | shallower  2.5 m | worst 5.0 m at [13931, 17788] z 80.0 axis 75.0
GR5QQK01  axis     9.3 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
GR5QQK08  axis    13.8 km | trough beside    0.5 km in   1 (by chance   0.0) | shallower  1.6 m | worst 2.2 m at [1859, 6246] z 23.5 axis 21.3
GR5V6K02  axis     0.0 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
GR5V6K03  axis     8.8 km | trough beside    1.5 km in   2 (by chance   0.4) | shallower  3.0 m | worst 6.8 m at [1246, 6416] z 83.0 axis 76.2
JP34NC8G  axis   121.2 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
JP44MONC  axis    58.5 km | trough beside    3.4 km in   1 (by chance   0.9) | shallower  1.4 m | worst 4.5 m at [2489, 23346] z 18.1 axis 13.6
JP54MONC  axis     0.0 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
JP54MOND  axis     2.6 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
JP54NC8H  axis     7.7 km | trough beside    0.6 km in   2 (by chance   0.1) | shallower  3.0 m | worst 6.8 m at [22710, 6863] z 23.0 axis 16.2
JP54NC8J  axis    13.3 km | trough beside    0.2 km in   1 (by chance   0.1) | shallower  1.0 m | worst 1.2 m at [1083, 624] z 4.4 axis 3.2
NO3B1208  axis  1822.8 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
NO5D1211  axis     8.1 km | trough beside    1.0 km in   2 (by chance   0.4) | shallower  2.5 m | worst 4.5 m at [179, 912] z 50.0 axis 45.5
NO5D1311  axis     5.9 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
NO5E1209  axis    21.7 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
RU5NTL01  axis    31.5 km | trough beside    0.5 km in   1 (by chance   0.3) | shallower  1.6 m | worst 3.0 m at [5389, 5372] z 13.6 axis 10.6
US3EC08M  axis   596.1 km | trough beside  120.1 km in  11 (by chance  28.7) | shallower  5.3 m | worst 29.5 m at [20179, 170950] z 43.8 axis 14.3
US5BALAD  axis    18.8 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
US5BALAE  axis     4.6 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
US5BALAF  axis    19.4 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
US5VA1VF  axis    12.2 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
US5VA1VG  axis    15.4 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
US5VA1WE  axis    21.1 km | trough beside    0.0 km in   0 (by chance   0.0) | shallower  0.0 m
8T62B201  km    9.8 n  19 gap  2.0 off 0.24W | axis surface  12.4 trough floor  14.5 least  12.1 | tell a sounding: neighbours  0.7 axis  2.3 m (34)
AU439145  km    0.8 n   1 gap  2.1 off 0.26W | axis surface   5.9 trough floor   7.2 least   5.3 | tell a sounding: neighbours  2.1 axis  1.3 m (1)
GR3CFQQK  km   17.8 n   3 gap  1.7 off 0.21W | axis surface  38.5 trough floor  39.1 least  36.0 | tell a sounding: neighbours  1.0 axis  2.2 m (6)
GR4APP12  km    2.2 n   1 gap  2.5 off 0.26W | axis surface  75.6 trough floor  75.7 least  72.3 | tell a sounding: neighbours  0.4 axis  3.4 m (1)
GR5QQK08  km    0.5 n   1 gap  1.6 off 0.46W | axis surface  17.9 trough floor  18.6 least  17.1 | tell a sounding: neighbours  0.3 axis  0.7 m (1)
GR5V6K03  km    1.5 n   2 gap  3.0 off 0.26W | axis surface  72.9 trough floor  70.6 least  66.3 | tell a sounding: neighbours  3.0 axis  1.9 m (2)
JP44MONC  km    3.4 n   1 gap  1.4 off 0.30W | axis surface  13.7 trough floor  16.2 least  14.4 | tell a sounding: neighbours  0.9 axis  2.8 m (2)
JP54NC8H  km    0.6 n   2 gap  3.0 off 0.39W | axis surface  23.7 trough floor  25.4 least  22.9 | tell a sounding: neighbours  1.6 axis  1.5 m (2)
JP54NC8J  km    0.2 n   1 gap  1.0 off 0.28W | axis surface   3.1 trough floor   3.0 least   1.9 | tell a sounding: neighbours  0.2 axis  1.0 m (1)
NO5D1211  km    1.0 n   2 gap  2.5 off 0.27W | axis surface  37.6 trough floor  37.9 least  33.6 | tell a sounding: neighbours  1.5 axis  2.8 m (2)
RU5NTL01  km    0.5 n   1 gap  1.6 off 0.36W | axis surface  10.6 trough floor  12.3 least  11.6 | tell a sounding: neighbours  1.0 axis  1.0 m (1)
US3EC08M  km  120.1 n  11 gap  5.3 off 0.25W | axis surface  16.5 trough floor  22.4 least  16.6 | tell a sounding: neighbours  4.9 axis  9.3 m (23)
US3EC08M 11 19.4 km n 5 gap 8.5 worst 20.8 at [26022, 152339] z 35.3 axis 14.5 W 6593 off 0.36 floor 24.0 least 14.7
US3EC08M 3 30.5 km n 9 gap 3.5 worst 29.5 at [20179, 170950] z 43.8 axis 14.3 W 5717 off 0.26 floor 22.3 least 15.4
US3EC08M 3 15.5 km n 5 gap 6.0 worst 20.5 at [23521, 160760] z 34.4 axis 13.9 W 5882 off 0.22 floor 21.0 least 17.2
US3EC08M 6 8.4 km n 5 gap 9.7 worst 21.2 at [12429, 235692] z 41.4 axis 20.2 W 3114 off 0.34 floor 23.6 least 18.2
US3EC08M 3 10.8 km n 3 gap 6.4 worst 18.1 at [21917, 164309] z 38.4 axis 20.3 W 5899 off 0.22 floor 21.3 least 17.1
US3EC08M 3 6.2 km n 3 gap 5.9 worst 10.5 at [17295, 175476] z 32.6 axis 22.1 W 4487 off 0.17 floor 29.1 least 18.9
US3EC08M 4 7.2 km n 3 gap 3.1 worst 14.4 at [9911, 208137] z 36.7 axis 22.3 W 4631 off 0.15 floor 24.0 least 20.4
US3EC08M 4 3.8 km n 3 gap 5.7 worst 6.6 at [9144, 219054] z 26.8 axis 20.2 W 3825 off 0.31 floor 24.0 least 19.9
US3EC08M 15 6.5 km n 3 gap 2.8 worst 10.4 at [37976, 53659] z 25.1 axis 14.7 W 6321 off 0.14 floor 19.8 least 17.3
US3EC08M 11 8.5 km n 3 gap 2.0 worst 2.9 at [28467, 140652] z 17.3 axis 14.4 W 6467 off 0.17 floor 17.5 least 14.7
GR3CFQQK 5 9.1 km n 4 gap 1.8 worst 3.3 at [66416, 96880] z 35.0 axis 31.7 W 4542 off 0.20 floor 35.1 least 33.0
US3EC08M 6 3.3 km n 3 gap 2.5 worst 3.6 at [14060, 241864] z 24.0 axis 20.4 W 3110 off 0.29 floor 19.9 least 18.1
(23709, 153222) dist 2475 line 11 km 19.4 n 5 gap 8.5 zs [15.8, 17.0, 23.1, 35.3, 31.6] axis 14.5 floor 24.0
(23709, 153222) dist 4665 line 11 km 8.5 n 3 gap 2.0 zs [17.3, 15.5, 15.5] axis 14.1 floor 17.5
(9387, 207835) dist 605 line 4 km 7.2 n 3 gap 3.1 zs [36.7, 24.8, 20.6] axis 21.7 floor 24.0
(9387, 207835) dist 9396 line 4 km 3.8 n 3 gap 5.7 zs [24.9, 26.8, 30.1] axis 20.2 floor 24.0
```

## 2026-12-26 — prototype on three charts, no product code

`scratch/trough.inc` goes into a copy of `channel_bed.cpp` (`make.py`). The path is searched in channel coordinates (along, across the width), not over the triangles of the chart: the depths there come from soundings and
banks alone, so a flat side from bank to bank cannot raise the cost. Cost of a metre: depth to the power -p. The strength p, the reach along the channel (1, 3, 9 times that across) and the shape of the section are chosen per
channel by leaving out whole pieces one width long. A swing to one side is kept if at least three pieces are told better by more than one standard error of the mean. Elsewhere the path is held to the middle.

External test: five folds of pieces one width long, taken off the chart before anything is built. The product surface is built from the rest, with the bed on the middle and on the path. Interval: resampling of pieces.
"On troughs" is picked by depth and favours the new axis; "beside the moved axis" is picked by the axis of the fold alone. "Sides at random": kilometres moved when the side of every sounding is drawn, five draws.
Kilometres moved are summed over nested levels.

```
8T62B201 hidden 2082 of 2082
  all                        n 2082 | middle mean 2.06 rms 3.15 deeper 9% | middle+section mean 2.06 rms 3.15 deeper 9% | trough mean 2.02 rms 3.11 deeper 9% | trough-middle -0.04 [-0.12,+0.03] | trough-mid+sect -0.04 [-0.11,+0.04]
  beside the moved axis      n  310 | middle mean 2.30 rms 3.18 deeper 4% | middle+section mean 2.30 rms 3.18 deeper 4% | trough mean 1.67 rms 2.49 deeper 12% | trough-middle -0.62 [-0.97,-0.29] | trough-mid+sect -0.62 [-0.97,-0.30]
   same, off the middle      n  220 | middle mean 2.86 rms 3.68 deeper 3% | middle+section mean 2.86 rms 3.68 deeper 3% | trough mean 1.83 rms 2.68 deeper 12% | trough-middle -1.03 [-1.41,-0.64] | trough-mid+sect -1.03 [-1.40,-0.62]
  changed > 0.1 m            n  873 | middle mean 2.40 rms 3.55 deeper 8% | middle+section mean 2.40 rms 3.55 deeper 8% | trough mean 2.29 rms 3.48 deeper 9% | trough-middle -0.11 [-0.28,+0.08] | trough-mid+sect -0.11 [-0.29,+0.07]
  on troughs (item 1)        n   72 | middle mean 4.39 rms 5.12 deeper 0% | middle+section mean 4.39 rms 5.12 deeper 0% | trough mean 3.14 rms 4.23 deeper 4% | trough-middle -1.25 [-1.70,-0.75] | trough-mid+sect -1.25 [-1.76,-0.75]
  not on troughs             n  813 | middle mean 2.25 rms 3.40 deeper 8% | middle+section mean 2.25 rms 3.40 deeper 8% | trough mean 2.24 rms 3.43 deeper 10% | trough-middle -0.00 [-0.17,+0.16] | trough-mid+sect -0.00 [-0.17,+0.18]
  sill between neighbours of a trough, straight way: shallower sounding 13.6, least floor before 12.9 after 13.1 m (53); after is lower in 32%, higher in 4%
  floor along the moved axis: before median 11.6 p10 5.9; after median 12.1 p10 6.3
  km moved (all levels): 37.2; sides at random [6.8, 12.8, 18.9, 8.5, 6.4]
GR3CFQQK hidden 266 of 266
  all                        n  266 | middle mean 4.61 rms 6.38 deeper 22% | middle+section mean 4.61 rms 6.38 deeper 22% | trough mean 4.53 rms 6.32 deeper 22% | trough-middle -0.08 [-0.20,-0.01] | trough-mid+sect -0.08 [-0.20,-0.01]
  beside the moved axis      n   39 | middle mean 5.34 rms 6.60 deeper 3% | middle+section mean 5.34 rms 6.60 deeper 3% | trough mean 4.97 rms 6.33 deeper 3% | trough-middle -0.38 [-1.06,-0.03] | trough-mid+sect -0.38 [-1.03,-0.03]
   same, off the middle      n   27 | middle mean 5.90 rms 7.02 deeper 0% | middle+section mean 5.90 rms 7.02 deeper 0% | trough mean 5.39 rms 6.66 deeper 0% | trough-middle -0.51 [-1.38,-0.04] | trough-mid+sect -0.51 [-1.34,-0.03]
  changed > 0.1 m            n   45 | middle mean 6.71 rms 8.20 deeper 7% | middle+section mean 6.71 rms 8.20 deeper 7% | trough mean 6.25 rms 7.92 deeper 7% | trough-middle -0.46 [-1.14,-0.10] | trough-mid+sect -0.46 [-1.12,-0.09]
  on troughs (item 1)        n   12 | middle mean 6.92 rms 7.73 deeper 0% | middle+section mean 6.92 rms 7.73 deeper 0% | trough mean 6.06 rms 7.07 deeper 0% | trough-middle -0.86 [-2.56,+0.01] | trough-mid+sect -0.86 [-2.50,+0.01]
  not on troughs             n   39 | middle mean 6.54 rms 8.23 deeper 8% | middle+section mean 6.54 rms 8.23 deeper 8% | trough mean 6.27 rms 8.09 deeper 8% | trough-middle -0.27 [-0.57,-0.06] | trough-mid+sect -0.27 [-0.56,-0.08]
  sill between neighbours of a trough, straight way: shallower sounding 38.7, least floor before 37.2 after 37.7 m (9); after is lower in 33%, higher in 11%
  floor along the moved axis: before median 30.9 p10 22.3; after median 32.0 p10 23.8
  km moved (all levels): 63.3; sides at random [15.1, 16.7, 2.6, 14.1, 9.6]
US3EC08M hidden 624 of 624
  all                        n  624 | middle mean 2.67 rms 5.02 deeper 23% | middle+section mean 2.67 rms 5.01 deeper 24% | trough mean 2.41 rms 4.30 deeper 30% | trough-middle -0.26 [-0.49,-0.07] | trough-mid+sect -0.26 [-0.51,-0.07]
  beside the moved axis      n   85 | middle mean 7.33 rms 10.14 deeper 14% | middle+section mean 7.33 rms 10.14 deeper 14% | trough mean 5.24 rms 7.70 deeper 36% | trough-middle -2.09 [-3.05,-1.12] | trough-mid+sect -2.09 [-3.04,-1.19]
   same, off the middle      n   62 | middle mean 8.85 rms 11.59 deeper 13% | middle+section mean 8.85 rms 11.59 deeper 13% | trough mean 6.09 rms 8.73 deeper 34% | trough-middle -2.76 [-3.83,-1.78] | trough-mid+sect -2.76 [-3.85,-1.71]
  changed > 0.1 m            n  235 | middle mean 4.34 rms 7.26 deeper 25% | middle+section mean 4.34 rms 7.26 deeper 25% | trough mean 3.63 rms 5.92 deeper 43% | trough-middle -0.70 [-1.24,-0.24] | trough-mid+sect -0.71 [-1.24,-0.21]
  on troughs (item 1)        n   45 | middle mean 10.41 rms 13.39 deeper 7% | middle+section mean 10.41 rms 13.39 deeper 7% | trough mean 7.06 rms 10.00 deeper 27% | trough-middle -3.35 [-5.25,-1.51] | trough-mid+sect -3.35 [-5.29,-1.57]
  not on troughs             n  193 | middle mean 3.00 rms 4.96 deeper 29% | middle+section mean 3.00 rms 4.96 deeper 29% | trough mean 2.92 rms 4.66 deeper 47% | trough-middle -0.08 [-0.35,+0.24] | trough-mid+sect -0.08 [-0.37,+0.23]
  sill between neighbours of a trough, straight way: shallower sounding 22.2, least floor before 18.8 after 20.7 m (34); after is lower in 71%, higher in 6%
  floor along the moved axis: before median 17.3 p10 8.9; after median 20.1 p10 9.1
  km moved (all levels): 295.8; sides at random [145.0, 142.3, 87.0, 138.4, 89.0]
```

Known faults: channels of different levels inside each other choose their axes apart, so two lines run side by side or cross; sides at random move too many kilometres on US3EC08M (87 to 145 against 296), so the rule for a swing is too
easy; the share of places that are too deep grows.

## 2026-12-26 — second prototype and the decision: parked

`scratch/v2/`. Changed: the axis of an inner channel leads the outer ones; a swing must beat 999 draws in which sections, a quarter of the width long, are mirrored at random (max over the swings of a channel, Westfall & Young 1993; early
stop, Besag & Clifford 1991; 5 % false ones between channels, Benjamini & Hochberg 1995); the bed between two soundings of the trough is no deeper than the lesser one (S-4 B-410a gives that one as a floor against shoals, no more).

Where the first prototype was too deep beside the axis on US3EC08M, 31 places: 22 where the straight line between the neighbours is too deep itself, 2 where the surface is below that line, 7 without a neighbour on both sides.
Synthetic channel with two troughs and a shoal between them (`two.py`): the axis takes one of them and does not jump; without a trough it stays. This was run before the last change of the threshold and not again.
H13685 on US4MD1EE: no channel passes (least p 0.004 among all channels), the surface is the same, so the survey tells nothing for or against the method.
The control with sides at random was not run for this version.

```
US3EC08M hidden 624 of 624
  all                        n  624 | middle mean 2.67 rms 5.02 deeper 23% >1 m 18%| trough mean 2.60 rms 4.80 deeper 23% >1 m 18% | trough-middle -0.07 [-0.22,+0.06]| share >1 m deeper -0.8 [-3.7,+2.1] points
  beside the moved axis      n   67 | middle mean 8.08 rms 10.82 deeper 10% >1 m 10%| trough mean 7.50 rms 10.10 deeper 15% >1 m 15% | trough-middle -0.57 [-1.46,+0.17]| share >1 m deeper +4.5 [-3.9,+15.7] points
   same, off the middle      n   49 | middle mean 9.62 rms 12.32 deeper 8% >1 m 8%| trough mean 8.77 rms 11.42 deeper 14% >1 m 14% | trough-middle -0.85 [-1.89,+0.16]| share >1 m deeper +6.1 [-6.8,+18.9] points
  changed > 0.1 m            n  181 | middle mean 4.41 rms 7.36 deeper 29% >1 m 25%| trough mean 4.17 rms 6.85 deeper 28% >1 m 23% | trough-middle -0.24 [-0.77,+0.23]| share >1 m deeper -2.8 [-12.1,+7.3] points
  on troughs (item 1)        n   45 | middle mean 10.41 rms 13.39 deeper 7% >1 m 7%| trough mean 9.53 rms 12.19 deeper 16% >1 m 16% | trough-middle -0.88 [-2.24,+0.37]| share >1 m deeper +8.9 [+0.0,+22.4] points
  not on troughs             n  145 | middle mean 2.89 rms 4.56 deeper 34% >1 m 30%| trough mean 2.87 rms 4.61 deeper 30% >1 m 24% | trough-middle -0.03 [-0.33,+0.27]| share >1 m deeper -6.2 [-15.0,+3.4] points
  sill between neighbours of a trough, straight way: shallower sounding 22.2, least floor before 18.8 after 19.0 m (34); after is lower in 44%, higher in 26%
  floor along the moved axis: before median 18.3 p10 14.1; after median 19.1 p10 13.3
  km moved (all levels): 146.0; sides at random []
8T62B201 hidden 2082 of 2082
  all                        n 2082 | middle mean 2.06 rms 3.15 deeper 9% >1 m 4%| trough mean 2.17 rms 3.29 deeper 7% >1 m 3% | trough-middle +0.11 [+0.04,+0.19]| share >1 m deeper -0.7 [-1.2,-0.2] points
  beside the moved axis      n  186 | middle mean 2.72 rms 3.65 deeper 5% >1 m 3%| trough mean 2.83 rms 3.85 deeper 2% >1 m 1% | trough-middle +0.11 [-0.30,+0.57]| share >1 m deeper -1.6 [-4.0,+0.5] points
   same, off the middle      n  150 | middle mean 3.13 rms 3.99 deeper 3% >1 m 1%| trough mean 2.98 rms 3.98 deeper 1% >1 m 1% | trough-middle -0.15 [-0.63,+0.38]| share >1 m deeper +0.7 [+0.0,+2.1] points
  changed > 0.1 m            n  525 | middle mean 2.60 rms 3.86 deeper 9% >1 m 4%| trough mean 3.04 rms 4.32 deeper 3% >1 m 1% | trough-middle +0.43 [+0.17,+0.72]| share >1 m deeper -2.9 [-4.6,-1.3] points
  on troughs (item 1)        n   72 | middle mean 4.39 rms 5.12 deeper 0% >1 m 0%| trough mean 4.62 rms 5.56 deeper 0% >1 m 0% | trough-middle +0.23 [-0.29,+0.86]| share >1 m deeper +0.0 [+0.0,+0.0] points
  not on troughs             n  483 | middle mean 2.45 rms 3.74 deeper 10% >1 m 4%| trough mean 2.88 rms 4.16 deeper 3% >1 m 1% | trough-middle +0.44 [+0.20,+0.67]| share >1 m deeper -3.1 [-5.2,-1.3] points
  sill between neighbours of a trough, straight way: shallower sounding 13.6, least floor before 12.9 after 12.9 m (53); after is lower in 8%, higher in 0%
  floor along the moved axis: before median 12.2 p10 6.8; after median 12.4 p10 6.8
  km moved (all levels): 16.8; sides at random [0]
GR3CFQQK hidden 266 of 266
  all                        n  266 | middle mean 4.61 rms 6.38 deeper 22% >1 m 18%| trough mean 4.61 rms 6.38 deeper 22% >1 m 18% | trough-middle -0.00 [-0.00,+0.00]| share >1 m deeper +0.0 [+0.0,+0.0] points
  on troughs (item 1)        n   12 | middle mean 6.92 rms 7.73 deeper 0% >1 m 0%| trough mean 6.92 rms 7.73 deeper 0% >1 m 0% | trough-middle -0.00 [-0.00,+0.00]| share >1 m deeper +0.0 [+0.0,+0.0] points
  sill between neighbours of a trough, straight way: shallower sounding 38.7, least floor before 37.2 after 37.2 m (9); after is lower in 0%, higher in 0%
  km moved (all levels): 0.0; sides at random []
```
