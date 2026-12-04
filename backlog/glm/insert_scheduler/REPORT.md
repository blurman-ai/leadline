# #153 — canonical insertion scheduler on the 15-pair crossband corpus

Generated 2026-12-04 by `summarize_corpus_153.py` from `corpus153/`. Same pairs as the #152 corpus. Metric: Band-5 SOUNDG RMSE (metres) of the coarse Band 3/4 surface at the Band-5 sounding positions. A ratio is variant / baseline: below 1.0000 is better. Promotion rule as in #152: geomean < 1.0 and no cell above +2%.

Historical references on the same pairs (not re-run here): #152 greedy edge-split geomean 1.0010 (worst 1.0096) at budget 1024; strip ears-only 1.050 and its best knob combination 1.003 at the strip default budget (max(1024, node count) — far more points than 1024 on big charts).

How to read the variants:

- `coarseonly` inserts P1 points only. They carry no height evidence, so whatever it moves is the
  Lawson flips of its insertions — the control for every other variant.
- `earsonly` carries every height change; `sched` is both sources; `guardoff` is `sched` without the
  #150 sounding guard; `link025` changes only which coarse faces are picked.
- `strip` is the existing strip path taking flat ears in census order at the SAME budget (1024).
  `guardoff` against `strip` isolates the selection mechanism: ranked live candidates versus a
  static census, both without a guard.
- `sched4096`, `guardoff4096` ask whether 1024 is simply too few points.

## Band-5 SOUNDG RMSE (m)

| pair | naive | sched | coarseonly | guardoff | strip | earsonly | link025 | sched4096 | guardoff4096 | truth soundings | naive nodes |
|---|---|---|---|---|---|---|---|---|---|---|---|
| JP34NC8G__JP54NC8H | 8.507 | 8.462 | 8.464 | 8.506 | 8.438 | 8.499 | 8.481 | 8.457 | 8.441 | 3862 | 48496 |
| JP34NC8G__JP54NC8J | 12.935 | 12.877 | 12.865 | 12.923 | 12.914 | 12.933 | 12.976 | 12.954 | 12.980 | 3617 | 48496 |
| GR3CFQQK__GR5QQK01 | 6.308 | 6.272 | 6.276 | 6.229 | 6.273 | 6.306 | 6.286 | 6.260 | 6.198 | 2089 | 70165 |
| GR3CFQQK__GR5QQK08 | 7.541 | 7.146 | 7.451 | 7.083 | 7.489 | 7.192 | 7.162 | 7.151 | 7.059 | 2075 | 70165 |
| GR4APP12__GR5V6K02 | 4.341 | 4.342 | 4.342 | 4.324 | 4.350 | 4.341 | 4.359 | 4.383 | 4.359 | 294 | 46470 |
| GR4APP12__GR5V6K03 | 8.213 | 8.165 | 8.160 | 8.061 | 8.167 | 8.203 | 8.210 | 8.156 | 8.038 | 1794 | 46470 |
| NO3B1208__NO5D1211 | 34.273 | 34.273 | 34.273 | 34.273 | 37.038 | 34.273 | 34.273 | 34.467 | 34.273 | 402 | 178007 |
| NO3B1208__NO5D1311 | 19.492 | 19.492 | 19.492 | 19.409 | 19.335 | 19.492 | 19.681 | 19.681 | 19.409 | 253 | 178007 |
| NO3B1208__NO5E1209 | 16.195 | 16.185 | 16.149 | 16.097 | 16.195 | 16.185 | 16.185 | 16.139 | 16.068 | 431 | 178007 |
| AU439145__AU5CPT01 | 1.130 | 1.133 | 1.136 | 1.124 | 1.126 | 1.128 | 1.128 | 1.133 | 1.127 | 90 | 279593 |
| AU439145__AU5HAS01 | 1.457 | 1.453 | 1.453 | 1.458 | 1.458 | 1.457 | 1.457 | 1.441 | 1.440 | 417 | 279593 |
| AU439145__AU5HIN01 | 1.839 | 1.850 | 1.848 | 1.813 | 1.843 | 1.839 | 1.850 | 1.850 | 1.832 | 349 | 279593 |
| US3EC08M__US5BALAD | 1.136 | 1.134 | 1.138 | 1.137 | 1.130 | 1.134 | 1.134 | 1.136 | 1.137 | 624 | 179700 |
| US3EC08M__US5BALAE | 1.011 | 1.000 | 1.002 | 1.002 | 1.009 | 1.004 | 1.004 | 0.997 | 0.997 | 287 | 179700 |
| US3EC08M__US5BALAF | 1.513 | 1.513 | 1.513 | 1.513 | 1.546 | 1.513 | 1.512 | 1.512 | 1.512 | 548 | 179700 |

