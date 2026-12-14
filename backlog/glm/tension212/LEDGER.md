# LEDGER — #212 Bracket-deviation clamp for tension free nodes

Goal: implement `--tension-bracket-deviation` (default off): clamp each free node within half its own
chart bracketing rung interval of the original-chart TIN P1 height; measure the #172 headline scenes,
the #207 iso x-ray and the #167 hold-out gate; promote only if the #161 artifacts and headline DoD pass.

- Checked out at `0995336` (post-#213); corpus `data-local/crossband_typed_194`.
- `headline_stage4` commands:
  - `--chart $D/trench_80.chart --truth-grid tests/fixtures/real/trench_80.grid --label trench_80
    --interval 1 --max-depth 300 --surface tension`
  - `--chart $T/GR3CFQQK.chart --truth-chart $T/GR5QQK01.chart --label GR3CFQQK --surface tension`
  - `--chart $T/GR4APP12.chart --truth-chart $T/GR5V6K02.chart --label GR4APP12 --surface tension`
  - candidate adds `--tension-bracket-deviation on`.
  Raw outputs `data-local/212/headline/{base,on}/`. `headline.tsv` has the `STATS` extract.
- Chart ladder finding: `trench_80.chart` has `CONTOUR 160,180,200,220,240,260,280` (20 m step), not 1 m.
  On 1520 free nodes the max |z - P1| inside the ladder is 7.19 m; half-interval is 10 m, so the bound
  never binds. (Trench has 20 boundary soundings; interior is contour-only.)
- Diagnostic fraction sweep (temporary env, not in tree): tolerance `f * (l2-l1)/2`:

| f | trench RMSE | trench >2 m % | GR3 RMSE | GR4 RMSE |
|---:|---:|---:|---:|---:|
| 1.0 (ticket rule) | 1.294 | 10.3 | 5.736 | 3.022 |
| 0.25 | 1.245 | — | 5.904 | 3.032 |
| 0.125 | 1.150 | — | 6.146 | 3.188 |
| 0.05 | 1.006 | — | 6.507 | 3.667 |
| 0.025 | 0.968 | — | 6.688 | 3.912 |

## Headline (before/after, `headline.tsv`)

| scene | metric | naive | base | on |
|---|---|---:|---:|---:|
| trench_80 | RMSE vs truth (m) | 0.973 | 1.294 | 1.294 |
| trench_80 | >2 m cells | 5.4 % | 10.3 % | 10.3 % |
| trench_80 | unexcused50 / maxTurn10 | 1 / 50.12 | 4 / 62.32 | 4 / 62.32 |
| GR3CFQQK | RMSE vs truth (m) | 6.925 | 5.727 | 5.736 |
| GR3CFQQK | >2 m cells | 65.5 % | 57.8 % | 57.9 % |
| GR4APP12 | RMSE vs truth (m) | 4.214 | 3.022 | 3.022 |
| GR4APP12 | >2 m cells | 51.3 % | 38.2 % | 38.2 % |
| all | invented-steepness >3 | 0 / 3 / 0 | 0 / 3 / 0 | 0 / 3 / 0 |

DoD headline: **NOT MET** — trench_80 stays at 10.3 % >2 m cells (target <= 5.4 %) and RMSE 1.294
(target <= 0.97 m). Wordings: `slope_invented_over3` is 0/3/0 for trench/GR3/GR4.

## #207 `.iso` x-ray (`iso_xray.tsv`)

`leadline densify <cell> <out.iso> 1.0 50 --surface tension [--tension-bracket-deviation on]`, then
`iso_quality --iso <out.iso> --chart <cell.chart>`.

| cell | tag | breaks/unexc | max unexc turn | closed loops | unsupported | unsup <100/300/1000 m |
|---|---|---|---|---:|---:|---|
| GR4APP12 | base | 8057 / 7024 | 175.9 | 699 | 9 | 4 / 8 / 9 |
| GR4APP12 | on | 8079 / 7049 | 176.3 | 701 | 9 | 4 / 8 / 9 |
| GR3CFQQK | base | 7415 / 6360 | 175.6 | 989 | 42 | 2 / 9 / 18 |
| GR3CFQQK | on | 7412 / 6354 | 175.6 | 995 | 46 | 2 / 9 / 19 |
| JP44MONC | base | 970 / 723 | 180.0 | 208 | 68 | 8 / 24 / 46 |
| JP44MONC | on | 970 / 718 | 180.0 | 205 | 67 | 9 / 24 / 46 |

No new false-ring class: unsupported loops 9->9 / 42->46 / 68->67, closed loops +2 / +6 / -3,
unexcused breaks +25 / -6 / -5. `level_mark` 2->2 / 5->6 / 29->29.

## #167 hold-out gate (`corpus_170_212.sh` on `crossband_typed_194`)

`OUT=data-local/212/corpus170_candidate DATA=.../crossband_typed_194 JOBS=3 CAP_MB=6000 bash
backlog/glm/tension212/corpus_170_212.sh` (tension variant adds `--tension-bracket-deviation on`; naive /
canonical / coarseonly reused from committed `corpus170_post196`). 17/17 tension cells OK, 0 failed.
`holdout_summary.md` / `.tsv`; per-pair compare `holdout.tsv`.

```
VERDICT variant=tension shape_geomean=0.9208 shape_ci95=[0.8349,0.9867] shape_signs better=6 worse=1
unchanged=0 of=7 shape_charts_worse_than_+5%=0 guard_geomean=0.9675 guard_ci95=[0.9348,0.9847]
guard_worst=1.0022 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=0 rule=MET
```

vs baseline `tension` (0.9207, CI [0.8347,0.9876], guard geomean 0.9643, worst 1.0022). Hold-out gate
itself passes, but per-chart shape is mixed (JP34NC8G +0.74 %, NO3B1208 +0.065 %, GR3 +0.175 %;
US3EC08M -0.61 %, AU439145 -0.29 %) and the headline DoD fails, so the flag remains opt-in and the
product default is untouched (#161).
