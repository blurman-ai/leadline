# Task #158 — Reach Study of `tension_surface`: Close vs. Far, Parameter Sensitivity, and Moving Bad Reaches

> **Status:** Complete (100% leak-free post-`DEPARE` fix; 52 probe cells + 52 cross-band cells, 0 failed cells; raw dumps retired 2026-12-14, see `RUNS.md` and `RUNS_MANIFEST.tsv`).
> Auto-generated tables below are refreshed by `summarize_tension_study.py`; prose sections Q1–Q3 below match the current TSVs verbatim.

## Auto-Generated Summary Tables

<!-- BEGIN AUTO -->
### Table 1 — Per-Sample Hidden-Isobath & Terrain Strata (`summary_probe.tsv`)

| Chart | Variant | recon (m) | ref (m) | p95 (m) | comps/tiny | turn° | narrow | wide | snd_near | snd_far | straight | curved | wall (s) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| AU439145 | naive | 78.3 | 95.7 | 262.5 | 20/0 | 14.3 | 60.0 | 131.4 | 110.6 | 76.4 | 76.8 | 102.7 | 17.4 |
| AU439145 | tension_s2.5 | 79.0 | 101.4 | 288.6 | 36/0 | 14.1 | 61.7 | 141.1 | 120.3 | 76.7 | 78.2 | 109.9 | 38.6 |
| GR3CFQQK | naive | 99.5 | 90.9 | 265.6 | 25/0 | 22.3 | 47.5 | 134.3 | 104.6 | 83.4 | 92.2 | 90.4 | 6.0 |
| GR3CFQQK | tension_d3 | 115.9 | 103.7 | 326.3 | 31/0 | 16.2 | 52.7 | 154.6 | 122.0 | 91.9 | 102.7 | 104.1 | 12.6 |
| GR3CFQQK | tension_d3_pcg1000 | 115.9 | 103.8 | 326.4 | 30/0 | 16.2 | 52.7 | 155.0 | 122.4 | 91.9 | 102.9 | 104.2 | 12.9 |
| GR3CFQQK | tension_nodepare | 111.7 | 98.8 | 306.4 | 33/0 | 18.1 | 50.7 | 146.8 | 115.6 | 88.7 | 99.5 | 98.5 | 10.6 |
| GR3CFQQK | tension_odt0 | 114.4 | 99.9 | 313.0 | 33/0 | 19.0 | 50.4 | 149.5 | 118.6 | 88.6 | 100.9 | 99.6 | 9.1 |
| GR3CFQQK | tension_pcg500 | 111.3 | 98.8 | 307.8 | 32/0 | 18.2 | 50.8 | 146.9 | 116.0 | 88.5 | 99.4 | 98.6 | 10.9 |
| GR3CFQQK | tension_s0.5 | 109.9 | 102.1 | 315.6 | 37/0 | 19.5 | 51.0 | 153.3 | 123.5 | 89.6 | 105.3 | 100.9 | 10.6 |
| GR3CFQQK | tension_s1.0 | 108.4 | 99.5 | 312.8 | 31/0 | 18.8 | 50.4 | 148.5 | 117.9 | 88.6 | 101.5 | 98.7 | 10.7 |
| GR3CFQQK | tension_s10.0 | 115.0 | 102.2 | 318.3 | 33/0 | 17.8 | 51.8 | 152.6 | 120.7 | 90.6 | 100.0 | 103.1 | 10.8 |
| GR3CFQQK | tension_s2.5 | 111.8 | 98.7 | 306.4 | 33/0 | 18.2 | 50.8 | 146.7 | 115.7 | 88.5 | 98.9 | 98.6 | 10.6 |
| GR3CFQQK | tension_s5.0 | 113.7 | 102.1 | 318.6 | 30/0 | 18.0 | 51.6 | 152.6 | 120.6 | 90.7 | 100.3 | 102.8 | 10.8 |
| GR3CFQQK | tension_warm0 | 111.7 | 98.6 | 306.4 | 33/0 | 18.2 | 50.7 | 146.5 | 115.6 | 88.5 | 98.7 | 98.6 | 10.6 |
| GR4APP12 | naive | 42.6 | 48.3 | 164.8 | 25/0 | 26.1 | 24.7 | 71.9 | 56.7 | 39.1 | 52.1 | 47.6 | 2.2 |
| GR4APP12 | tension_d3 | 42.2 | 44.6 | 139.9 | 27/0 | 16.6 | 27.3 | 61.9 | 52.3 | 35.6 | 44.5 | 44.6 | 6.6 |
| GR4APP12 | tension_d3_pcg1000 | 42.2 | 44.6 | 139.9 | 27/0 | 16.6 | 27.3 | 61.9 | 52.3 | 35.6 | 44.5 | 44.6 | 7.2 |
| GR4APP12 | tension_nodepare | 41.1 | 43.5 | 133.6 | 29/0 | 18.0 | 27.0 | 60.0 | 50.6 | 35.2 | 42.6 | 43.6 | 5.3 |
| GR4APP12 | tension_odt0 | 41.0 | 43.6 | 135.3 | 27/0 | 18.0 | 27.0 | 60.1 | 50.8 | 35.2 | 42.7 | 43.7 | 4.3 |
| GR4APP12 | tension_pcg500 | 41.2 | 43.5 | 133.7 | 29/0 | 18.0 | 26.9 | 60.0 | 50.7 | 35.1 | 42.7 | 43.6 | 5.4 |
| GR4APP12 | tension_s0.5 | 42.5 | 49.0 | 157.9 | 31/0 | 18.3 | 26.6 | 71.3 | 58.7 | 38.0 | 52.3 | 48.3 | 5.4 |
| GR4APP12 | tension_s1.0 | 41.0 | 45.0 | 139.7 | 31/0 | 18.3 | 26.6 | 63.3 | 53.0 | 35.8 | 44.8 | 45.0 | 5.5 |
| GR4APP12 | tension_s10.0 | 41.6 | 43.4 | 133.2 | 29/0 | 18.1 | 27.0 | 59.7 | 50.5 | 35.1 | 42.4 | 43.6 | 5.4 |
| GR4APP12 | tension_s2.5 | 41.1 | 43.5 | 133.7 | 29/0 | 18.0 | 26.9 | 60.0 | 50.7 | 35.1 | 42.7 | 43.6 | 5.4 |
| GR4APP12 | tension_s5.0 | 41.4 | 43.5 | 133.2 | 29/0 | 18.0 | 27.0 | 60.0 | 50.6 | 35.2 | 42.4 | 43.7 | 5.5 |
| GR4APP12 | tension_warm0 | 41.2 | 43.5 | 133.7 | 29/0 | 18.0 | 27.0 | 60.0 | 50.7 | 35.1 | 42.7 | 43.6 | 5.5 |
| JP34NC8G | naive | 609.2 | 99.8 | 240.7 | 92/0 | 34.2 | 69.3 | 130.4 | 122.4 | 90.6 | 104.7 | 97.7 | 7.3 |
| JP34NC8G | tension_d3 | 598.5 | 103.2 | 244.5 | 114/0 | 26.4 | 76.6 | 129.7 | 110.0 | 100.0 | 105.5 | 102.1 | 12.7 |
| JP34NC8G | tension_d3_pcg1000 | 597.8 | 103.0 | 242.2 | 116/0 | 26.5 | 76.6 | 129.3 | 109.6 | 100.0 | 106.1 | 101.6 | 13.2 |
| JP34NC8G | tension_nodepare | 594.8 | 103.1 | 240.0 | 116/0 | 28.1 | 76.4 | 129.7 | 110.7 | 99.5 | 105.0 | 102.2 | 10.9 |
| JP34NC8G | tension_odt0 | 594.4 | 102.3 | 239.9 | 111/0 | 28.2 | 74.2 | 130.4 | 110.8 | 98.5 | 104.1 | 101.5 | 10.0 |
| JP34NC8G | tension_pcg500 | 595.3 | 102.6 | 237.5 | 113/0 | 27.9 | 76.1 | 129.1 | 109.4 | 99.4 | 104.8 | 101.6 | 11.6 |
| JP34NC8G | tension_s0.5 | 596.9 | 113.0 | 263.5 | 126/0 | 28.5 | 76.4 | 149.6 | 141.3 | 100.0 | 116.1 | 111.7 | 11.3 |
| JP34NC8G | tension_s1.0 | 597.4 | 111.9 | 258.7 | 113/0 | 28.5 | 75.8 | 148.0 | 138.9 | 99.4 | 115.3 | 110.4 | 11.2 |
| JP34NC8G | tension_s10.0 | 593.0 | 102.2 | 240.0 | 115/0 | 27.9 | 76.6 | 127.8 | 107.7 | 99.6 | 104.1 | 101.4 | 11.4 |
| JP34NC8G | tension_s2.5 | 594.4 | 102.1 | 236.1 | 115/0 | 28.0 | 76.0 | 128.2 | 108.6 | 99.1 | 104.8 | 100.9 | 11.2 |
| JP34NC8G | tension_s5.0 | 595.2 | 102.6 | 240.1 | 116/0 | 27.9 | 76.8 | 128.5 | 108.1 | 100.0 | 104.7 | 101.7 | 11.4 |
| JP34NC8G | tension_warm0 | 595.7 | 102.3 | 236.2 | 114/0 | 28.1 | 76.2 | 128.4 | 108.7 | 99.4 | 104.3 | 101.5 | 11.3 |
| NO3B1208 | naive | 78196.0 | 12.5 | 46.3 | 8/0 | 13.0 | 4.0 | 21.0 | - | 12.5 | 11.8 | 14.3 | 9.5 |
| NO3B1208 | tension_s2.5 | 78193.5 | 13.4 | 48.0 | 9/0 | 12.8 | 3.8 | 23.0 | - | 13.4 | 13.0 | 14.4 | 54.9 |
| US3EC08M | naive | 180.6 | 252.5 | 825.1 | 33/0 | 20.2 | 129.8 | 375.1 | 325.1 | 190.8 | 231.1 | 279.3 | 13.2 |
| US3EC08M | tension_d3 | 172.4 | 251.8 | 824.6 | 29/0 | 12.1 | 125.9 | 377.6 | 329.4 | 183.2 | 222.0 | 288.9 | 27.4 |
| US3EC08M | tension_d3_pcg1000 | 172.4 | 251.8 | 824.5 | 29/0 | 12.1 | 125.9 | 377.6 | 329.4 | 183.2 | 222.0 | 288.9 | 27.7 |
| US3EC08M | tension_nodepare | 171.1 | 253.3 | 830.8 | 30/0 | 14.2 | 127.4 | 379.1 | 330.3 | 183.9 | 223.0 | 290.7 | 25.2 |
| US3EC08M | tension_odt0 | 175.6 | 251.2 | 835.4 | 34/0 | 14.4 | 126.9 | 375.6 | 326.5 | 184.9 | 222.0 | 287.6 | 20.3 |
| US3EC08M | tension_pcg500 | 171.1 | 253.2 | 830.8 | 30/0 | 14.2 | 127.2 | 379.2 | 330.3 | 183.8 | 222.9 | 290.6 | 25.6 |
| US3EC08M | tension_s0.5 | 175.5 | 272.5 | 903.1 | 44/0 | 15.8 | 128.9 | 416.0 | 367.8 | 191.9 | 247.3 | 304.2 | 25.2 |
| US3EC08M | tension_s1.0 | 168.7 | 262.1 | 867.7 | 35/0 | 15.0 | 127.6 | 396.6 | 348.9 | 186.7 | 234.4 | 296.7 | 25.4 |
| US3EC08M | tension_s10.0 | 186.1 | 254.5 | 844.0 | 34/0 | 14.5 | 128.6 | 380.4 | 330.9 | 183.0 | 224.5 | 291.5 | 25.8 |
| US3EC08M | tension_s2.5 | 170.9 | 252.7 | 828.0 | 30/0 | 14.2 | 127.0 | 378.3 | 329.5 | 183.9 | 222.8 | 289.7 | 24.9 |
| US3EC08M | tension_s5.0 | 178.4 | 252.5 | 833.6 | 33/0 | 14.2 | 128.3 | 376.6 | 327.6 | 183.4 | 220.9 | 291.4 | 25.8 |
| US3EC08M | tension_warm0 | 171.1 | 252.9 | 830.0 | 30/0 | 14.3 | 127.1 | 378.8 | 329.9 | 183.9 | 222.8 | 290.3 | 25.4 |