## Ratio vs naive (1.0000 = no change)

| pair | sched | coarseonly | guardoff | strip | earsonly | link025 | sched4096 | guardoff4096 |
|---|---|---|---|---|---|---|---|---|
| JP34NC8G__JP54NC8H | 0.9947 | 0.9949 | 0.9999 | 0.9919 | 0.9991 | 0.9969 | 0.9941 | 0.9922 |
| JP34NC8G__JP54NC8J | 0.9955 | 0.9946 | 0.9991 | 0.9984 | 0.9998 | 1.0032 | 1.0015 | 1.0035 |
| GR3CFQQK__GR5QQK01 | 0.9943 | 0.9949 | 0.9875 | 0.9945 | 0.9997 | 0.9965 | 0.9924 | 0.9826 |
| GR3CFQQK__GR5QQK08 | 0.9476 | 0.9881 | 0.9393 | 0.9931 | 0.9537 | 0.9497 | 0.9483 | 0.9361 |
| GR4APP12__GR5V6K02 | 1.0002 | 1.0002 | 0.9961 | 1.0021 | 1.0000 | 1.0041 | 1.0097 | 1.0041 |
| GR4APP12__GR5V6K03 | 0.9942 | 0.9935 | 0.9815 | 0.9944 | 0.9988 | 0.9996 | 0.9931 | 0.9787 |
| NO3B1208__NO5D1211 | 1.0000 | 1.0000 | 1.0000 | 1.0807 | 1.0000 | 1.0000 | 1.0057 | 1.0000 |
| NO3B1208__NO5D1311 | 1.0000 | 1.0000 | 0.9957 | 0.9919 | 1.0000 | 1.0097 | 1.0097 | 0.9957 |
| NO3B1208__NO5E1209 | 0.9994 | 0.9972 | 0.9939 | 1.0000 | 0.9994 | 0.9994 | 0.9965 | 0.9922 |
| AU439145__AU5CPT01 | 1.0027 | 1.0053 | 0.9947 | 0.9965 | 0.9982 | 0.9982 | 1.0027 | 0.9973 |
| AU439145__AU5HAS01 | 0.9973 | 0.9973 | 1.0007 | 1.0007 | 1.0000 | 1.0000 | 0.9890 | 0.9883 |
| AU439145__AU5HIN01 | 1.0060 | 1.0049 | 0.9859 | 1.0022 | 1.0000 | 1.0060 | 1.0060 | 0.9962 |
| US3EC08M__US5BALAD | 0.9982 | 1.0018 | 1.0009 | 0.9947 | 0.9982 | 0.9982 | 1.0000 | 1.0009 |
| US3EC08M__US5BALAE | 0.9891 | 0.9911 | 0.9911 | 0.9980 | 0.9931 | 0.9931 | 0.9862 | 0.9862 |
| US3EC08M__US5BALAF | 1.0000 | 1.0000 | 1.0000 | 1.0218 | 1.0000 | 0.9993 | 0.9993 | 0.9993 |

## Ratio vs coarseonly (the height evidence on top of the flip effect)

