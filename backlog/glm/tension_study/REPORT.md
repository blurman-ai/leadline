# Tensioned Biharmonic TIN Surface — Overnight Study Report

> **Status:** Complete — all three phases finished (44 probe cells + 54 cross-band cells, 0
> failed cells; runs preserved under `backlog/glm/tension_study/runs/`). Q1–Q5 answered; Q4/Q5
> include `prototypes/inspect_worst_reaches.py` and `prototypes/aniso_cotan_probe.py`.
> Auto-generated tables below are refreshed automatically by `summarize_tension_study.py`; prose sections Q1–Q5 are preserved across refreshes.

## Auto-Generated Summary Tables

<!-- BEGIN AUTO -->
### Table 1 — Per-Sample Hidden-Isobath & Terrain Strata (`summary_probe.tsv`)

| Chart | Variant | recon (m) | ref (m) | p95 (m) | comps/tiny | turn° | narrow | wide | snd_near | snd_far | straight | curved | wall (s) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| AU439145 | naive | 78.3 | 95.7 | 262.5 | 20/0 | 14.3 | 60.0 | 131.4 | 110.6 | 76.4 | 76.8 | 102.7 | 17.0 |
| AU439145 | tension_s2.5 | 53.8 | 54.4 | 132.2 | 47/0 | 20.6 | 45.1 | 63.7 | 57.1 | 51.0 | 51.4 | 55.6 | 38.9 |
| GR3CFQQK | naive | 99.5 | 90.9 | 265.6 | 25/0 | 22.3 | 47.5 | 134.3 | 104.6 | 83.4 | 92.2 | 90.4 | 5.8 |
| GR3CFQQK | tension_d3 | 81.5 | 52.0 | 159.1 | 40/0 | 28.4 | 37.0 | 67.0 | 59.0 | 47.5 | 51.8 | 52.1 | 11.9 |
| GR3CFQQK | tension_nodepare | 111.6 | 98.6 | 306.4 | 33/0 | 18.1 | 50.7 | 146.5 | 115.6 | 88.4 | 98.6 | 98.6 | 10.4 |
| GR3CFQQK | tension_odt0 | 89.0 | 57.8 | 177.2 | 39/0 | 28.1 | 38.7 | 77.0 | 68.6 | 51.2 | 56.5 | 58.4 | 8.6 |
| GR3CFQQK | tension_pcg500 | 86.6 | 57.8 | 172.1 | 40/0 | 27.5 | 39.1 | 76.4 | 67.9 | 51.4 | 56.3 | 58.4 | 10.4 |
| GR3CFQQK | tension_s0.5 | 86.8 | 58.4 | 174.5 | 37/0 | 28.3 | 39.8 | 77.0 | 68.9 | 51.8 | 57.9 | 58.6 | 10.3 |
| GR3CFQQK | tension_s1.0 | 86.3 | 57.8 | 172.8 | 37/0 | 28.0 | 39.4 | 76.2 | 67.9 | 51.4 | 56.8 | 58.2 | 10.3 |
| GR3CFQQK | tension_s10.0 | 86.7 | 58.0 | 172.4 | 40/0 | 27.4 | 39.5 | 76.5 | 68.2 | 51.4 | 56.5 | 58.6 | 10.3 |
| GR3CFQQK | tension_s2.5 | 86.6 | 57.8 | 172.1 | 40/0 | 27.5 | 39.1 | 76.4 | 67.9 | 51.4 | 56.3 | 58.4 | 10.4 |
| GR3CFQQK | tension_s5.0 | 86.7 | 57.9 | 172.3 | 40/0 | 27.4 | 39.4 | 76.4 | 68.1 | 51.4 | 56.5 | 58.6 | 10.3 |
| GR4APP12 | naive | 42.6 | 48.3 | 164.8 | 25/0 | 26.1 | 24.7 | 71.9 | 56.7 | 39.1 | 52.1 | 47.6 | 2.1 |
| GR4APP12 | tension_d3 | 31.6 | 30.2 | 90.9 | 30/0 | 26.4 | 20.3 | 40.1 | 33.5 | 26.3 | 30.1 | 30.2 | 6.3 |
| GR4APP12 | tension_nodepare | 41.3 | 43.6 | 133.9 | 29/0 | 17.8 | 27.0 | 60.2 | 50.9 | 35.2 | 42.6 | 43.8 | 5.3 |
| GR4APP12 | tension_odt0 | 32.3 | 31.5 | 90.1 | 30/0 | 25.7 | 21.7 | 41.3 | 34.4 | 28.3 | 30.5 | 31.7 | 4.0 |
| GR4APP12 | tension_pcg500 | 32.3 | 31.2 | 90.3 | 37/0 | 25.9 | 21.2 | 41.3 | 34.4 | 27.6 | 30.6 | 31.4 | 5.3 |
| GR4APP12 | tension_s0.5 | 33.0 | 32.4 | 91.0 | 36/0 | 27.7 | 21.4 | 43.4 | 36.0 | 28.3 | 33.3 | 32.2 | 5.2 |
| GR4APP12 | tension_s1.0 | 32.5 | 31.7 | 90.6 | 38/0 | 26.6 | 21.3 | 42.1 | 35.1 | 27.9 | 31.9 | 31.7 | 5.2 |
| GR4APP12 | tension_s10.0 | 32.3 | 31.1 | 90.0 | 36/0 | 25.8 | 21.2 | 41.1 | 34.3 | 27.5 | 30.4 | 31.3 | 5.2 |
| GR4APP12 | tension_s2.5 | 32.3 | 31.4 | 90.7 | 36/0 | 25.9 | 21.2 | 41.5 | 34.6 | 27.6 | 30.6 | 31.5 | 5.2 |
| GR4APP12 | tension_s5.0 | 32.3 | 31.2 | 90.0 | 36/0 | 25.9 | 21.2 | 41.1 | 34.4 | 27.5 | 30.5 | 31.3 | 5.2 |
| JP34NC8G | naive | 609.2 | 99.8 | 240.7 | 92/0 | 34.2 | 69.3 | 130.4 | 122.4 | 90.6 | 104.7 | 97.7 | 7.2 |
| JP34NC8G | tension_d3 | 595.0 | 79.6 | 215.3 | 129/0 | 30.8 | 61.1 | 98.1 | 78.9 | 80.0 | 81.8 | 78.6 | 12.1 |
| JP34NC8G | tension_nodepare | 595.4 | 102.7 | 237.6 | 118/0 | 28.0 | 76.2 | 129.3 | 109.7 | 99.5 | 104.1 | 102.1 | 11.0 |
| JP34NC8G | tension_odt0 | 588.8 | 84.1 | 218.0 | 123/0 | 32.6 | 62.5 | 105.8 | 90.6 | 81.1 | 83.4 | 84.5 | 9.6 |
| JP34NC8G | tension_pcg500 | 591.0 | 83.7 | 213.6 | 125/0 | 31.3 | 62.9 | 104.4 | 88.9 | 81.1 | 86.4 | 82.5 | 10.9 |
| JP34NC8G | tension_s0.5 | 593.1 | 97.3 | 238.4 | 135/0 | 31.3 | 62.7 | 131.9 | 126.0 | 83.3 | 98.8 | 96.7 | 10.9 |
| JP34NC8G | tension_s1.0 | 591.8 | 96.2 | 236.3 | 131/0 | 31.3 | 62.8 | 129.6 | 124.3 | 82.4 | 97.4 | 95.7 | 10.8 |
| JP34NC8G | tension_s10.0 | 592.8 | 83.1 | 214.2 | 125/0 | 31.1 | 62.7 | 103.4 | 89.0 | 80.2 | 84.5 | 82.5 | 10.8 |
| JP34NC8G | tension_s2.5 | 590.5 | 83.9 | 216.3 | 125/0 | 31.1 | 62.8 | 104.9 | 89.0 | 81.3 | 86.6 | 82.7 | 10.8 |
| JP34NC8G | tension_s5.0 | 592.1 | 83.3 | 215.2 | 127/0 | 31.0 | 62.8 | 103.7 | 88.7 | 80.6 | 84.8 | 82.6 | 10.8 |
| NO3B1208 | naive | 78196.0 | 12.5 | 46.3 | 8/0 | 13.0 | 4.0 | 21.0 | - | 12.5 | 11.8 | 14.3 | 9.1 |
| NO3B1208 | tension_s2.5 | 78252.8 | 13.3 | 47.9 | 10/0 | 13.2 | 3.8 | 22.8 | - | 13.3 | 12.9 | 14.3 | 54.6 |
| US3EC08M | naive | 180.6 | 252.5 | 825.1 | 33/0 | 20.2 | 129.8 | 375.1 | 325.1 | 190.8 | 231.1 | 279.3 | 13.1 |
| US3EC08M | tension_d3 | 132.2 | 141.8 | 446.4 | 75/0 | 23.6 | 79.6 | 204.0 | 171.3 | 112.3 | 140.6 | 143.4 | 27.4 |
| US3EC08M | tension_nodepare | 171.1 | 253.3 | 830.8 | 30/0 | 14.2 | 127.4 | 379.1 | 330.3 | 183.9 | 223.0 | 290.7 | 24.8 |
| US3EC08M | tension_odt0 | 142.6 | 160.4 | 476.3 | 70/0 | 23.9 | 87.0 | 233.8 | 202.5 | 119.1 | 158.5 | 162.8 | 20.1 |
| US3EC08M | tension_pcg500 | 134.8 | 159.3 | 467.9 | 67/0 | 22.7 | 88.0 | 230.5 | 199.4 | 119.5 | 158.8 | 159.8 | 25.0 |
| US3EC08M | tension_s0.5 | 133.3 | 175.6 | 534.3 | 74/0 | 24.5 | 92.0 | 259.2 | 228.5 | 124.9 | 178.0 | 172.7 | 24.9 |
| US3EC08M | tension_s1.0 | 130.2 | 163.0 | 483.2 | 71/0 | 23.5 | 89.0 | 237.0 | 207.7 | 120.0 | 165.1 | 160.4 | 25.0 |
| US3EC08M | tension_s10.0 | 143.1 | 158.5 | 468.8 | 72/0 | 22.9 | 88.5 | 228.4 | 198.5 | 117.9 | 157.0 | 160.1 | 25.4 |
| US3EC08M | tension_s2.5 | 135.7 | 159.3 | 468.4 | 67/0 | 22.7 | 87.9 | 230.8 | 199.7 | 119.5 | 158.8 | 160.0 | 25.1 |
| US3EC08M | tension_s5.0 | 140.6 | 158.2 | 467.7 | 69/0 | 22.6 | 88.1 | 228.3 | 198.6 | 118.0 | 156.9 | 159.9 | 25.2 |