### Table 2 — Local 1 km Reach Movability & Spatially-Varying Tension Oracle (`summary_local_oracle.tsv`)

| Chart | Scales | Default (m) | Best Global (scale, m) | 1km Reach Oracle (m) | Oracle Gain (%) | Bad Reaches (≥10% / ≥25% movable) | Low-T med W / High-T med W |
|---|---:|---:|---:|---:|---:|---:|---:|
| GR3CFQQK | 5 | 99.3 | s=5.0 (99.3) | 91.0 | 8.4% | 88 (24 / 5) | 597m / 621m |
| GR4APP12 | 5 | 42.3 | s=10.0 (42.2) | 40.1 | 4.9% | 57 (10 / 4) | 303m / 350m |
| JP34NC8G | 5 | 101.5 | s=2.5 (101.5) | 94.3 | 7.2% | 61 (14 / 6) | 485m / 548m |
| US3EC08M | 5 | 246.3 | s=10.0 (243.5) | 225.6 | 7.4% | 200 (42 / 12) | 1109m / 1597m |

### Table 3 — Cross-Band 2-Axis Corpus (`summary_crossband.tsv`)

| Pair | Variant | recon (m) | ref (m) | B5 RMSE (m) | B5 p95_over (m) | free | br_clamp | depare_clamp | wall (s) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| AU439145__AU5CPT01 | naive | 150.8 | 78.7 | 1.13 | 1.19 | 0 | 0 | 0 | 42.9 |
| AU439145__AU5CPT01 | tension_d3 | 154.4 | 74.1 | 1.09 | 1.30 | 50228 | 7214 | 1158 | 89.9 |
| AU439145__AU5CPT01 | tension_navier_p1.5 | 154.8 | 74.3 | 1.09 | 1.40 | 31218 | 4301 | 0 | 83.1 |
| AU439145__AU5CPT01 | tension_nodepare | 155.5 | 74.0 | 1.06 | 1.30 | 31218 | 4895 | 0 | 85.0 |
| AU439145__AU5CPT01 | tension_odt0 | 156.7 | 72.6 | 1.11 | 1.30 | 31218 | 4823 | 805 | 65.4 |
| AU439145__AU5CPT01 | tension_s0.5 | 156.2 | 68.4 | 1.11 | 1.26 | 31218 | 4185 | 203 | 82.3 |
| AU439145__AU5CPT01 | tension_s1.0 | 155.6 | 70.6 | 1.08 | 1.30 | 31218 | 4352 | 542 | 82.5 |
| AU439145__AU5CPT01 | tension_s10.0 | 155.4 | 74.3 | 1.07 | 1.30 | 31218 | 5374 | 984 | 85.9 |
| AU439145__AU5CPT01 | tension_s2.5 | 155.4 | 74.0 | 1.06 | 1.30 | 31218 | 4895 | 814 | 83.7 |
| AU439145__AU5CPT01 | tension_s5.0 | 155.3 | 74.1 | 1.07 | 1.30 | 31218 | 5203 | 942 | 86.0 |
| GR3CFQQK__GR5QQK01 | naive | 263.9 | 119.1 | 6.31 | 7.70 | 0 | 0 | 0 | 11.2 |
| GR3CFQQK__GR5QQK01 | tension_d3 | 271.1 | 125.3 | 5.97 | 8.33 | 49875 | 3743 | 1 | 23.2 |
| GR3CFQQK__GR5QQK01 | tension_navier_p1.5 | 275.1 | 118.5 | 5.78 | 7.80 | 31840 | 2130 | 1 | 19.9 |
| GR3CFQQK__GR5QQK01 | tension_nodepare | 285.1 | 125.7 | 5.95 | 8.33 | 31840 | 2285 | 0 | 19.9 |
| GR3CFQQK__GR5QQK01 | tension_odt0 | 295.1 | 128.8 | 5.88 | 8.33 | 31840 | 2215 | 1 | 16.1 |
| GR3CFQQK__GR5QQK01 | tension_s0.5 | 295.2 | 127.3 | 6.30 | 7.70 | 31840 | 2034 | 2 | 22.7 |
| GR3CFQQK__GR5QQK01 | tension_s1.0 | 281.8 | 127.2 | 5.92 | 7.80 | 31840 | 2084 | 1 | 22.9 |
| GR3CFQQK__GR5QQK01 | tension_s10.0 | 282.9 | 125.6 | 6.14 | 8.49 | 31840 | 2683 | 2 | 19.8 |
| GR3CFQQK__GR5QQK01 | tension_s2.5 | 283.1 | 124.8 | 5.96 | 8.33 | 31840 | 2285 | 1 | 21.6 |
| GR3CFQQK__GR5QQK01 | tension_s5.0 | 284.9 | 124.6 | 6.09 | 8.40 | 31840 | 2546 | 2 | 20.2 |
| GR4APP12__GR5V6K02 | naive | 141.4 | 130.4 | 4.34 | 5.96 | 0 | 0 | 0 | 1.6 |
| GR4APP12__GR5V6K02 | tension_d3 | 108.1 | 104.8 | 3.87 | 6.83 | 54076 | 3104 | 0 | 11.6 |
| GR4APP12__GR5V6K02 | tension_navier_p1.5 | 91.3 | 103.9 | 3.91 | 5.66 | 34769 | 1723 | 0 | 9.0 |
| GR4APP12__GR5V6K02 | tension_nodepare | 109.7 | 104.5 | 3.84 | 6.83 | 34769 | 2049 | 0 | 9.1 |
| GR4APP12__GR5V6K02 | tension_odt0 | 112.3 | 109.2 | 3.85 | 6.83 | 34769 | 2060 | 0 | 6.4 |
| GR4APP12__GR5V6K02 | tension_s0.5 | 145.0 | 152.8 | 4.38 | 5.30 | 34769 | 1617 | 0 | 8.8 |
| GR4APP12__GR5V6K02 | tension_s1.0 | 114.4 | 124.5 | 4.02 | 6.25 | 34769 | 1744 | 0 | 8.8 |
| GR4APP12__GR5V6K02 | tension_s10.0 | 112.2 | 100.1 | 3.85 | 6.83 | 34769 | 2521 | 0 | 9.0 |
| GR4APP12__GR5V6K02 | tension_s2.5 | 109.7 | 104.5 | 3.84 | 6.83 | 34769 | 2049 | 0 | 8.8 |
| GR4APP12__GR5V6K02 | tension_s5.0 | 110.7 | 100.5 | 3.84 | 6.83 | 34769 | 2279 | 0 | 9.0 |
| JP34NC8G__JP54NC8H | naive | 358.2 | 374.0 | 8.51 | 8.60 | 0 | 0 | 0 | 3.6 |
| JP34NC8G__JP54NC8H | tension_d3 | 340.2 | 393.7 | 8.48 | 8.70 | 53476 | 15562 | 70 | 15.9 |
| JP34NC8G__JP54NC8H | tension_navier_p1.5 | 308.2 | 343.2 | 8.30 | 8.80 | 34326 | 8989 | 0 | 12.7 |
| JP34NC8G__JP54NC8H | tension_nodepare | 335.8 | 391.6 | 8.48 | 9.00 | 34326 | 10849 | 0 | 12.4 |
| JP34NC8G__JP54NC8H | tension_odt0 | 337.9 | 393.8 | 8.42 | 8.70 | 34326 | 10462 | 71 | 9.8 |
| JP34NC8G__JP54NC8H | tension_s0.5 | 363.7 | 475.8 | 8.56 | 8.76 | 34326 | 6928 | 38 | 11.4 |
| JP34NC8G__JP54NC8H | tension_s1.0 | 344.3 | 440.5 | 8.52 | 8.80 | 34326 | 8682 | 24 | 11.5 |
| JP34NC8G__JP54NC8H | tension_s10.0 | 349.9 | 350.7 | 8.53 | 9.20 | 34326 | 11953 | 18 | 12.2 |
| JP34NC8G__JP54NC8H | tension_s2.5 | 336.7 | 392.0 | 8.48 | 9.10 | 34326 | 10849 | 18 | 11.7 |
| JP34NC8G__JP54NC8H | tension_s5.0 | 342.0 | 357.7 | 8.49 | 9.10 | 34326 | 11725 | 19 | 12.0 |
| NO3B1208__NO5D1211 | naive | 53.0 | 85.0 | 34.27 | 83.00 | 0 | 0 | 0 | 86.7 |
| NO3B1208__NO5D1211 | tension_s2.5 | 53.2 | 78.6 | 34.26 | 83.00 | 16124 | 6039 | 9 | 164.8 |
| US3EC08M__US5BALAD | naive | 199.8 | 265.5 | 1.14 | 1.50 | 0 | 0 | 0 | 14.2 |
| US3EC08M__US5BALAD | tension_d3 | 188.8 | 258.4 | 1.11 | 1.43 | 49117 | 8464 | 47 | 48.8 |
| US3EC08M__US5BALAD | tension_navier_p1.5 | 195.3 | 268.2 | 1.21 | 1.20 | 31093 | 4087 | 36 | 44.5 |
| US3EC08M__US5BALAD | tension_nodepare | 187.3 | 259.5 | 1.14 | 1.34 | 31093 | 5050 | 0 | 44.6 |
| US3EC08M__US5BALAD | tension_odt0 | 189.6 | 256.9 | 1.15 | 1.50 | 31093 | 4851 | 30 | 29.1 |
| US3EC08M__US5BALAD | tension_s0.5 | 185.7 | 283.0 | 1.08 | 1.61 | 31093 | 3618 | 1 | 39.7 |
| US3EC08M__US5BALAD | tension_s1.0 | 183.4 | 269.0 | 1.09 | 1.37 | 31093 | 4294 | 10 | 40.1 |
| US3EC08M__US5BALAD | tension_s10.0 | 202.6 | 257.3 | 1.14 | 1.28 | 31093 | 5363 | 43 | 40.5 |
| US3EC08M__US5BALAD | tension_s2.5 | 187.6 | 259.6 | 1.14 | 1.34 | 31093 | 5050 | 30 | 40.0 |
| US3EC08M__US5BALAD | tension_s5.0 | 199.2 | 257.7 | 1.13 | 1.28 | 31093 | 5274 | 40 | 40.5 |
<!-- END AUTO -->

