# 134 — The ingest "projection" is a sphere with one parallel: every metre we report is ~0.65% wrong

> **Parked 2026-12-21 (product push): corpus geodesic audit (`tools/enc_metric_audit.py`) is landed; one-way WGS84 `(lon, lat)` recovery via `GEOREF` is handled in #243 without changing internal grid scales.**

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

## 7. Measurement landed — diagnostic only (2026-12-09)

**Instrument.** `tools/enc_metric_audit.py` is now the durable ingest diagnostic. It is also wired into
`tools/enc_to_chart.py` behind the explicit optional flag `--metric-audit`; without that flag ingest output and
behaviour are unchanged. The audit reads the chart `GEOREF`/per-axis `META`, reconstructs the contour-derived
cell bbox (the same bbox source as ingest when DEPCNT exists), cross-checks `mx` against
`111320*cos(lat_mid)`, and compares planar endpoint distances induced by each conversion with WGS84 inverse
geodesics from PROJ `geod` (Karney/GeographicLib). The dense probe is a 17×17 lattice, all 41 616 point pairs
per cell; the four full bbox edges and two full diagonals are also reported separately. A local transverse
Mercator is PROJ `+proj=tmerc` centred on the cell, `k0=1`. Both candidate conversions are diagnostics only;
neither is wired into product.

**Population and command.** All 24 real ENC cells available in this worktree with both `.000` and `.chart`
under `data/enc/crossband` (the synthetic `trench_80.chart` is excluded):

```
files=$(for f in data/enc/crossband/*.chart; do base=${f%.chart}; [ -f "$base.000" ] && printf '%s\n' "$f"; done)
python3 tools/enc_metric_audit.py $files
```

Dense lattice: 16 divisions/axis (41616 point pairs per cell); full bbox edges/diagonals are reported separately.

| cell | lat mid | span lon×lat (deg) | geodesic W×H (km) | current worst sampled | WGS84-axis worst sampled | local-TM worst sampled |
|---|---:|---:|---:|---:|---:|---:|
| AU439145.chart | -38.4894 | 1.0000×0.9789 | 87.2×108.7 | -699.333 m (-0.7962%) | +593.790 m (+0.6853%) | +2.545 m (+0.0023%) |
| AU5CPT01.chart | -38.3527 | 0.0196×0.0185 | 1.7×2.1 | +5.853 m (+0.2854%) | +0.218 m (+0.0127%) | +0.02 mm (+0.0000%) |
| AU5HAS01.chart | -38.3127 | 0.0483×0.0500 | 4.2×5.6 | +15.880 m (+0.2861%) | +1.452 m (+0.0344%) | +0.31 mm (+0.0000%) |
| AU5HIN01.chart | -38.3789 | 0.0371×0.0308 | 3.2×3.4 | +9.754 m (+0.2850%) | +0.689 m (+0.0212%) | +0.11 mm (+0.0000%) |
| GR3CFQQK.chart | 38.0000 | 1.0000×1.0000 | 87.8×111.0 | -703.671 m (-0.7958%) | +600.124 m (+0.6880%) | +2.635 m (+0.0024%) |
| GR4APP12.chart | 39.2767 | 0.4344×0.4862 | 37.5×54.0 | -179.319 m (-0.4767%) | +129.921 m (+0.3478%) | +0.233 m (+0.0004%) |
| GR5QQK01.chart | 37.9698 | 0.1389×0.0850 | 12.2×9.4 | +27.549 m (+0.2920%) | +7.040 m (+0.0577%) | +4.33 mm (+0.0000%) |
| GR5QQK08.chart | 37.9642 | 0.1206×0.0917 | 10.6×10.2 | +29.719 m (+0.2921%) | +6.591 m (+0.0622%) | +3.52 mm (+0.0000%) |
| GR5V6K02.chart | 39.1356 | 0.0324×0.0157 | 2.8×1.7 | +4.742 m (+0.2720%) | +0.311 m (+0.0111%) | +0.04 mm (+0.0000%) |
| GR5V6K03.chart | 39.1826 | 0.1018×0.1217 | 8.8×13.5 | +36.626 m (+0.2712%) | +7.585 m (+0.0863%) | +3.21 mm (+0.0000%) |
| JP34NC8G.chart | 34.5000 | 1.0000×1.0000 | 91.8×110.9 | -642.692 m (-0.6957%) | +552.193 m (+0.6049%) | +2.882 m (+0.0026%) |
| JP44MONC.chart | 33.8767 | 0.5000×0.2467 | 46.3×27.4 | -114.314 m (-0.2468%) | +66.697 m (+0.1444%) | +0.180 m (+0.0007%) |
| JP54MONC.chart | 33.6257 | 0.1381×0.0355 | 12.8×3.9 | -15.720 m (-0.1227%) | +2.626 m (+0.0205%) | +2.26 mm (+0.0000%) |
| JP54MOND.chart | 33.6200 | 0.0254×0.0400 | 2.4×4.4 | +16.182 m (+0.3647%) | +0.544 m (+0.0231%) | +0.08 mm (+0.0000%) |
| JP54NC8H.chart | 34.1667 | 0.2500×0.1665 | 23.1×18.5 | +65.712 m (+0.3557%) | +22.663 m (+0.0984%) | +0.030 m (+0.0002%) |
| JP54NC8J.chart | 34.1408 | 0.1742×0.2185 | 16.1×24.2 | +86.311 m (+0.3562%) | +20.708 m (+0.1290%) | +0.019 m (+0.0001%) |
| NO3B1208.chart | 62.0000 | 2.0000×2.0000 | 104.8×222.9 | -3687.605 m (-3.4078%) | +3454.927 m (+3.4092%) | +7.494 m (+0.0034%) |
| NO5D1211.chart | 61.2600 | 0.0516×0.4205 | 2.8×46.9 | -48.026 m (-0.1023%) | +18.506 m (+0.6733%) | +1.10 mm (+0.0000%) |
| NO5D1311.chart | 61.7078 | 0.4595×0.4156 | 24.3×46.3 | -226.382 m (-0.9251%) | +163.753 m (+0.6783%) | +0.084 m (+0.0002%) |
| NO5E1209.chart | 61.0217 | 0.1764×0.0433 | 9.5×4.8 | -30.928 m (-0.3239%) | +6.508 m (+0.0683%) | +1.35 mm (+0.0000%) |
| US3EC08M.chart | 38.1333 | 0.8796×2.6667 | 77.1×296.0 | -1479.719 m (-1.8851%) | +1424.070 m (+1.8814%) | +5.416 m (+0.0018%) |
| US5BALAD.chart | 39.1125 | 0.0750×0.0750 | 6.5×8.3 | +22.678 m (+0.2724%) | +3.439 m (+0.0531%) | +1.08 mm (+0.0000%) |
| US5BALAE.chart | 39.1125 | 0.0750×0.0750 | 6.5×8.3 | +22.678 m (+0.2724%) | +3.439 m (+0.0531%) | +1.08 mm (+0.0000%) |
| US5BALAF.chart | 39.1125 | 0.0750×0.0750 | 6.5×8.3 | +22.678 m (+0.2724%) | +3.439 m (+0.0531%) | +1.08 mm (+0.0000%) |