| pair | sched | guardoff | earsonly | strip |
|---|---|---|---|---|
| JP34NC8G__JP54NC8H | 0.9998 | 1.0050 | 1.0041 | 0.9969 |
| JP34NC8G__JP54NC8J | 1.0009 | 1.0045 | 1.0053 | 1.0038 |
| GR3CFQQK__GR5QQK01 | 0.9994 | 0.9925 | 1.0048 | 0.9995 |
| GR3CFQQK__GR5QQK08 | 0.9591 | 0.9506 | 0.9652 | 1.0051 |
| GR4APP12__GR5V6K02 | 1.0000 | 0.9959 | 0.9998 | 1.0018 |
| GR4APP12__GR5V6K03 | 1.0006 | 0.9879 | 1.0053 | 1.0009 |
| NO3B1208__NO5D1211 | 1.0000 | 1.0000 | 1.0000 | 1.0807 |
| NO3B1208__NO5D1311 | 1.0000 | 0.9957 | 1.0000 | 0.9919 |
| NO3B1208__NO5E1209 | 1.0022 | 0.9968 | 1.0022 | 1.0028 |
| AU439145__AU5CPT01 | 0.9974 | 0.9894 | 0.9930 | 0.9912 |
| AU439145__AU5HAS01 | 1.0000 | 1.0034 | 1.0028 | 1.0034 |
| AU439145__AU5HIN01 | 1.0011 | 0.9811 | 0.9951 | 0.9973 |
| US3EC08M__US5BALAD | 0.9965 | 0.9991 | 0.9965 | 0.9930 |
| US3EC08M__US5BALAE | 0.9980 | 1.0000 | 1.0020 | 1.0070 |
| US3EC08M__US5BALAF | 1.0000 | 1.0000 | 1.0000 | 1.0218 |

## Geomeans vs naive

| variant | geomean | worst cell | cells > +2% | cells < −2% | cells run | vs coarseonly | rule (< 1.0, worst <= 1.02) |
|---|---|---|---|---|---|---|---|
| `sched` — scheduler defaults (guard on, link 1.0, both sources), budget 1024 | 0.9945 | 1.0060 `AU439145__AU5HIN01` | 0 | 1 | 15/15 | 0.9969 | MET |
| `coarseonly` — coarse-face source alone (P1): the flip-effect control | 0.9976 | 1.0053 `AU439145__AU5CPT01` | 0 | 0 | 15/15 | 1.0000 | MET |
| `guardoff` — scheduler, ear guard off, budget 1024 | 0.9910 | 1.0009 `US3EC08M__US5BALAD` | 0 | 1 | 15/15 | 0.9934 | MET |
| `strip` — strip_refine ears in census order, budget 1024 | 1.0038 | 1.0807 `NO3B1208__NO5D1211` | 2 | 0 | 15/15 | 1.0063 | NOT MET |
| `earsonly` — flat-ear source alone, budget 1024 | 0.9959 | 1.0000 `GR4APP12__GR5V6K02` | 0 | 1 | 15/15 | 0.9984 | MET |
| `link025` — scheduler with link factor 0.25, budget 1024 | 0.9968 | 1.0097 `NO3B1208__NO5D1311` | 0 | 1 | 15/15 | 0.9993 | MET |
| `sched4096` — scheduler defaults, budget 4096 | 0.9955 | 1.0097 `NO3B1208__NO5D1311` | 0 | 1 | 15/15 | 0.9979 | MET |
| `guardoff4096` — scheduler, ear guard off, budget 4096 | 0.9901 | 1.0041 `GR4APP12__GR5V6K02` | 0 | 2 | 15/15 | 0.9925 | MET |

## Geomean vs naive by region

| region | sched | coarseonly | guardoff | strip | earsonly | link025 | sched4096 | guardoff4096 |
|---|---|---|---|---|---|---|---|---|
| JP (2) | 0.9951 | 0.9948 | 0.9995 | 0.9951 | 0.9995 | 1.0001 | 0.9978 | 0.9978 |
| GR (4) | 0.9838 | 0.9942 | 0.9758 | 0.9960 | 0.9878 | 0.9873 | 0.9856 | 0.9751 |
| NO (3) | 0.9998 | 0.9991 | 0.9966 | 1.0234 | 0.9998 | 1.0030 | 1.0040 | 0.9960 |
| AU (3) | 1.0020 | 1.0025 | 0.9937 | 0.9998 | 0.9994 | 1.0014 | 0.9992 | 0.9939 |
| US (3) | 0.9958 | 0.9976 | 0.9973 | 1.0048 | 0.9971 | 0.9969 | 0.9951 | 0.9954 |