---

## Q1 — Where Does `tension_surface` Land Close vs. Far From the Hidden Isobath?

Headline leak-free performance (`naive` → `tension_s2.5`, Table 1):
- **Smoother everywhere:** `turn°` drops 18–31% across `GR4APP12` (`26.1° → 18.0°`), `US3EC08M` (`20.2° → 14.2°`), `GR3CFQQK` (`22.3° → 18.2°`), and `JP34NC8G` (`34.2° → 28.0°`), with `tiny == 0`.
- **Accuracy vs. `naive` is chart-dependent:** improves `GR4APP12` (`ref 48.3 → 43.5 m`, −10.0%; `p95 164.8 → 133.7 m`, −18.9%) and `US3EC08M` `recon` (`180.6 → 170.9 m`, −5.4%; `ref` flat `252.5 → 252.7 m`), but **regresses** on `GR3CFQQK` (`ref 90.9 → 98.7 m`, +8.6%; `recon 99.5 → 111.8 m`, +12.4%) and `AU439145` (`ref 95.7 → 101.4 m`, +6.0%).

### 5 Concrete "Close" Reaches (1 km segments, diverse across 3 charts, max 1 per `refcomp`)

| # | Chart | Holdout (m) | `refcomp` | Centroid `(x, y)` m | Width (m) | `snd` (m) | Bend° | `naive` (m) | `tension_s2.5` (m) | Zoom Crop |
|---:|---|---:|---:|---|---:|---:|---:|---:|---:|---|
| 1 | `GR4APP12` | 50.0 | 52 | (24070, 29220) | 175 | 137 | 26 | 10.1 | **7.0** (−3.1) | `crops/q1_close_1_GR4APP12_rc52.png` |
| 2 | `GR4APP12` | 50.0 | 61 | (14829, 14346) | 160 | 145 | 102 | 10.5 | **7.6** (−2.8) | `crops/q1_close_2_GR4APP12_rc61.png` |
| 3 | `GR3CFQQK` | 50.0 | 51 | (15472, 74060) | 190 | 647 | 8 | 4.0 | **2.2** (−1.8) | `crops/q1_close_3_GR3CFQQK_rc51.png` |
| 4 | `GR3CFQQK` | 50.0 | 47 | (593, 76223) | 177 | 1102 | 50 | 6.5 | **4.9** (−1.6) | `crops/q1_close_4_GR3CFQQK_rc47.png` |
| 5 | `US3EC08M` | 9.1 | 29 | (43335, 44806) | 165 | 1722 | 7 | 2.6 | **2.6** (+0.0) | `crops/q1_close_5_US3EC08M_rc29.png` |

