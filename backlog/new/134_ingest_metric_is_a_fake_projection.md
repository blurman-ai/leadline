# 134 — The ingest "projection" is a sphere with one parallel: every metre we report is ~0.65% wrong

- Complexity: hard — open design choice (per-axis geodetic scales vs a real projection via pyogrio/proj); the §5 corpus measurement of geodesic error is delegable, but picking and wiring the metric conversion (one-way grid→world only, so no rounding re-enters geometry) is a Quantizer-interface decision, not a mechanical edit.

**Status:** new · **Executor:** NOT Haiku-safe as written — §4 is an open design choice that a
measurement must settle first; only the §5 measurement step is safely delegable. · **Found:** 2026-07-17 during the #129 audit ("проверь, нет ли ещё упрощений или других
искажений исходных данных") · **Related:** #133 (one-to-one ingest)

## 1. What was found

`tools/enc_to_chart.py` converts lon/lat to metres with:

```python
mx = 111320.0 * math.cos(lat0)   # metres per degree of longitude, at ONE mean latitude
my = 111320.0                    # metres per degree of latitude, constant
```

This is not a projection. It is a sphere of one fixed radius, scaled by a single mean-latitude parallel,
applied across the whole cell. Measured against true WGS84 geodesics on US409860 (a ~80 × 56 km cell):

| direction | equirectangular | geodesic | error |
|---|---|---|---|
| E–W across the cell | 81 423.0 m | 81 489.2 m | **−66.2 m (−0.081%)** |
| N–S across the cell | 56 278.5 m | 55 916.9 m | **+361.6 m (+0.647%)** |
| diagonal | 98 979.7 m | 98 780.1 m | +199.6 m (+0.202%) |

**The error is anisotropic** (+0.65% one way, −0.08% the other), so it does not merely rescale the chart —
it **distorts shape**. Two consequences:

- Every metric number the product reports — slope, gradient, distance, `case1_cv` errors in metres, the
  headline RMSE — inherits a systematic ~0.5% shape distortion.
- `my = 111320` is a spherical constant; the true WGS84 meridian arc near lat 9.5° is ≈110 600 m/deg. The
  N–S error is not noise, it is a **fixed bias**, and it grows with cell height and with latitude spread.

## 2. Why it went unnoticed for so long

It is **topologically harmless**: the map is smooth and monotone, so it cannot flip an orientation, cannot
create a crossing, and trips no guard. #129's defect was loud (an exception, a dead chart); this one is
silent and merely makes every answer slightly wrong. **The distortions that throw no exception are the
ones that need hunting deliberately** — this is the case in point.

## 3. Why it is separable from #133 (do not merge the tasks)

#133 makes the *geometry* an exact one-to-one transfer of the S-57 integers. That **decouples** geometry
from metric: the grid becomes exact integers (lon/lat), and metres become a **read-only conversion**
applied on the way out. So the metric can be made properly geodetic **without ever touching the geometry
or the predicates** — no rounding is introduced by fixing it. Doing #133 first is therefore the right
order; this task then replaces the conversion, not the grid.

## 4. Direction (not yet decided — needs the audit below first)

Candidates, cheapest first:

1. **Correct per-axis scales from a real ellipsoid** — replace the two constants with WGS84 meridian-arc
   and parallel-arc derivatives at `lat0`. Kills the fixed bias; leaves the residual across the cell's
   latitude span (an equirectangular model is still only exact at `lat0`).
2. **A real projection** (UTM / local transverse Mercator via `pyproj`) as the world conversion. Correct
   to centimetres over a cell. Cost: the conversion is no longer a single scale per axis, so `Quantizer`
   becomes a projection object rather than two numbers — a bigger interface change than #133's `scaleX`/
   `scaleY`, and it must stay strictly one-way (grid → world) so no rounding ever re-enters geometry.
3. Do nothing, and **state the ~0.65% honestly** wherever a metre is reported.

## 5. Промер (this task is under-specified without it — [[task-needs-check-sounding]])

- **In the ingest, not a scratch script** ([[diagnostics-into-base-code]]): report, per cell, the max
  deviation of the chosen conversion from true WGS84 geodesics over the cell's own bbox (corners +
  diagonals). That is the one number that ranks the options above and proves any fix.
- **Population:** that number swept over `data/enc/*.chart` — it grows with cell size and latitude, and
  the corpus spans Panama to arctic Alaska, so the worst cell is the one that decides.
- **Acceptance:** worst-cell deviation below charted precision (target: ≤ a few cm over a cell), and it
  must be *reported*, not assumed ([[worst-case-not-average]]).
- **Cross-check on real data** ([[verify-on-real-data]]): the fix must move `chart_audit` / `case1_cv`
  metre-valued outputs by the predicted ~0.5%, in the predicted direction. If the numbers do not move as
  predicted, the model is not understood — stop and look.

## 6. Note on scope

This is *not* "simplification of the source" in the #133 sense — the geometry is carried faithfully; only
its interpretation in metres is wrong. But it is a **distortion of the source's shape**, which is why the
author's "нельзя ничего искажать" applies to it too, and why it was worth writing down the day it was
found rather than filing it as a rounding detail.