Worst cell per candidate (dense-lattice absolute signed deviation):
- **current_equirectangular**: `NO3B1208.chart` -3687.605 m (-3.4078%) at `(4.0000000,61.0000000)->(6.0000000,61.0000000)`
- **wgs84_axis_derivatives**: `NO3B1208.chart` +3454.927 m (+3.4092%) at `(4.0000000,63.0000000)->(6.0000000,63.0000000)`
- **local_tmerc**: `NO3B1208.chart` +7.494 m (+0.0034%) at `(4.0000000,61.0000000)->(4.0000000,63.0000000)`

Required bbox span detail for worst current cell `NO3B1208.chart`:
| probe | current | WGS84-axis derivatives | local transverse Mercator |
|---|---:|---:|---:|
| south_edge | -3687.605 m (-3.4078%) | -3414.263 m (-3.1552%) | +1.293 m (+0.0012%) |
| east_edge | -251.022 m (-0.1126%) | +0.126 m (+0.0001%) | +7.494 m (+0.0034%) |
| north_edge | +3181.586 m (+3.1395%) | +3454.927 m (+3.4092%) | +1.062 m (+0.0010%) |
| west_edge | -251.022 m (-0.1126%) | +0.126 m (+0.0001%) | +7.494 m (+0.0034%) |
| diagonal_sw_ne | -315.343 m (-0.1280%) | +28.200 m (+0.0115%) | +2.768 m (+0.0011%) |
| diagonal_nw_se | -315.343 m (-0.1280%) | +28.200 m (+0.0115%) | +2.768 m (+0.0011%) |

### What the measurement settles

- The current conversion is nowhere near charted precision on any available cell: even the smallest cell
  (AU5CPT01, geodesic size 1.7×2.1 km) has a worst sampled deviation of **5.853 m**. Corpus worst is
  **NO3B1208: −3687.605 m (−3.4078%)** on the south edge, with the north edge opposite in sign at
  **+3181.586 m (+3.1395%)** — the distortion is strongly anisotropic and latitude-dependent, not a benign scale.
- WGS84 per-axis derivatives remove the fixed meridian bias (NO3B1208 vertical edges drop to **+0.126 m**
  over 222.9 km), but they do not solve the parallel-scale variation: the same cell's north edge is
  **+3454.927 m (+3.4092%)**. No cell in this corpus reaches ≤5 cm worst deviation with that cheap conversion.
- A cell-centred local transverse Mercator is millimetre-level on narrow/small cells: **14/24 cells ≤1 cm**,
  **15/24 ≤3 cm**, **16/24 ≤5 cm**. It is not a corpus-wide few-cm answer: AU/GR/JP 1° overview cells are
  **2.5–2.9 m**, US3EC08M is **5.416 m**, and NO3B1208 is **7.494 m**. The error grows primarily with
  east-west width/distance from the projection centre; latitude span alone does not determine it (narrow but
  46.9 km-tall NO5D1211 is 1.10 mm).
- Therefore “≤ a few cm over every cell” is **not plausible** with either cheap per-axis scales or one
  cell-level transverse-Mercator interpretation. It is plausible only for small/narrow cells with a local
  projection. The open product decision is now sharper: accept/report larger error on large overview cells,
  use a piecewise/local metric frame, or define a weaker cell-level error budget. That is a Quantizer/output
  design decision and remains outside this measurement commit.