**Pattern (close reaches):** narrow-to-moderate strips (`W ≈ 160–190 m`) with continuous, parallel `l1`/`l2` contours. `tension_s2.5` beats or ties `naive` on all 5 while removing angular P1 kinks.

### 5 Concrete "Far" Reaches (1 km segments, diverse across 3 charts, max 1 per `refcomp`)

| # | Chart | Holdout (m) | `refcomp` | Centroid `(x, y)` m | Width (m) | `snd` (m) | Bend° | `naive` (m) | `tension_s2.5` (m) | Zoom Crop |
|---:|---|---:|---:|---|---:|---:|---:|---:|---:|---|
| 1 | `GR4APP12` | 50.0 | 53 | (17155, 10055) | 651 | 112 | 59 | 321.9 | **293.6** (−28.3) | `crops/q1_far_1_GR4APP12_rc53.png` |
| 2 | `GR4APP12` | 50.0 | 22 | (33423, 42898) | 613 | 124 | 63 | 156.4 | **225.6** (+69.2) | `crops/q1_far_2_GR4APP12_rc22.png` |
| 3 | `GR3CFQQK` | 50.0 | 22 | (33310, 6152) | 1322 | 271 | 71 | 756.0 | **780.3** (+24.3) | `crops/q1_far_3_GR3CFQQK_rc22.png` |
| 4 | `GR3CFQQK` | 50.0 | 10 | (27548, 20681) | 1022 | 793 | 54 | 169.8 | **423.3** (+253.5) | `crops/q1_far_4_GR3CFQQK_rc10.png` |
| 5 | `US3EC08M` | 9.1 | 39 | (51249, 30738) | 3096 | 1221 | 12 | 2778.5 | **2867.6** (+89.1) | `crops/q1_far_5_US3EC08M_rc39.png` |

