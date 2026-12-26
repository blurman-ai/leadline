# 280 — ledger

## 2026-12-26 — Pits at the soundings of a deep floor

**Measure.** Soundings far from every other charted depth are left out, the surface is built again, and the difference of the two surfaces is read at the sounding, one mesh step from it, and half way to the next charted depth. 151 soundings
with a pull of 1 m or more, 22 charts. Loss in the first step, median / 90th percentile, m: before #262 0.69 / 3.80, #262 0.66 / 3.80, #267 0.97 / 5.54, the cut alone 0.69 / 3.74.

**Pits of more than 5 m at soundings** (a sounding that is the deepest of its basin, depth of the basin):

| | plain TIN | no limiter (#262) | #267, #270 | #280 |
|---|---:|---:|---:|---:|
| US5AK1NB | 1 | 1 | 20 | 1 |
| US5VDZGF | 8 | 2 | 20 | 7 |
| 32 charts | | 331 | 611 | 474 |

JP34NC8G has most of the rest: 56, 114, 108. On 33 charts 150 pits are new against no limiter. All lie beside water that the spline had put deeper than the sounding. The ring of the mesh round the sounding rises by 0.65 m (median) against no
limiter, by more than 1 m at 64; with #267 there were 286 such pits, 4.33 m and 258.

**What #270 asks for** still holds: insides of closed isobaths are never more than 0.1 m past the level in a new place (NO3B1208 13 hollows over 0.1 m before and now, AU439145 5 and 2). Humps of more than 1 m behind a line: 14 and 15 on
NO3B1208, 9 and 7 on the 32 other charts.

**Angular patches** of US5AK1NB, there before #267: without the clamp to the levels after the solve they are gone, without depth areas or without beds they stay. So it was the clamp, and it is a bound of the solve now.

**Far change by a bed** (#282). US5AK1NB with and without beds, farther from a bed than the widest channel: 1.73 m at most, more than 1 m at 5 of 12003 vertices, the same without `referToBeds`.

**Faults on the way.** The solve in bounds swung up behind the 200 m isobath of NO3B1208, 234 -> 165 m at (53980, 51377): capped by where the spline was. That cap and the rim of a hollow took turns for ever at one vertex of the same
chart: the rim goes first.

**#270 and #280 together.** This branch carries the final #270 (`3f92c8dd`). Its gate and its hidden soundings had not been run on its final code: the numbers in `holdout/` and in `DECISIONS.md` are for both tickets against `fb59bcdb`, which
has neither. The final #270 changes 6 charts of 35 against the state before the merge (AU439145, NO3B1208, US3EC08M, NO5E1209, GR3CFQQK, AU5HAS01), 262 vertices, 0.10 m at most; gate cells of those coarse charts and the hidden soundings of
AU5HAS01 were run again, all others have the same surface bit for bit. The product of master differs from the first #270 on 11 charts; their cells were run again too. The table of pits is the same with master in the place of "#267, #270".
Humps of more than 1 m behind a line, 32 charts: 2 in master, 7 now; most come from the shoal ramps of #270, which go to the next shallower level by design.

**Review: an answer that is none.** With the start inside the bounds the goal of the solver was 0, so it went down to 0 / 0 and called that converged; 40 of 3000 random problems. No chart did it, for there a bound always cuts the spline. Now
such a start is the answer, the goal has a floor of rounding, bad input is refused, and only a converged answer is written. The reviewer's 3000 problems: 0 wrong, 0 not converged. On 35 charts no solve failed; 25 surfaces are bit for bit
what they were, the ten others changed by the next point.

**A yielding bound goes to the rim only.** It went to infinity before, so the water could leave its depth area altogether. Vertices past a bound, worst in m, before and after:

| chart | before | after |
|---|---:|---:|
| JP54NC8J | 11, 28.0 | 9, 16.1 |
| NO5E1209 | 45, 19.2 | 17, 8.0 |
| JP54NC8H | 7, 6.0 | 7, 5.1 |
| US3EC08M | 4, 4.5 | 4, 3.7 |
| GR4APP12 | 8, 5.0 | 8, 3.2 |
| JP34NC8G | 5, 10.5 | 5, 2.7 |
| NO5D1211 | 1, 12.5 | 1, 0.7 |
| all 35 | 81, 28.0 | 51, 16.1 |

It still ends everywhere, in 19 rounds or fewer on these charts, and no extremum came back; pits of more than 5 m on 35 charts 802 and 804.

**Extrema left behind a line** because a rim of open water has one of their vertices: 2, both on NO3B1208, two vertices each behind the 20 m isobath, 1.0 and 0.5 m shallower than the line. 0 on the 34 other charts (`left_behind_lines`, LL_DIAG).

**#281 merged.** Depths are the same to a centimetre on all 35 charts.

**Far change by a bed on two more charts** (#282), vertices farther from every bed than the widest channel:

| chart | same vertex with and without beds: n, greatest, > 1 m | the mesh is another there: n, greatest, > 1 m |
|---|---|---|
| US5AK1NB | 11983, 1.09, 1 | 20, 1.73, 4 |
| NO5E1209 | 890, 0.64, 0 | 728, 6.97, 45 |
| US3EC08M | 21216, 3.60, 2 | 490, 8.70, 4 |

Most of what is left is the mesh: with beds NO5E1209 has 3572 free vertices and without them 977, and where there is none the surface is a flat triangle on an isobath. The depth power of the whole chart also changes with the beds
(1.163 and 1.144 on US5AK1NB), but held the same it gives the same far change. #282 stays open for the mesh.

**Gate after the review.** The nine cells of the five coarse charts that changed or were touched by #281 were run again: the same verdicts, 0.918 against the plain TIN and 1.003 against `fb59bcdb` (without #281). Hidden soundings of NO5D1211 and RU5NTL01, the two charts of that set that changed: no error moved.
