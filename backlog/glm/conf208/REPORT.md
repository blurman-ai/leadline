# #208 — confidence evidence term: before/after census

Baseline: `ae0bbd8` (`backlog/glm/conf208/before/*.stats`). After: the working tree with the #208
term (`backlog/glm/conf208/after/*.stats`). Commands are the three #172 scenes at `--surface tension`:

```sh
T=/home/localadm/projects/leadline/data-local/crossband_typed_194
D=/home/localadm/projects/leadline/data/enc/crossband
./build/release/headline_stage4 --chart $D/trench_80.chart --truth-grid tests/fixtures/real/trench_80.grid \
  --out trench_80.rows --label trench_80 --surface tension --interval 1 --max-depth 300
./build/release/headline_stage4 --chart $T/GR3CFQQK.chart --truth-chart $T/GR5QQK01.chart \
  --out GR3CFQQK.rows --label GR3CFQQK --surface tension
./build/release/headline_stage4 --chart $T/GR4APP12.chart --truth-chart $T/GR5V6K02.chart \
  --out GR4APP12.rows --label GR4APP12 --surface tension
```

## Term

`ConfidenceField` keeps the #171 composition and multiplies it by the #208 departure weight at the
sample point:

```
W = exp(-(3 * Δ / L)^2)
```

- `Δ = |surface depth − original-chart TIN P1 depth|` at the sample; deviations ≤
  `height_evidence::kCoplanarEpsM` (1 cm) are ignored.
- `L` is the depth interval between the two charted contour rungs bracketing that original-chart P1
  height (ladder from `strip_detail::ladderLevels`, outside the ladder W=1).
- No inserted free nodes (naive surface) or meshes with no inserted vertices skip the term (W=1).
- Field stays in [0, 1]; geometry and isobath coordinates are byte-identical before/after (checked on
  `PLAN SRC/NAIVE/PRODUCT/TRUTH`, `GRID zn/zp/zt`, `PROFILE zm/zp/zt`).

## Census (before → after)

| scene | `err_low_conf_share` (mass below 0.55) | `err_high_conf_share` | `confidence_low_fraction` (segments) | `conf_mean_measured` | `conf_mean_empty` | worst product−truth cell conf |
|---|---:|---:|---:|---:|---:|---:|
| trench_80 | 0.2521 → **0.3821** | 0.7479 → **0.6179** | 0.1191 → **0.1450** | 0.9979 → 0.9973 | 0.7675 → 0.7564 | 0.5510 → **0.2507** (7.68 m cell) |
| GR3CFQQK | 0.5933 → **0.6125** | 0.4067 → **0.3875** | 0.1840 → **0.2271** (+4.31 pts) | 0.9286 → 0.9264 | 0.4740 → 0.4563 | 0.9889 → 0.9889 (28.67 m cell) |
| GR4APP12 | 0.3751 → **0.3892** | 0.6249 → **0.6108** | 0.0367 → **0.0539** (+1.72 pts) | 0.9695 → 0.9693 | 0.5415 → 0.5345 | 0.7858 → 0.7858 (22.22 m cell) |

Depth RMSE and the worst-cell error are unchanged (`diff_product_truth_rmse` 1.2943 / 5.7267 / 3.0223 m);
only confidence changed. Measured-cell calibration is preserved (0.9973 / 0.9264 / 0.9693 against
0.9979 / 0.9286 / 0.9695 before; the GR3 baseline was already 0.9286 in these rows).

## DoD target check

| item | target | measured | verdict |
|---|---|---|---|
| trench high-conf error share | ≤ 0.50 | 0.6179 | miss |
| GR3 high-conf error share | ≤ 0.35 | 0.3875 | miss |
| GR4 high-conf error share | ≤ 0.30 | 0.6108 | structurally unreachable |
| hatching increase GR3/GR4 | ≤ +5 pts | +4.31 / +1.72 pts | met |
| synthetic 3× interval node | < 0.55 | test passes (exp(-81) factor) | met |
| geometry unchanged | byte-identical | verified | met |

**Why the GR4 numeric target cannot be met by a departure term.** On the GR4 window, 36.5 % of the
total squared error mass (and 36.5 % of the high-confidence error mass) sits in grid cells where the
product depth equals the naive chart P1 depth to 1e-9: those faces contain only original chart vertices,
so the spline did not depart from the chart at all; the error is the coarse chart disagreeing with the
fine truth cell (the #172 finding). Any term that is zero when the surface equals the chart P1 leaves
that floor above 30 %. Tightening the gain to meet trench/GR3 would inflate `confidence_low_fraction`
past the +5-point hatching guard on GR3/GR4: e.g. gain 16 (σ≈0.25 L) already gives GR3 +6.4 pts and
still trench high 0.574.