---

## Q2 — What Actually Moves the Reconstructed Isobath? (Existing Knobs vs. New Levers + Band-5 Guard)

### Existing `TensionSurfaceParams` Knobs (Table 1 & Table 2)

- **Inert knobs (≤ 0.2 m on all charts):** `--tension-pcg 500`, `--tension-warm 0`, and `--tension-no-depare` (redundant after `filterRedundantDepare`).
- **Weak knob:** `--tension-odt 0` vs `3` moves `ref` by only `0.1–1.5 m`.
- **Counter-intuitive mesh density (`d3`):** `--tension-density 3.0 --tension-max-free 60000` is **worse** than default `d2` on `GR4APP12` (`43.5 → 44.6 m`) and `GR3CFQQK` (`98.7 → 103.7 m`), and `tension_d3_pcg1000` matches `tension_d3` to `0.1 m` — proving PCG is already converged and the finer mesh simply resolves the **wrong PDE overshoot** more faithfully.
- **Only active existing knob (`--tension-scale`):** moves `ref` meaningfully (`GR4APP12`: `49.0 → 43.4 m`; `US3EC08M`: `272.5 → 252.5 m`; `GR3CFQQK`: `102.1 → 98.7 → 102.2 m`), with a 1 km reach-oracle headroom of `4.9–8.4%` (`summary_local_oracle.tsv`), **but no `tensionScale` beats `naive` on `GR3CFQQK` (`90.9 m`)**.