## Inserted points and cost

| pair | sched: coarse / ears | guardoff: ears | earsonly: ears | strip: inserted | sched4096: coarse / ears | sched wall s | max RSS MB |
|---|---|---|---|---|---|---|---|
| JP34NC8G__JP54NC8H | 799.0 / 225 | 959 | 217 | 1024.0 | 3867.0 / 229.0 | 5.4 | 126 |
| JP34NC8G__JP54NC8J | 799.0 / 225 | 959 | 217 | 1024.0 | 3867.0 / 229.0 | 5.3 | 126 |
| GR3CFQQK__GR5QQK01 | 879.0 / 145 | 1024 | 143 | 1024.0 | 3951.0 / 145.0 | 7.4 | 181 |
| GR3CFQQK__GR5QQK08 | 879.0 / 145 | 1024 | 143 | 1024.0 | 3951.0 / 145.0 | 7.5 | 185 |
| GR4APP12__GR5V6K02 | 900.0 / 124 | 1024 | 122 | 1024.0 | 3972.0 / 124.0 | 3.9 | 127 |
| GR4APP12__GR5V6K03 | 900.0 / 124 | 1024 | 122 | 1024.0 | 3972.0 / 124.0 | 4.1 | 130 |
| NO3B1208__NO5D1211 | 391.0 / 633 | 1024 | 630 | 1024.0 | 3452.0 / 644.0 | 38.1 | 397 |
| NO3B1208__NO5D1311 | 391.0 / 633 | 1024 | 630 | 1024.0 | 3452.0 / 644.0 | 37.9 | 396 |
| NO3B1208__NO5E1209 | 391.0 / 633 | 1024 | 630 | 1024.0 | 3452.0 / 644.0 | 38.3 | 402 |
| AU439145__AU5CPT01 | 665.0 / 359 | 1024 | 357 | 1024.0 | 3731.0 / 365.0 | 59.6 | 633 |
| AU439145__AU5HAS01 | 665.0 / 359 | 1024 | 357 | 1024.0 | 3731.0 / 365.0 | 59.2 | 633 |
| AU439145__AU5HIN01 | 665.0 / 359 | 1024 | 357 | 1024.0 | 3731.0 / 365.0 | 61.5 | 634 |
| US3EC08M__US5BALAD | 752.0 / 272 | 705 | 263 | 1024.0 | 3798.0 / 298.0 | 16.1 | 358 |
| US3EC08M__US5BALAE | 752.0 / 272 | 705 | 263 | 1024.0 | 3798.0 / 298.0 | 16.0 | 358 |
| US3EC08M__US5BALAF | 752.0 / 272 | 705 | 263 | 1024.0 | 3798.0 / 298.0 | 16.1 | 358 |

Finished cells: 135 of 135; summed wall time 2773 s; slowest cell 73.3 s `AU439145__AU5HIN01.sched4096`; peak RSS 634 MB `AU439145__AU5HIN01.guardoff4096`.

## Cells not finished

- none: all 135 cells finished

## Interpretation

**Q1, the scheduler vs naive.** `sched` vs naive: geomean 0.9945, worst 1.0060 (`AU439145__AU5HIN01`),
0 cells above +2%, rule MET; vs `coarseonly`: geomean 0.9969, worst 1.0022 (`NO3B1208__NO5E1209`), also
MET. The honest comparison for "the scheduler helps" is against `coarseonly`: merely inserting 1024
P1 points already moves the surface through Lawson flips, so only the 0.9969 residual is attributable
to the scheduler's own mechanism (ranked ears with height evidence).

**Q2, the flip effect.** `coarseonly` geomean 0.9976; cells outside ±0.5%: `GR5QQK08` 0.9881,
`US5BALAE` 0.9911, `GR5V6K03` 0.9935, `JP54NC8J` 0.9946, `JP54NC8H` 0.9949, `GR5QQK01` 0.9949 (below
0.995), `AU5CPT01` 1.0053 (above 1.005). In words: about half of `sched`'s 0.55% win over naive is
re-triangulation — any 1024-point insertion buys ~0.24% on this corpus, from −1.2% to +0.5% per cell.