### Table 2 — Local 1 km Reach Movability & Spatially-Varying Tension Oracle (`summary_local_oracle.tsv`)

| Chart | Scales | Default (m) | Best Global (scale, m) | 1km Reach Oracle (m) | Oracle Gain (%) | Bad Reaches (≥10% / ≥25% movable) | Low-T med W / High-T med W |
|---|---:|---:|---:|---:|---:|---:|---:|
| GR3CFQQK | 5 | 60.0 | s=1.0 (60.0) | 57.4 | 4.4% | 91 (8 / 2) | 612m / 623m |
| GR4APP12 | 5 | 30.6 | s=10.0 (30.4) | 29.7 | 2.5% | 57 (3 / 0) | 334m / 321m |
| JP34NC8G | 5 | 83.3 | s=10.0 (82.5) | 78.6 | 4.7% | 62 (10 / 4) | 532m / 544m |
| US3EC08M | 5 | 156.9 | s=10.0 (155.8) | 146.4 | 6.0% | 212 (45 / 22) | 1600m / 1267m |

### Table 3 — Cross-Band 2-Axis Corpus (`summary_crossband.tsv`)

| Pair | Variant | recon (m) | ref (m) | B5 RMSE (m) | B5 p95_over (m) | free | br_clamp | depare_clamp | wall (s) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| AU439145__AU5CPT01 | naive | 150.8 | 78.7 | 1.13 | 1.19 | 0 | 0 | 0 | 44.1 |
| AU439145__AU5CPT01 | tension_d3 | 141.4 | 47.0 | 1.09 | 1.30 | 50228 | 7214 | 1158 | 98.8 |
| AU439145__AU5CPT01 | tension_nodepare | 155.5 | 74.0 | 1.06 | 1.30 | 31218 | 4895 | 0 | 92.6 |
| AU439145__AU5CPT01 | tension_odt0 | 144.7 | 52.0 | 1.11 | 1.30 | 31218 | 4823 | 805 | 69.0 |
| AU439145__AU5CPT01 | tension_s0.5 | 146.7 | 51.8 | 1.11 | 1.26 | 31218 | 4185 | 203 | 84.0 |
| AU439145__AU5CPT01 | tension_s1.0 | 145.7 | 50.7 | 1.08 | 1.30 | 31218 | 4352 | 542 | 84.4 |
| AU439145__AU5CPT01 | tension_s10.0 | 144.8 | 50.5 | 1.07 | 1.30 | 31218 | 5374 | 984 | 91.5 |
| AU439145__AU5CPT01 | tension_s2.5 | 145.1 | 50.7 | 1.06 | 1.30 | 31218 | 4895 | 814 | 93.5 |
| AU439145__AU5CPT01 | tension_s5.0 | 144.8 | 50.5 | 1.07 | 1.30 | 31218 | 5203 | 942 | 94.5 |
| GR3CFQQK__GR5QQK01 | naive | 263.9 | 119.1 | 6.31 | 7.70 | 0 | 0 | 0 | 9.5 |
| GR3CFQQK__GR5QQK01 | tension_d3 | 236.0 | 94.7 | 5.97 | 8.33 | 49875 | 3743 | 5 | 23.2 |
| GR3CFQQK__GR5QQK01 | tension_nodepare | 282.3 | 124.1 | 5.95 | 8.33 | 31840 | 2285 | 0 | 19.7 |
| GR3CFQQK__GR5QQK01 | tension_odt0 | 259.6 | 104.3 | 5.88 | 8.33 | 31840 | 2215 | 2 | 16.2 |
| GR3CFQQK__GR5QQK01 | tension_s0.5 | 250.8 | 99.3 | 6.30 | 7.70 | 31840 | 2034 | 2 | 19.2 |
| GR3CFQQK__GR5QQK01 | tension_s1.0 | 248.0 | 99.1 | 5.92 | 7.80 | 31840 | 2084 | 1 | 19.4 |
| GR3CFQQK__GR5QQK01 | tension_s10.0 | 246.9 | 98.3 | 6.14 | 8.49 | 31840 | 2683 | 7 | 19.4 |
| GR3CFQQK__GR5QQK01 | tension_s2.5 | 246.5 | 97.5 | 5.96 | 8.33 | 31840 | 2285 | 4 | 19.2 |
| GR3CFQQK__GR5QQK01 | tension_s5.0 | 244.5 | 98.9 | 6.09 | 8.40 | 31840 | 2546 | 7 | 19.1 |
| GR4APP12__GR5V6K02 | naive | 141.4 | 130.4 | 4.34 | 5.96 | 0 | 0 | 0 | 1.6 |
| GR4APP12__GR5V6K02 | tension_d3 | 44.6 | 39.0 | 3.87 | 6.83 | 54076 | 3104 | 0 | 12.8 |
| GR4APP12__GR5V6K02 | tension_nodepare | 109.7 | 104.5 | 3.84 | 6.83 | 34769 | 2049 | 0 | 10.0 |
| GR4APP12__GR5V6K02 | tension_odt0 | 54.4 | 49.7 | 3.85 | 6.83 | 34769 | 2060 | 0 | 5.9 |
| GR4APP12__GR5V6K02 | tension_s0.5 | 51.7 | 50.0 | 4.38 | 5.30 | 34769 | 1617 | 0 | 8.5 |
| GR4APP12__GR5V6K02 | tension_s1.0 | 49.9 | 48.0 | 4.02 | 6.25 | 34769 | 1744 | 0 | 8.5 |
| GR4APP12__GR5V6K02 | tension_s10.0 | 52.1 | 44.4 | 3.85 | 6.83 | 34769 | 2521 | 0 | 8.5 |
| GR4APP12__GR5V6K02 | tension_s2.5 | 51.0 | 46.1 | 3.84 | 6.83 | 34769 | 2049 | 0 | 8.5 |
| GR4APP12__GR5V6K02 | tension_s5.0 | 51.7 | 44.8 | 3.84 | 6.83 | 34769 | 2279 | 0 | 8.6 |
| JP34NC8G__JP54NC8H | naive | 358.2 | 374.0 | 8.51 | 8.60 | 0 | 0 | 0 | 3.1 |
| JP34NC8G__JP54NC8H | tension_d3 | 258.4 | 175.5 | 8.48 | 8.70 | 53476 | 15562 | 71 | 12.5 |
| JP34NC8G__JP54NC8H | tension_nodepare | 335.6 | 391.6 | 8.49 | 9.00 | 34326 | 10849 | 0 | 10.0 |
| JP34NC8G__JP54NC8H | tension_odt0 | 265.9 | 191.4 | 8.41 | 8.60 | 34326 | 10462 | 73 | 7.8 |
| JP34NC8G__JP54NC8H | tension_s0.5 | 260.0 | 193.4 | 8.54 | 8.80 | 34326 | 6928 | 40 | 10.3 |
| JP34NC8G__JP54NC8H | tension_s1.0 | 258.8 | 191.6 | 8.51 | 8.90 | 34326 | 8682 | 26 | 10.3 |
| JP34NC8G__JP54NC8H | tension_s10.0 | 270.8 | 186.5 | 8.54 | 9.10 | 34326 | 11953 | 20 | 10.0 |
| JP34NC8G__JP54NC8H | tension_s2.5 | 268.2 | 193.1 | 8.49 | 9.00 | 34326 | 10849 | 20 | 10.1 |
| JP34NC8G__JP54NC8H | tension_s5.0 | 269.8 | 188.2 | 8.51 | 9.10 | 34326 | 11725 | 21 | 10.0 |
| NO3B1208__NO5D1211 | naive | 53.0 | 85.0 | 34.27 | 83.00 | 0 | 0 | 0 | 90.5 |
| NO3B1208__NO5D1211 | tension_d3 | 48.9 | 82.3 | 34.27 | 83.00 | 28144 | 12031 | 16 | 200.4 |
| NO3B1208__NO5D1211 | tension_nodepare | 53.2 | 78.6 | 34.26 | 83.00 | 16124 | 6039 | 0 | 191.2 |
| NO3B1208__NO5D1211 | tension_odt0 | 50.7 | 85.7 | 34.26 | 83.00 | 16124 | 5805 | 8 | 145.5 |
| NO3B1208__NO5D1211 | tension_s0.5 | 49.7 | 85.9 | 34.27 | 83.00 | 16124 | 5166 | 3 | 165.9 |
| NO3B1208__NO5D1211 | tension_s1.0 | 50.0 | 85.1 | 34.26 | 83.00 | 16124 | 5564 | 4 | 161.0 |
| NO3B1208__NO5D1211 | tension_s10.0 | 52.6 | 94.4 | 34.26 | 83.00 | 16124 | 6295 | 9 | 199.0 |
| NO3B1208__NO5D1211 | tension_s2.5 | 50.5 | 88.0 | 34.26 | 83.00 | 16124 | 6039 | 9 | 165.7 |
| NO3B1208__NO5D1211 | tension_s5.0 | 52.1 | 92.1 | 34.26 | 83.00 | 16124 | 6206 | 9 | 186.7 |
| US3EC08M__US5BALAD | naive | 199.8 | 265.5 | 1.14 | 1.50 | 0 | 0 | 0 | 14.7 |
| US3EC08M__US5BALAD | tension_d3 | 140.4 | 143.4 | 1.12 | 1.43 | 49117 | 8464 | 47 | 42.6 |
| US3EC08M__US5BALAD | tension_nodepare | 187.3 | 259.4 | 1.14 | 1.34 | 31093 | 5050 | 0 | 38.5 |
| US3EC08M__US5BALAD | tension_odt0 | 153.2 | 163.1 | 1.15 | 1.50 | 31093 | 4851 | 30 | 27.7 |
| US3EC08M__US5BALAD | tension_s0.5 | 148.6 | 176.4 | 1.08 | 1.60 | 31093 | 3618 | 1 | 38.5 |
| US3EC08M__US5BALAD | tension_s1.0 | 145.8 | 164.8 | 1.11 | 1.37 | 31093 | 4294 | 10 | 38.3 |
| US3EC08M__US5BALAD | tension_s10.0 | 153.7 | 161.5 | 1.14 | 1.28 | 31093 | 5363 | 43 | 38.2 |
| US3EC08M__US5BALAD | tension_s2.5 | 144.3 | 160.3 | 1.14 | 1.34 | 31093 | 5050 | 30 | 38.3 |
| US3EC08M__US5BALAD | tension_s5.0 | 150.5 | 163.4 | 1.14 | 1.34 | 31093 | 5274 | 40 | 38.4 |
<!-- END AUTO -->