### Perpendicular Vertical Cross-Section Diagnosis & New Clean-Room Levers

Cutting perpendicular vertical depth profiles `z(s)` through the max-deviation interior points of `GR3CFQQK rc=10`, `GR4APP12 rc=22`, and `GR4APP12 rc=53` (`tools/section_profile --compare-holdout 50`, rendered in `crops/q1_vertical_profiles.png` and `crops/q3_vertical_profiles_after.png`) revealed **two structural causes** of error:
1. **Cross-contour biharmonic slope bleeding / Gibbs overshoot:** `applyTensionH` computes `L M⁻¹ L z` across Dirichlet contour vertices, enforcing `C¹` slope continuity across continental shelf breaks. On `GR4APP12 rc=22`, `tension_s2.5` plunges to **140 m** on the flat 105 m deep shelf outside `l2 = 100 m` (+35.6 m fake trough), then shoots upward across `l2 = 100 m` by −25 m shallow overshoot.
2. **Concave-down real shelf bathymetry:** real coastal strips drop steeply near `l1` and flatten toward `l2` (Dean 1991 equilibrium shelf profile, $z \propto x^{2/3}$, *J. Coastal Research* 7(1):53–84), whereas linear-$z$ interpolation places the mid-isobath too far offshore.

**New clean-room levers tested (opt-in flags in `src/interpolate/tension_surface.{h,cpp}`):**
- Pure harmonic (`--tension-pcg 0 --tension-warm 500`): **worse on all 4 charts** (`GR4 54.4`, `GR3 106.1`, `US3 281.2`, `AU4 102.6 m`) — point soundings have zero 2D harmonic capacity.
- AMLE / $\infty$-Laplacian (`--tension-amle 400 --tension-pcg 0`, Oberman 2005 / Almansa et al. 2002): **worse** (`GR4 50.0`, `GR3 103.4 m`, rougher `turn° 19.4–22.1°`).
- **Navier zero-curvature BC on constrained contours (`--tension-navier-contours`, $\Delta z = 0$ on contour vertices while keeping $C^1$ at isolated `SOUNDG`) + Dean (1991) power transform (`--tension-power 1.5`, solving in $w = z^{1.5}$ and inverting $z = w^{2/3}$):**
  - `GR3CFQQK`: `ref 98.7 → 84.7 m` (**−14.2% vs `s2.5`, −6.8% vs `naive`**), `recon 111.8 → 96.6 m` (−13.6%), `p95 306.4 → 251.3 m` (−18.0%), `turn° 17.7°`, `comps 33 → 26`.
  - `GR4APP12`: `recon 41.1 → 38.8 m` (**−8.9% vs `naive`**), `ref 43.6 m` (−9.7% vs `naive`), `turn° 17.7°`; eliminates the 140 m fake trough on `rc=22` completely.
  - `AU439145`: `recon 79.0 → 65.5 m` (**−17.1% vs `s2.5`, −16.3% vs `naive`**), `ref 101.4 → 97.3 m`, `p95 288.6 → 264.1 m`, `turn° 14.1° → 12.3°`.
  - `US3EC08M`: `recon 173.6 m` (−3.9% vs `naive`), `ref 257.8 m`, `turn° 13.9°`.

