# LEDGER — #213 Per-vertex tension length `L_t(x) = clamp(c · w(x), …)`

Goal (from the ticket): implement opt-in `--tension-scale-field` + `--tension-field-c`,
`L_t(x) = clamp(c · w(x), k_min · medianEdgeM, k_max · medianEdgeM)`, with `w(x)` the chart's local
bracket-strip width; calibrate `c ∈ {0.05, 0.07, 0.09}` on the 5-chart tune split, measure the two #201
sites, take one blind pass on the #167 hold-out split, and check `headline_stage4` on
`trench_80`/`GR3CFQQK`/`GR4APP12` plus `iso_quality --iso` (#207). Product default untouched (#161).

- Frozen corpus: `data-local/crossband_typed_194` (#196), `pairs_tune.txt` / `pairs_holdout.txt` from
  `backlog/glm/205/scripts/`. Same bench frame as #205: `--variant tension`, `--tension-pcg 2500`,
  `--densify-max-depth 0`, `--sample-step 25`, no `--tension-ref-originals`.
- **Промер (check sounding):**
  `bash backlog/glm/205/scripts/sweep.sh backlog/glm/205/scripts/pairs_tune.txt <TAG> --tension-scale-field on --tension-field-c <c>`
  then `python3 backlog/glm/205/scripts/summ.py data-local/205/<TAG>`; tables in this directory
  (`tune.tsv`, `holdout.tsv`, `sites.tsv`, `headline.tsv`, `iso_xray.tsv`), raw under `data-local/205/`
  and `data-local/213/`.
- `w(x)` is read from `LevelLines` built on the **solve chart** and the vertex's **original-chart TIN
  P1** depth (`trueP1` in `solveAndClampDepths`), never from the solution or proposal heights.
  `k_min = 0.5`, `k_max = 10.0` (the extreme scalar `tensionScale` band already swept in #205/#201).
  Vertices outside the chart ladder (`w = 0`) keep the scalar `tensionScale · medianEdgeM`.
- Operator: harmonic stiffness with per-vertex coefficient `a_i = boost_i / L_t(x_i)^2` on symmetric
  edge-averaged cotan weights (`scaleGraphForTension`), `epsHarm = 1.0`; the biharmonic term stays on
  the unchanged `g`. This reduces exactly to the scalar operator when `L_t` is constant.
- `LL_DIAG` prints `DIAG tension L_t=<median field> ... field=1 c=<c>` and
  `DIAG tension_field nodes=<n> fallback=<n> min=<m> median=<m> max=<m>`.

## Tune split (5 charts, whole-chart direction-1 mean / crop gate)

Baseline rerun on current `master` (`base213`) reproduces #205's `base` row exactly, so the default
surface is unchanged.

| chart | base d1 mean | c=0.05 | c=0.07 | c=0.09 | base gate → c=0.09 gate |
|---|---:|---:|---:|---:|---|
| AU439145 | 153.4 | 166.7 (+8.7%) | 162.6 (+6.0%) | 160.8 (+4.8%) | FAIL(maxStickTurn) → FAIL(maxTurn10,maxTurn3,maxStickTurn) |
| GR3CFQQK | 86.7 | 89.4 (+3.1%) | 87.9 (+1.4%) | 87.1 (+0.5%) | PASS → PASS |
| GR4APP12 | 120.6 | 147.1 (+22.0%) | 139.4 (+15.6%) | 135.1 (+12.0%) | PASS → PASS |
| JP34NC8G | 410.6 | 471.5 (+14.8%) | 436.5 (+6.3%) | 419.8 (+2.2%) | FAIL(5 reasons) → FAIL(same 5 reasons) |
| US3EC08M | 604.3 | 634.7 (+5.0%) | 624.8 (+3.4%) | 618.1 (+2.3%) | FAIL(wiggleRatio) → FAIL(wiggleRatio) |

Median field `L_t` at c=0.09: AU 96.3 m, GR3 122.0 m, GR4 195.4 m, JP34 146.8 m, US3E 519.8 m
(base scalar 212.8 / 337.4 / 207.5 / 303.7 / 791.6 m). Solver residuals stay `rN/b ≈ 1e-11…1e-13`.

**DoD verdict: KILL — no `c` meets the 2 % whole-chart rule.** At c=0.09 only GR3 (+0.5 %) is within
2 %; AU +4.8 %, GR4 +12.0 %, JP34 +2.2 %, US3E +2.3 %; c=0.07/c=0.05 are worse on every chart.
Crop verdicts are unchanged on GR3/GR4/JP34/US3E (US3E `wiggleRatio`, JP34's five reasons are structural
and named as such); AU's verdict stays FAIL but its reason list grows from `maxStickTurn` (structural)
to `maxTurn10,maxTurn3,maxStickTurn`. c=0.09 is the least-damaging point and is taken as the best `c` for
the remaining measurements; the field stays opt-in and no promotion is claimed.

## #201 frozen sites (`crossband_bench --holdout L --plot-center`, scored by `iso_quality`)

| site | tag | segs | maxTurn10 | spikes50 | unexc50 | maxUnexc10 | gate |
|---|---|---:|---:|---:|---:|---:|---|
| GR4APP12 100 m | base | 608 | 39.88 | 0 | 0 | 0.00 | PASS |
| GR4APP12 100 m | c=0.07 | 597 | 56.76 | 1 | 0 | 0.00 | FAIL(maxStickTurn) |
| GR4APP12 100 m | c=0.09 | 602 | 59.97 | 1 | 0 | 0.00 | FAIL(maxStickTurn) |
| JP44MONC 10 m | base | 58 | 115.92 | 5 | 5 | 115.92 | FAIL(5) |
| JP44MONC 10 m | c=0.07 | 70 | 71.09 | 5 | 5 | 71.09 | FAIL(5) |
| JP44MONC 10 m | c=0.09 | 70 | 102.39 | 3 | 3 | 102.39 | FAIL(5) |

Site outcome: JP44MONC improves (worst unexcused 115.9 → 102.4° at c=0.09, count 5 → 3; c=0.07 reaches
71.1° but keeps count 5); GR4APP12 keeps `unexc50 = 0` (no new unexcused break > 50°) but its crop gate
turns PASS → FAIL(maxStickTurn) at every `c`.

## Blind #167 hold-out pass (c=0.09; 12 pairs = 7 surfaces, `hold_base` from #205)

| chart | base d1 mean | c=0.09 | Δ | base unexc/max | c=0.09 unexc/max | base gate → c=0.09 gate |
|---|---:|---:|---:|---|---|---|
| NO3B1208 (3 pairs, new) | 453.3 | 455.3 | +0.4% | 4 / 117.7° | **0 / 0°** | FAIL(5) → FAIL(wiggleRatio) |
| JP44MONC (2, new) | 88.5 | 95.3 | +7.7% | 19 / 165.7° | **3 / 106.3°** | FAIL(4) → FAIL(spikes50,maxTurn10,maxTurn3,wiggleRatio) |
| GR3CFQQK | 86.7 | 87.1 | +0.5% | 0 / 0° | 0 / 0° | PASS → PASS |
| GR4APP12 | 120.6 | 135.1 | +12.0% | 0 / 0° | 0 / 0° | PASS → PASS |
| JP34NC8G | 410.6 | 419.8 | +2.2% | 28 / 107.0° | 23 / 111.2° | FAIL(5) → FAIL(5) |
| AU439145 (2) | 153.4 | 160.8 | +4.8% | 1 / 53.1° | 1 / 61.3° | FAIL(maxStickTurn) → FAIL(maxTurn10,maxTurn3,maxStickTurn) |
| US3EC08M (2) | 604.3 | 618.1 | +2.3% | 0 / 0° | 0 / 0° | FAIL(wiggleRatio) → FAIL(wiggleRatio) |

The blind pass reproduces the tune-side shape: NO3B1208/JP44MONC/JP34 reduce unexcused breaks, but
whole-chart means move outside 2 % on 4 of 5 coarse charts and AU's worst unexcused break worsens
53.1 → 61.3°. Not promotable.

## Headline `headline_stage4` (`--surface tension`, defaults; base = current master, c09 = field on c=0.09)

| scene | metric | naive | base | c=0.09 |
|---|---|---:|---:|---:|
| trench_80 | depth RMSE vs truth (m) | 0.973 | 1.294 | **1.052** |
| trench_80 | cells > 2 m error | 5.4% | 10.3% | **6.6%** |
| trench_80 | unexcused50 / maxTurn10 | 1 / 50.12° | 4 / 62.32° | 4 / 56.28° |
| GR3CFQQK | depth RMSE vs truth (m) | 6.925 | **5.727** | 6.656 |
| GR3CFQQK | unexcused50 / maxTurn10 | 832 / 180.0° | 461 / 179.13° | 486 / 158.13° |
| GR4APP12 | depth RMSE vs truth (m) | 4.214 | **3.022** | 3.810 |
| GR4APP12 | unexcused50 / maxTurn10 | 156 / 176.04° | 123 / 176.63° | 134 / 166.59° |

`trench_80` field diagnostics: `medianEdge 153.9 m`, median field `L_t 114.2 m` (min 77.0, max 332.4)
against the scalar default `384.9 m` (`ts 2.5`) — the shorter tension removes 60 % of the #212 excess
over naive (excess RMSE 0.321 → 0.079 m; >2 m cells 10.3 → 6.6 % vs naive 5.4 %). It does **not** fully
meet #212's DoD (RMSE still above naive 0.973, and GR3/GR4 RMSE worsens from 5.73/3.02 to 6.66/3.81).
#213 is therefore a partial cure for the overshoot, not a promotion.

## #207 `.iso` x-ray (`leadline densify <cell> <iso> 1.0 50`, base vs c=0.09)

| cell | tag | breaks/unexc | max unexc turn | closed loops | unsupported | unsup <100/300/1000 m |
|---|---|---|---:|---:|---:|---|
| GR4APP12 | base | 8057 / 7024 | 175.9° | 699 | 9 | 4 / 8 / 9 |
| GR4APP12 | c=0.09 | 8147 / 7101 | 178.1° | 709 | **3** | 2 / 3 / 3 |
| JP44MONC | base | 970 / 723 | 180.0° | 208 | 68 | 8 / 24 / 46 |
| JP44MONC | c=0.09 | 972 / 740 | 180.0° | 217 | 69 | 8 / 26 / 46 |
| GR3CFQQK | base | 7415 / 6360 | 175.6° | 989 | 42 | 2 / 9 / 18 |
| GR3CFQQK | c=0.09 | 7798 / 6690 | 173.8° | 1036 | 36 | 4 / 6 / 10 |

The small-loop/unsupported-ring axis improves slightly on GR3/GR4 (GR4 unsupported 9 → 3), while total
unexcused breaks rise on all three and JP44MONC's loop counts do not improve.