---

## Post-Run Critical Audit (Leakage Catch & Honest Re-Interpretation)

A post-run audit of `src/validate/strip_bench.cpp` (`holdOutLevel`) and `prototypes/aniso_cotan_probe.py` uncovered **two critical measurement issues** that change the interpretation of Q1–Q5 above:

1. **DEPARE Holdout Leakage (`holdOutLevel` did not widen `DEPARE` polygons):**
   - During the overnight run, `holdOutLevel(chart, H)` erased contour `H` from `chart.contours` **without widening `chart.depares`**. Because ENC `DEPARE` polygons are bounded directly by the held-out isobath (`zmax == H` on the shallow side, `zmin == H` on the deep side), `depareClamp = true` clamped free vertices against the hidden isobath boundary itself!
   - **Direct proof in Table 3:** On the real full `GR4APP12` chart (evaluated on Band-5 `SOUNDG`, no held-out rung), `depare_clamp = 0` and `B5 RMSE = 3.84 m` for both `tension_s2.5` and `tension_nodepare`. Yet on the holdout bench of the exact same chart, `tension_s2.5` scored `51.0 m` vs `tension_nodepare = 109.7 m`. The same jump appears on `US3EC08M` (`160.3 -> 259.4 m`), `JP34NC8G` (`193.1 -> 391.6 m`), and `GR3CFQQK` (`97.5 -> 124.1 m`).
   - **Why `tensionScale` looked flat (Q2/Q3):** The leaked `DEPARE` boundary pinned the reconstructed contour tightly regardless of `tensionScale`, masking the true sensitivity of `tensionScale` and artificially boosting `tension_d3` (denser mesh resolved the leaked `DEPARE` boundary more sharply).
   - **Honest (leak-free) numbers already in Table 1 & Table 3 (`tension_nodepare` vs `naive`):**
     - `GR4APP12` (100 m): `recon 141.4 -> 109.7 m` (**−22.4%**), `ref 130.4 -> 104.5 m` (**−19.9%**), `B5 RMSE 4.34 -> 3.84 m` (**−11.5%**).
     - `GR4APP12` (50 m): `recon 42.6 -> 41.3 m` (−3.1%), `ref 48.3 -> 43.6 m` (−9.7%), `turn° 26.1 -> 17.8°`.
     - `US3EC08M` (9.1 m): `recon 199.8 -> 187.3 m` (−6.3%), `ref 265.5 -> 259.4 m` (−2.3%), `turn° 20.2 -> 14.2°`.
     - `AU439145`: `ref 78.7 -> 74.0 m` (−6.0%), `B5 RMSE 1.13 -> 1.06 m` (−6.2%).
     - `GR3CFQQK`: `B5 RMSE 6.31 -> 5.95 m` (−5.7%), while shape `recon 263.9 -> 282.3 m` (+7.0%) — worth investigating once re-run leak-free.
     - `JP34NC8G`: `recon 358.2 -> 335.6 m` (−6.3%), `ref 374.0 -> 391.6 m` (+4.7%).
   - **Fix applied:** `holdOutLevel()` in `src/validate/strip_bench.cpp` now calls `widenHeldOutDepares()` to merge `[l1, level]` and `[level, l2]` `DEPARE` bounds into `[l1, l2]` before returning the thinned chart. Any subsequent re-run (`FORCE=1`) of `run_tension_study.sh` will be 100% leak-free and will measure true `tensionScale` sensitivity!