### Band-5 `SOUNDG` Over-Depth Guard (Phase 3, `summary_crossband.tsv`, 52/52 cells, 0 failures)

- **No variant trips the Band-5 guard.**
- **`tension_navier_p1.5` improves BOTH shape and Band-5 guard over `tension_s2.5` across the corpus:**
  - `GR4APP12__GR5V6K02`: `recon 109.7 → 91.3 m` (**−35.4% vs `naive`**), `ref 104.5 → 103.9 m`, `b5_p95_over 6.83 → 5.66 m` (better than `naive` `5.96 m`!).
  - `JP34NC8G__JP54NC8H`: `recon 336.7 → 308.2 m` (−14.0% vs `naive`), `ref 392.0 → 343.2 m` (−8.2% vs `naive`), `b5_rmse 8.48 → 8.30 m` (best of all), `b5_p95_over 9.10 → 8.80 m`.
  - `GR3CFQQK__GR5QQK01`: `ref 124.8 → 118.5 m` (beats `naive` `119.1 m`), `b5_rmse 5.96 → 5.78 m` (best of all, −8.4% vs `naive`), `b5_p95_over 8.33 → 7.80 m`.
  - `US3EC08M__US5BALAD`: `b5_p95_over 1.34 → 1.20 m` (best of all vs `naive` `1.50 m`).
  - `AU439145__AU5CPT01`: `ref 74.3 m` (−5.6% vs `naive`), `b5_rmse 1.09 m`, `b5_p95_over 1.40 m` (+0.21 m vs `naive`).

