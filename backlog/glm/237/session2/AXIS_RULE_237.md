# AXIS_RULE_237 — task, contract and written targets for executor rB (#237 session 2)

Written by the orchestrator before any rB candidate (2026-12-21).

## Question

How should a channel axis and corridor be accepted from chart depths and isobaths (chart soundings,
TIN P1 depth `z_p1`, source depth contours) so that genuine shallow channels — including FAIRWY 1698
(`Korabel'nyy Channel`, RU5NTL01, 80 m wide, chart depths 4.3–5.7 m) and small non-fairway waterways
— are retained **without a global chart-depth quantile cut**, while TIN interpolation artifacts are
rejected? Which per-section evidence, source-spacing/uncertainty condition or contour/sounding
representation separates observation-supported channels from triangulation-dependent shapes?

Background (author): #236 used `z_deep = p50(z_p1) + 0.55 (p95 - p50)` as an axis gate. It was an
empirical patch, not a physical rule; it kills FAIRWY 1698 (recall 0.01) and real shallow channels.
Small channels outside fairways are acceptable if real chart depths and isobaths determine them; they
must not come from triangulation peculiarities. Removing the gate entirely (`prior/axis_prototype_236_deep0.py`)
recovers 1698 but adds false axes (an open basin control, a TIN wedge between dry walls).

You own the method. `prior/` holds the #236 final candidate, the deep0 diagnostic and a #237
self-review candidate R2 (`PRIOR_R2.md` lists its rule, measurements and known defects). You may start
from any of them or from scratch. `axis_prototype.py` initially equals R2.

## Contract (unchanged from #236)

`axis_prototype.py` exposes `detect(feat, scene) -> {'axes': [...], 'cells': bool (ny, nx)}`.
- `feat`: 2-D arrays from the `regions_bench` TSV without `d_wall`/`d_land`. `scene`: `ny, nx, dx,
  x0, y0, chart, name`; `scene['chart']` is a sanitized chart with only `META`, `CONTOUR`,
  `SOUNDING` (format: `F18/rA/chartio.py`).
- Each axis: ordered world `points` (N x 2, N >= 2), `width_m` (N, finite positive), `evidence`
  (N dicts with `status`, `margin_m`, `center_z`, `left_z`, `right_z`, `relief_m`, `n_samples`; extra
  keys allowed). `status` in `supported|weak|absent|insufficient`; missing data is `insufficient`,
  never silent success.
- `cells` only around supported/weak runs of emitted axes; 0 validation errors, 0 stray cells, 0
  axisless components (`axis_eval.py` checks).

## Hard constraints

- Channels from depths and isobaths only. Never use DRGARE/FAIRWY geometry, masks, labels or
  depths, chart DEPARE (including `zmin == zmax`), WALL, LAND, `d_wall`/`d_land`, or control masks
  inside `detect`. Control masks are evaluation truth only (through `axis_eval.py`/`case_eval.py`).
- **No global chart-depth quantile/percentile gate**: no axis acceptance threshold derived from the
  chart-wide depth distribution that rejects axes by their absolute depth. Thresholds must be in data
  units (dx, local sounding spacing, contour interval, published survey accuracy, local depth) and
  documented with a source where they are not derived.
- No scene/chart/rcid literals or per-chart overrides. Python stdlib + numpy only. Keep chart vertices
  and depths exact (read-only use of the chart and TIN grid).
- Work only inside this scratch. Do not read `../S236`, `../S237`, `../heldout`, `../S226`, other
  `../F*` directories, the git repository or project documents.

## Written targets

Hard (each missed target is reported as a measured limitation, not hidden):
1. Named cases (`python3 case_eval.py --classifier axis_prototype.py`): FAIRWY 1698 recall >= 0.80;
   `ru5ntl01_axis9_real_1p6m` coverage >= 0.70; `ru5ntl01_axis1_artifact` coverage == 0.00;
   US5BALAD axes 1–11: a per-axis decision by your stated rule with the measured margin reported.
2. Open synthetic controls (`axis_eval.py --mode controls`): channel controls centreline coverage
   >= 0.80, mean centre distance <= max(2 dx, 0.3 truth width), width ratio in [0.5, 2.0], IoU >= 0.40;
   `basin_dx10`/`flat_dx10` 0 cells / 0 axes.
3. Open limit controls (`axis_eval.py --mode controls --controls limit_controls`):
   `shallow_real_dx10` retained (IoU >= 0.40); `flat_pit_dx10` and `pit_chain_dx10` 0 axes (they
   are false positives of R2/#236 — the main open defect); `nan_strip_dx10` 0 cells inside the NaN
   strip x in [870, 930] m; `wall_gap_dx10`/`quay_gap_dx10` 0 axes.
4. Regression bars on all 11 tune charts (`axis_eval.py --mode tune`) against R2: no-label DRGARE
   <= 1,681; pooled recall >= 0.28 and corrected recall >= 0.36; contract clean on every chart;
   total runtime <= 300 s.

Stretch: AU439145 DRGARE 2281 recall >= 0.30 and pooled precision >= 0.17 without a global depth
gate and without breaking the hard targets.

Report in `RESULTS.md`: per-axis source-support census (sections observed by soundings, by isobath
geometry, bridged, unconstrained; inside vs outside control), where chart data do not constrain a
channel and what the rule decides there.

The orchestrator reruns its own copy of the scorer and holds closed synthetic variants of the
channel, basin/flat, closed pit, pit chain, shallow narrow channel and data-gap classes (other dx,
geometry, sounding density). You receive only PASS/FAIL per class.