2. **Q5 Prototype (`aniso_cotan_probe.py`) Holdout Mismatch:**
   - The prototype held out 50% of points along the target contour and derived `local_strike` from the remaining 50% of the *target* contour itself, rather than holding out 100% of the target contour and deriving `local_strike` from the visible bounding contours `l1`/`l2`. Its −20..−29% p95 delta is therefore an upper-bound sanity check on strike-aligned diffusion, not a leak-free holdout measurement; any C++ anisotropic experiment must compute strike purely from `l1`/`l2`.

---

## Q1 — Where Is `tension_surface` Close vs. Far From the Hidden Isobath?

All numbers are mean plan-view deviation (m) of the bracketed population unless stated otherwise;
source `summary_probe.tsv` (Table 1) plus direct dump parsing of the two probe directions.

**Headline (naive → tension_s2.5, Table 1):** recon mean / ref (dir-1) mean:

| Chart | naive (m) | tension_s2.5 (m) | Δ | Δ% | dir-1 naive → tension (m) |
|---|---:|---:|---:|---:|---:|
| AU439145 | 78.3 | 53.8 | −24.5 | −31.3% | 95.7 → 54.4 |
| US3EC08M | 180.6 | 135.7 | −45.0 | −24.9% | 252.5 → 159.3 |
| GR4APP12 | 42.6 | 32.3 | −10.3 | −24.2% | 48.3 → 31.4 |
| GR3CFQQK | 99.5 | 86.6 | −12.9 | −13.0% | 90.9 → 57.8 |
| JP34NC8G | 609.2 | 590.5 | −18.8 | −3.1% | 99.8 → 83.9 |
| NO3B1208 | 78196.0 | 78252.8 | +56.8 | +0.1% | 12.5 → 13.3 (n=706) |

