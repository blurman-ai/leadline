# #287: does the evidence of a place outlive the limiter? Measured 2026-12-26, not implemented

Branch `t/287-evidence-outlives-the-limiter` from `0d0fa017`. No product code changed: a place whose depth the limiter moved by more than 5 cm stays assumed, as in #257.

**Question.** Should only the extremum itself (cut at its rim, or held by an active cap) and the ramps of #270 be assumed, and the ordinary rule by evidence decide where the new solve merely moved a vertex?

**Data.** The hidden soundings of #257 (6478 points, 70 charts, folds 0 and 4 of 8). The cells had been seen before, so this is not a blind test. The limiter was made to tell ramp, cut, held at a cap, in an extremum but off its cap, and moved only
(`scripts/measure.patch`); every point got its class by the ordinary rule too. Error in contour intervals:

| place | points | median | 90 % | over one interval |
|---|---|---|---|---|
| bounded, not touched | 2673 | 0.10 | 0.41 | 1.1 % |
| bounded by the ordinary rule, moved only | 632 | 0.12 | 0.71 | 4.6 % |
| assumed, not touched | 2421 | 0.23 | 0.83 | 8.0 % |
| bounded by the ordinary rule, held at a cap | 36 | 0.09 | 0.35 | 2.8 % |
| bounded by the ordinary rule, in an extremum, off its cap | 49 | 0.09 | 0.20 | 0 % |

The pooled numbers compare different charts: the limiter moves depths mostly on steep ones. **On the same charts** (each with at least 5 untouched points of both classes, weighted by the moved points, 588 points there; moved = off its cap or moved only):

| | bounded | moved | assumed |
|---|---|---|---|
| median, intervals | 0.12 | 0.17 | 0.17 |
| over one interval | 1.5 % | 4.4 % | 3.8 % |

200 draws of the charts, 5 to 95 %: moved minus bounded 0.03 to 0.08 in the median and 0.9 to 5.2 points in the share over one interval; assumed minus moved -0.03 to 0.02 and -3.8 to 2.0, so no difference is seen. Moved places behave like assumed ones.

**What it would have done** to the water, measured / bounded / assumed, %: US5AK1NB 3/50/47 to 3/69/28, US5CA1FJ 2/81/17 to 2/95/3, GR4APP12 0/76/24 to 0/85/15, JP44MONC 0/83/17 to 0/87/13, US5BALAE 0/74/26 to 0/80/19,
US5BALAF 1/51/48 to 1/56/43, AU5HIN01 1/36/63 to 1/38/61. The steep inner basin of US5AK1NB stays mostly assumed even then: the ordinary rule says so there, not the limiter.

Scripts: `measure.patch` (on `0d0fa017`), `analyse.py` and `same_charts.py` (paths under /tmp to be adapted).