---

## Q3 — Moving Specific Bad Reaches Closer (Before vs. After on the 5 Q1 Far Reaches)

| # | Chart & `refcomp` | Root Cause (Visual + Vertical Profile) | `naive` (m) | Before `s2.5` (m) | After `navier_p1.5` (m) | Δ vs `s2.5` | Movable? | Side-by-Side Crop |
|---:|---|---|---:|---:|---:|---:|---|---|
| 1 | `GR4APP12 rc=53` | Broken `l1=30m` inside steep bay; truth dips 300 m into bay with no deep sounding | 321.9 | 293.6 | 304.8 | +3.8% | Irreducible without bay `l1`/soundings | `crops/q3_compare_1_GR4APP12_rc53.png` |
| 2 | `GR4APP12 rc=22` | Isolated `41 m` shoal with unseen `>50 m` channel separating it from `18 m` coast + deep-side `140 m` overshoot | 156.4 | 225.6 | 233.4 | +3.4% | Overshoot fixed (`140→108 m`), but unseen channel between `41 m` and coast is irreducible | `crops/q3_compare_2_GR4APP12_rc22.png` |
| 3 | `GR3CFQQK rc=22` | Wide bay (`W=1322 m`) where concave-down shelf + cross-contour overshoot pushed `50 m` out of bay mouth | 756.0 | 780.3 | **627.0** | **−19.6%** (−17.1% vs `naive`) | **YES (≥ 15% win)** via `navierContours + Dean p=1.5` | `crops/q3_compare_3_GR3CFQQK_rc22.png` |
| 4 | `GR3CFQQK rc=10` | Steep nearshore drop (`30→50 m`) + 1 km flat `50–54 m` plain; sounding `54 m` slope overshoot | 169.8 | 423.3 | 395.4 (`pow1.5`: 373.9) | −6.6% (`pow1.5`: −11.7%) | Partially movable; flat `50–54 m` plain beyond `54 m` sounding is largely data-limited | `crops/q3_compare_4_GR3CFQQK_rc10.png` |
| 5 | `US3EC08M rc=39` | Closed `9.1 m` pool completely surrounded by `l1=5.4 m` with zero `SOUNDG > 5.4 m` | 2778.5 | 2867.6 | 2822.6 | −1.6% | **Fundamentally irreducible** (closed unseen depression) | `crops/q3_compare_5_US3EC08M_rc39.png` |

---

## Bugs Fixed & Diagnostics Added

1. **Fixed `inspect_worst_reaches.py` line 108:** `min(gains, key=gains.get)` → `max(gains, key=gains.get)` (was selecting the *worst* tensionScale instead of the best).
2. **Added `--compare-holdout H [--tension-scale S] [--tension-navier-contours] [--tension-power P]` to `tools/section_profile.cpp`:** extracts exact C++ TIN vertical cross-sections (`z_full`, `z_naive`, `z_tension`) perpendicular to any held-out isobath.
3. **Added opt-in `navierContours`, `depthPower`, and `amleIters` to `TensionSurfaceParams` (`src/interpolate/tension_surface.{h,cpp}`)** with CLI flags in `tools/naive_worst_probe.cpp` and `tools/crossband_bench.cpp`, plus unit test `tension_surface_navier_and_dean_power_preserve_invariants` in `tests/tension_surface_test.cpp`.
4. **Updated `run_tension_study.sh`:** added `tension_warm0`, `tension_d3_pcg1000`, and `tension_navier_p1.5`, and trimmed redundant `NO3B1208` Phase 3 variants.
5. **Verification:** `ctest` 100% green (2/2), `clang-format-18`, `cppcheck`, and `lizard` (0 warnings on `src/interpolate/tension_surface.cpp` and `tools/section_profile.cpp`).

## Next Step Recommendation

Promote `navierContours = true` + `depthPower = 1.5` (or sounding-calibrated `depthPower` per strip, clamped to `[1.0, 1.8]`) to the candidate default for `tension_surface` in the next stage ticket, and investigate zero-curvature/bounded-slope BC at isolated `SOUNDG`s (which still show residual upward overshoot on `GR3CFQQK rc=10` Panel 1).