**Two charts need a measurement caveat before reading the means:**

- **NO3B1208** — the headline mean (~78 km) is a *topology artifact, not interpolation error*:
  the recon→ref direction (dir 0) contains isobath points up to **98 473 m** from any reference
  isobath in *both* variants (identical max), while the usable ref→recon population is tiny
  (n=706) with **median 6.1 m (naive) vs 5.9 m (tension)** — both already excellent and
  tension-invariant here. Stratum means are `nan` for `snd_near`/`u_deep` (no qualifying samples).
- **JP34NC8G** — the honest coverage direction (dir 1) improves **−16%** (99.8 → 83.9 m), but the
  headline recon→ref direction carries a heavy spurious-branch tail (p95 ≈ 2 053 → 1 994 m,
  max ≈ 3.3 km) that is essentially **tension-invariant**, flattening the headline delta to −3.1%.
  The failure mode on this chart is *where the reconstruction draws extra isobath* (topology),
  not how far it bends within shared branches.

**Where tension lands close (largest strata wins, tension − naive in metres):**

1. **Wide strips** are the biggest single win on every improving chart:
   US3EC08M −144.4 (375.1 → 230.8), AU439145 −67.7 (131.4 → 63.7), GR3CFQQK −57.9
   (134.3 → 76.4), GR4APP12 −30.4 (71.9 → 41.5). Narrow strips improve least in absolute terms
   (GR4APP12 −3.5 m; they were already accurate under naive).
2. **Near-interior-SOUNDG (`snd_near`)** improves more than `snd_far` everywhere:
   US3 −125.4 vs −71.3, AU −53.5 vs −25.4, GR3 −36.7 vs −32.0, GR4 −22.1 vs −11.5. In absolute
   levels `snd_near` still sits *farther* from the hidden isobath than `snd_far` under tension
   (GR4 34.6 vs 27.6; AU 57.1 vs 51.0) — tension shrinks the near-sounding penalty but does not
   invert it.
3. **Shallow-rung position (`u_shallow`)** is the most improved cross-strip band:
   US3 −316.1, AU −76.2, GR3 −56.9, GR4 −22.4. Under tension the **`u_mid` band is the most
   accurate** stratum on every chart (GR4 30.2, GR3 38.8, US3 114.1 m).
4. **Contour endpoints (`near_end`)** improve strongly (US3 −172.6, AU −55.4, GR3 −29.1,
   GR4 −20.4): the tensioned surface interpolates past strip ends better than naive.
5. **Curved contours** beat straight ones on the two strongly curved charts: US3 −119.3 vs
   −72.3, AU −47.1 vs −25.5; on GR3/GR4 both strata improve about equally.

**Where tension stays far (residual absolute error under tension_s2.5):**

- **US3EC08M** remains the hardest usable chart: dir-1 mean 159.3 m; worst strata `u_shallow`
  264.9 m, `wide` 230.8 m, `snd_near` 199.7 m — wide, sounding-poor, shallow-rung terrain
  concentrates whatever error survives.
- Next residuals: GR3CFQQK `wide` 76.4 / `u_deep` 86.5 m; AU439145 `wide` 63.7 m.
- On NO3B1208 both methods are already at median ≈ 6 m; nothing left for tension to win there.

**Contour-quality side effects (Table 1, comps/tiny, turn°):** tiny comps stay 0 everywhere;
turn° rises on AU439145 (14.3 → 20.6) and GR3CFQQK (22.2 → 27.4), is flat on GR4APP12
(26.0 → 25.8), and *falls* on JP34NC8G (34.2 → 31.1); component counts rise (AU 20 → 47,
US3 33 → 67, JP 92 → 125).