**Q3, the height evidence.** `earsonly`/`coarseonly` by region: JP 1.0047, GR3 0.9848, GR4 1.0025,
NO 1.0007, AU 0.9970, US 0.9995 (overall 0.9984) — the sign matches `sched`/`coarseonly` (0.9969)
only where the effect is real (GR3, −1.5%); elsewhere both sit within ±0.5% of neutral, and on JP the
signs differ (+0.5% vs +0.03%). Ears insert fewest points on GR4 (122 per pair; GR3 143, JP 217, US
263, AU 357, NO 630).

**Q4, the guard.** `guardoff` differs from `sched` by more than 0.5% on 7 of 15 pairs — guard off
better on `GR5V6K03` 0.9873, `AU5HIN01` 0.9800, `GR5QQK08` 0.9912, `AU5CPT01` 0.9921, `GR5QQK01`
0.9931, `NO5E1209` 0.9946; guard on better only on `JP54NC8H` 1.0052. No `guardoff` cell is above
+2% (worst 1.0009, `US5BALAD`); geomean 0.9910 vs `sched` 0.9945 — with the guard off the budget
goes to ~952 ears instead of 319, and the off-regime is better on 8 of 15 pairs, worse on 5, equal on 2.

**Q5, selection at equal budget.** `guardoff_over_strip geomean=0.9872 worst=1.0081(JP34NC8G__JP54NC8H)`:
ranked live selection beat census order on 10 of 15 pairs — by −7.5% on `NO3B1208__NO5D1211`, −5.4%
on `GR5QQK08`, −2.1% on `US5BALAF`, −1.6% on `AU5HIN01`; census order won only on `JP54NC8H` (+0.8%),
`US5BALAD` (+0.6%), `NO5D1311` (+0.4%). The two strip cells above +2% vs naive (`NO5D1211` 1.0807,
`US5BALAF` 1.0218) are exactly where the live ranking avoids the worst insertions.

**Q6, density and the link factor.** Geomeans: `sched4096`/`sched` 1.0010, `guardoff4096`/`guardoff`
0.9991, `link025`/`sched` 1.0023 — no directional gain from 4× budget or link 0.25. Individual cells
move beyond 0.3% in both directions (5 for sched4096, 8 for guardoff4096, 6 for link025), extremes:
sched4096 +0.97% `NO5D1311` / −0.83% `AU5HAS01`; guardoff4096 +1.05% `AU5HIN01` / −1.23% `AU5HAS01`;
link025 +0.97% `NO5D1311` / −0.44% `AU5CPT01`; on `NO5D1211`, `NO5E1209`, `AU5HIN01`, `US5BALAD`
link025 prints `sched`'s RMSE unchanged.

**Q7, suspicions.** (a) `strip` is the only NOT-MET variant (geomean 1.0038, cells +8.1% `NO5D1211`
and +2.2% `US5BALAF`) — census order can pick insertions the live ranking would refuse. (b) More ears
and better: `guardoff` (~952 ears) is better than `sched` (319) on 8 of 15 pairs and worse on 5, yet
the guard wins on JP — the guard's value is chart-specific. (c) The probe is too coarse on several
pairs: `AU5CPT01` truth_n=90, `GR5V6K02` 294, NO 253–431 against 178k nodes. On `NO5D1211` all five
1024-budget scheduler variants print the naive RMSE to three decimals (34.273); on `NO5D1311` `sched`,
`coarseonly`, `earsonly`, `link025` do (19.492); `sched4096` equals `sched` on `AU5CPT01` (1.133).
These ≈1.0 cells dampen every geomean toward 1, so the real effects (JP/GR3/AU5HIN01/US) are if
anything larger than shown.
(d) No failed or missing cells: 135/135; peak RSS 634 MB (`AU439145__AU5HIN01.guardoff4096`), summed
cell wall 2773 s.