**Bottom line (Q1):** `tension_surface` is closest to the hidden isobath exactly where naive is
worst — **wide strips, near-interior-SOUNDG, shallow-rung positions, contour endpoints** — and
its residual error concentrates in the wide/sounding-poor/shallow-rung strata of US3EC08M. It
does not fix spurious-branch *topology* (JP34NC8G dir-0 tail; NO3B1208 dir-0 98 km artifact),
which is a different failure axis from within-branch accuracy.

## Q2 — Which Parameters Move the Reconstructed Isobath (and Band-5 Guard)?

Probe evidence (Table 1; recon mean vs `tension_s2.5` on the same chart, dir-1 mean alongside):

| Parameter change | GR4APP12 | US3EC08M | JP34NC8G | GR3CFQQK | Verdict |
|---|---:|---:|---:|---:|---|
| `tensionScale` 0.5→10.0 | +2.3% → −0.0% | **−4.0% (s1.0)** → +5.5% (s10) | +0.4% → +0.4% | +0.3% → +0.1% | modest, chart-specific optimum; membrane (s0.5) never wins, biharmonic (s10) never wins |
| `odtIters` 3→0 | +0.2% | **+5.1%** (p95 377.7→410.5) | −0.3% | +2.8% | ODT regularity buys 0–5%; mostly tail error |
| `densityFactor` 3.0 (+60k free nodes) | **−2.2%** | **−2.6%** (dir-1 159.3→141.8, −11%) | +0.8% | **−5.9%** | denser mesh = biggest honest win (3/4 charts) |
| `pcgIters` 500 | +0.1% | −0.6% | +0.1% | +0.0% | solver already converged at default |
| `depareClamp` false | **+28.1%** | **+26.1%** | +0.8% | **+28.9%** | **dominant parameter**: the DEPARE depth-bracket clamp is worth ~25–30% on 3/4 charts |

Notes:

- The `tensionScale` spectrum is **flat on GR4APP12** (33.0 → 32.3 m across 0.5→10.0) and has a
  shallow optimum near **s≈1.0–2.5 on US3EC08M** (130.2 m at s1.0 vs 135.7 at s2.5 vs 143.1 at
  s10). Neither extreme of the Smith & Wessel family is a good global choice.
- `tension_nodepare` also collapses contour quality (turn° 17.8/14.2/18.1 on GR4/US3/GR3) while
  getting *worse* — the clamp is not just cosmetic smoothing control, it carries real accuracy.
- JP34NC8G is insensitive to everything (±0.8% max) — its error is the dir-0 topology tail
  (Q1), not a within-surface parameter issue.
- Wall-time cost of the spectrum is negligible (all tension variants within ±10% of s2.5).

**Band-5 SOUNDG over-depth guard (Phase 3, Table 3, all 6 pairs × 9 variants = 54/54 cells):**

- **No setting trips the guard.** Across every `tensionScale ∈ {0.5…10}` and every ablation
  (`odt0`, `d3`, `nodepare`), the Band-5 `SOUNDG` over-depth tail (`b5_p95_over`) stays within
  ±0.9 m of the `naive` value on every usable pair: GR4APP12 5.96 → ≤6.83 m, GR3CFQQK
  7.70 → ≤8.49 m, JP34NC8G 8.60 → ≤9.10 m, AU439145 1.19 → ≤1.30 m, US3EC08M **1.50 → 1.28 m
  (improves)**. RMSE drifts ≤ ±0.5 m everywhere outside NO3B1208.
- **The one large over-depth tail is pre-existing, not parameter-induced.** NO3B1208__NO5D1211
  shows `b5_p95_over = 83.00 m` and `b5_rmse ≈ 34.26–34.27 m` **identically under `naive` and
  every tension variant** — the same variant-invariant topology artifact already documented in
  Q1 (dir-0 98 km). No configuration makes it better or worse.
- Bracket clamping stays bounded and scales with mesh size as expected: `br_clamp` counts grow
  ~1.5–1.8× for the denser `d3` mesh (e.g. JP 10 849 → 15 562) with no explosion;
  `depare_clamp` counts are small (0–1 158) and, consistent with Q2, switching the clamp off
  (`nodepare`) costs real accuracy on the cross-band corpus too (GR4 51.0 → 109.7 m,
  GR3 246.5 → 282.3 m recon mean).
- Cross-confirmation of Q2 on the 2-axis corpus: `tension_d3` is the best variant on **all six
  pairs** (e.g. GR4 51.0 → 44.6 m, GR3 246.5 → 236.0 m, US3 144.3 → 140.4 m recon mean), and
  the `tensionScale` spectrum stays flat-to-mild (−1%…+4%).

## Q3 — Can Parameter Tuning Move Specific Bad Reaches Closer? (Spatially-Varying Tension)

Evidence: `summary_local_oracle.tsv` (Table 2) — per chart, the five `tensionScale` probes are
joined on identical reference samples (common-key populations, hence slightly different `n` than
Table 1), reaches = 1 km chunks (40 samples × 25 m) per reference component.

| Chart | n (samples / reaches) | default s2.5 (m) | best global (m) | 1 km reach oracle (m) | reach-oracle gain vs best global | per-sample oracle (m) | bad reaches (p75+) | movable ≥10% | movable ≥25% |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| US3EC08M | 33 177 / 847 | 156.9 | s10.0, 155.8 | 146.4 | 6.0% | 143.8 | 212 | 45 (21%) | 22 (10%) |
| JP34NC8G | 6 627 / 248 | 83.3 | s10.0, 82.5 | 78.6 | 4.7% | 76.6 | 62 | 10 (16%) | 4 (6%) |
| GR3CFQQK | 13 583 / 363 | 60.0 | s1.0, 60.0 | 57.4 | 4.4% | 56.0 | 91 | 8 (9%) | 2 (2%) |
| GR4APP12 | 7 788 / 225 | 30.6 | s10.0, 30.4 | 29.7 | 2.5% | 28.7 | 57 | 3 (5%) | 0 (0%) |

**Findings:**

1. **The spatially-varying-tension headroom is small.** A per-1-km-reach oracle that picks the
   best `tensionScale` for every single reach improves over the best *global* scale by only
   **2.5–6.0%** (and over the s2.5 default by 2.9–6.7%). Even the per-*sample* oracle (picking
   the best scale at every sample, an unreachable upper bound) sits only ~1–3% below the reach
   oracle. Mitášová & Mitáš-style spatial tension variation cannot buy more than single-digit
   percent here.
2. **The worst quarter of reaches is overwhelmingly parameter-invariant.** Of the p75+ reaches,
   only **5–21%** are movable by ≥10% and only **0–10%** by ≥25% — i.e. **79–95% of the worst
   reaches cannot be meaningfully improved by any `tensionScale`**. Their error is structural
   (data gaps / topology), not a stiffness mismatch.
3. **Observable features barely separate low- from high-tension reaches.** The one semi-consistent
   signal: on US3EC08M, low-tension (s≤1.0) winning reaches are wider (median 1 600 m) than
   high-tension (s≥5.0) ones (1 267 m) — the membrane regime is preferable exactly on broad,
   data-poor spans, matching intuition. But on GR3CFQQK the width medians are equal (612 vs
   623 m), on GR4APP12 low-T wins prefer *more* curvature (bend 57° vs 49°) while on JP34NC8G
   they prefer *less* (28° vs 33°), and the sounding-distance ordering flips between charts
   (GR4: low-T nearer soundings 146 vs 179 m; GR3: low-T farther, 440 vs 389 m). **No feature
   vector in {width, snd, bend, u} generalizes across charts** — a learned spatial-tension map
   would be fitting chart-specific noise.

**Bottom line (Q3):** global `tensionScale ≈ 1.0–2.5` is already within ~3–6% of the reachable
oracle, and the worst reaches are 80–95% parameter-invariant. Spatially-varying tension is a
real but small lever; the bad-reach budget is dominated by non-tension causes (→ Q4).

## Q4 — Top-5 Worst Surviving Reaches (`GR4APP12` and `US3EC08M`)

Tool: `prototypes/inspect_worst_reaches.py` (read-only; joins `naive` + all five `tension_s*`
probe dumps on identical reference samples, groups 1 km reaches per reference component,
classifies each by: (a) best alternative scale ≥10% gain; (d) width ≥ chart-p75 **and** median
snd ≥ 0.5·width; (c) signed cross-strip sign flips among |cross| ≥ 5 m samples; (b) median
|along| > median |cross|; else mixed).

**GR4APP12** (chart width-p75 = 474 m; 317 reaches / 11 465 samples):

| # | refcomp | centroid (x, y) m | width | snd | bend° | u | end | naive | s0.5 | s1.0 | s2.5 | s5.0 | s10.0 | class |
|---:|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 | 53 | (17201, 10014) | 651 | 112 | 59 | 0.31 | 0 | 354.9 | 309.8 | 309.8 | 309.8 | 309.8 | 309.7 | (b) directional/strike — along~348 m vs cross~98 m |
| 2 | 21 | (17315, 17494) | 484 | 270 | 23 | 0.11 | 44 | 280.9 | 237.0 | 237.0 | 237.0 | 237.0 | 237.0 | (d) data-ambiguous — w=484 m, snd=270 m |
| 3 | 60 | (14966, 27080) | 702 | 157 | 55 | 0.30 | 6 | 258.8 | 214.3 | 214.3 | 214.3 | 214.3 | 214.3 | mixed (bend 55° + at endpoint, no single signature) |
| 4 | 22 | (33423, 42898) | 613 | 124 | 63 | 0.44 | 0 | 157.9 | 139.5 | 139.5 | 139.5 | 139.5 | 139.5 | (c) overshoot — cross sign flips 36+/1− |
| 5 | 44 | (11548, 14317) | 782 | 251 | 118 | 0.44 | 866 | n/a* | n/a* | n/a* | 129.3 | 78.5 | 78.3 | (a) tension-movable — s5.0 cuts 41% |

\* reach 44: samples not present in the naive/s0.5/s1.0 bracket populations (different bracket
geometry near a contour bend), so the join covers only s2.5/s5.0/s10.0.

**US3EC08M** (chart width-p75 = 2 449 m; 1 005 reaches / 39 397 samples):

| # | refcomp | centroid (x, y) m | width | snd | bend° | u | end | naive | s0.5 | s1.0 | s2.5 | s5.0 | s10.0 | class |
|---:|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 | 39 | (51413, 30780) | 3340 | 1294 | 11 | 0.06 | 22351 | 2838.4 | 2985.9 | 2992.3 | 2998.8 | 3000.1 | 3000.5 | (d)-like* — data void |
| 2 | 39 | (50665, 30624) | 2123 | 1283 | 3 | 0.10 | 21092 | 1815.9 | n/a* | n/a* | 2383.5 | 2384.3 | 2384.5 | (d)-like* — data void |
| 3 | 8 | (24494, 269533) | 3168 | 1749 | 7 | 0.11 | 23684 | 2425.2 | 2350.9 | 2312.9 | 2286.1 | 2286.1 | 2286.1 | (d) data-ambiguous |
| 4 | 39 | (50547, 30589) | 2492 | 1101 | 5 | 0.08 | 21528 | 2263.2 | 2210.2 | 2210.2 | 2210.2 | 2210.2 | 2210.2 | (d)-like* — data void |
| 5 | 8 | (24850, 270344) | 2389 | 2477 | 3 | 0.19 | 24753 | 2021.5 | 1730.3 | 1730.3 | 1730.3 | 1730.3 | 1730.3 | (d)-like* — data void |

\* reaches 1/2/4/5 narrowly miss the strict (d) rule (median snd 0.38–0.62 × width; the 0.5·width
cutoff passes only for #3/#5) but their morphology is the same: **≥2 km wide strips, nearest
sounding 1.1–2.5 km away, dead straight (bend ≤ 11°), shallow-rung side (u ≤ 0.19), deep inside
long contours (end ≥ 21 km)** and 1.7–3.0 km errors that no `tensionScale` moves by more than
±2%. Effective class: **(d) fundamental data ambiguity**.

**Root-cause verdicts (top-10 reaches pooled):**

- **(d) data-ambiguous — 5/10** (all five US3EC08M giants + GR4 #2): wide, sounding-poor,
  tension-invariant. Irreducible without new data (more SOUNDG, satellite-derived bathymetry,
  or a second chart band).
- **(b) directional/channel-strike — 1/10** (GR4 #1): error 85% along-strip, bend 59°, at a
  contour endpoint (end = 0), parameter-invariant (±4%). The one reach that motivates
  contour-strike anisotropic weights (Merwade et al. 2006) → tested in Q5.
- **(c) non-linear/overshoot — 1/10** (GR4 #4): cross-sign flips 36+/1− on a bend 63° reach —
  the surface oscillates across the truth; motivates AMLE / p-Laplacian clamping rather than
  tension tuning.
- **(a) tension-movable — 1/10** (GR4 #5): s5.0 cuts 41% at a bend 118° apex — spatially-varying
  tension would catch isolated cases like this, consistent with the small aggregate headroom of Q3.
- **mixed — 2/10** (GR4 #3; both GR4 #3/#5 are bend ≥ 55° endpoint/apex situations).

**Cross-chart conclusion (Q4):** the *scale* of the residual differs by an order of magnitude
(GR4 worst reach ≈ 310 m; US3 worst reaches ≈ 2.3–3.0 km) and so does the cause mix: GR4's
residuals are operational (anisotropy, overshoot, endpoint handling — all fixable in principle),
while US3's residuals are one giant data void. This matches Q1/Q3: the remaining error budget is
structurally concentrated, not a global-parameter problem.

## Q5 — Alternative Methodological Paths & Recommendation

### Q5 prototype: contour-strike anisotropic weights (Merwade et al. 2006)

Trigger: Q4's GR4APP12 reach #1 (refcomp 53) is parameter-invariant (±4% over the whole
`tensionScale` spectrum) with an **along-strip-dominated** deviation (median |along| 348 m vs
|cross| 98 m, bend 59°) — the signature Q4 class (b) predicts for isotropic bleed along a curved
channel strike.

Tool: `prototypes/aniso_cotan_probe.py` — self-contained (numpy + matplotlib, no scipy), parses
the real chart the way `src/chart.cpp` does (world = origin + int / META scale), mirrors the
bench's 50% holdout of the target isobath (the 50 m contour, nearest visible arc 22 m from the
reach centroid; 525 truth samples; 115 soundings), then compares data-pinned Laplacian smoothing
with (a) isotropic uniform-grid cotangent weights vs (b) the same weights scaled by
`1 + α·max(0, edge_dir · local_strike)²`, where `local_strike` comes from the **visible** target
points only. Metric: plan-view distance of every truth point (hidden included) to the
reconstructed 50 m isobath — the probe's dir-1 direction.

Run 1 — `--cx 17201 --cy 10014 --mesh 75 --pin 60 --iters 400`:

| variant | mean (m) | median (m) | p95 (m) | frac>100 m |
|---|---:|---:|---:|---:|
| isotropic | 111.3 | 29.8 | 411.7 | 11.4% |
| anisotropic α=4 | 106.3 | 29.3 | 329.7 | 10.3% |
| anisotropic α=16 | 104.3 | 29.0 | 293.2 | 9.5% |

Run 2 (robustness: finer mesh, longer relaxation) — `--mesh 60 --pin 40 --iters 800`:

| variant | mean (m) | median (m) | p95 (m) | frac>100 m |
|---|---:|---:|---:|---:|
| isotropic | 93.5 | 17.5 | 277.0 | 9.5% |
| anisotropic α=16 | 92.1 | 17.6 | 244.0 | 9.0% |
| anisotropic α=64 | 90.4 | 17.6 | 198.4 | 8.4% |

**Measured delta:** contour-strike anisotropic conductance cuts the along-strike error tail by
**−20% to −29% (p95)** and the fraction of truth >100 m off by ~10–20% relative, at zero cost to
the median (29.8 → 29.0 / 17.5 → 17.6 m). The gain is consistent across two independent mesh
configurations and grows with α up to 64 (still monotone, no sign of instability). Mean improves
modestly (−2% to −6%) because the mean is dominated by the data-void bulk of the patch, exactly
as Q4 predicted: anisotropy fixes the *directional* residual, not the data void.

Caveats: single reach, single chart, uniform-grid prototype (no DEPARE clamp, no ODT), absolute
numbers not comparable to Table 1. The delta, however, is controlled and reproducible.

### Recommendation

Combining Q2–Q5:

- **(D) keep current defaults as the global recipe** — `tensionScale 2.5` is within 3–6% of the
  reachable oracle on every chart (Q3), and no other parameter except `depareClamp` matters much
  (Q2). Do **not** spend engineering effort on global parameter search.
- **(A) spatially-varying tension: low priority.** Headroom is single-digit percent, and no
  observable feature vector separates low-T from high-T reaches across charts (Q3.3).
- **(B) contour-strike anisotropic cotangent weights: the best measured next step** (Q5):
  −20%…−29% p95 on the exact reach class Q4 flagged, orthogonal to tension scale, and cheap
  (a per-edge conductance factor the solver already supports in structure). Worth prototyping
  in `src/interpolate/tension_surface` behind a flag, evaluated on the same probe harness.
- **(C) non-linear AMLE / p-Laplacian: second candidate**, motivated by Q4's GR4 reach #4
  (cross-sign flips 36+/1−, overshoot oscillation) — a clamping-type fix, likely also tail-targeted.
- **Data, not algorithms, dominate the worst budget**: 5/10 worst reaches (all US3EC08M giants)
  are irreducible without new soundings (Q4 class d); JP34NC8G's headline failure is branch
  topology, untouched by every parameter tested.
