# #217 measured tables

Raw: `backlog/glm/217/audit_raw.txt` (per-chart files under `raw/`). Deterministic. Population labels are explicit; no hidden/truth data enters the features.

## 1. Audit of existing classifiers (#142/#143) on the frozen charts

Counts are faces unless marked; `corrCh>0` = faces where the multi-scale corridor witness (`probes 1/1.5/2.0`) gave any Channel vote; `chain` = #142 pocket seeding + greedy chaining at win knobs (H=200, rimTol=2, minCut=1, step=50).

| chart | faces | classifyAll Ch / Ri | corrCh>0 | network paths ch/ri | network faces ch/ri | skel raw / flats | pockets / seedPass / chains / crossed | fusionBest Ch | changed vs classifyAll |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| AU439145 | 559293 | 1234 / 929 | 47626 | 37/14 | 1234/929 | 337093 / 96108 | 2750 / 478 / 478 / 9538 | 27111 | 198146/559293 |
| GR3CFQQK | 140204 | 748 / 1135 | 14310 | 17/56 | 748/1135 | 56354 / 10645 | 3271 / 291 / 291 / 769 | 6378 | 24248/140204 |
| GR4APP12 | 92890 | 328 / 249 | 10326 | 3/9 | 328/249 | 32488 / 4077 | 1741 / 223 / 223 / 840 | 4787 | 16124/92890 |
| JP34NC8G | 96945 | 2040 / 2453 | 10865 | 70/134 | 2040/2453 | 19477 / 4685 | 744 / 154 / 154 / 513 | 5512 | 21309/96945 |
| JP44MONC | 35426 | 328 / 796 | 3548 | 8/23 | 328/796 | 8444 / 2564 | 407 / 41 / 41 / 174 | 1477 | 12557/35426 |
| NO3B1208 | 355777 | 2372 / 1258 | 55285 | 90/59 | 2372/1258 | 205014 / 36017 | 3857 / 376 / 376 / 808 | 31141 | 76393/355777 |
| US3EC08M | 359342 | 1760 / 1106 | 9672 | 44/44 | 1760/1106 | 36179 / 11837 | 1431 / 6 / 6 / 14 | 4840 | 22879/359342 |
| trench_80 | 1090 | 26 / 21 | 0 | 1/1 | 26/21 | 679 / 243 | 41 / 0 / 0 / 0 | 4 | 523/1090 |
| v1 | 6902 | 232 / 46 | 797 | 2/2 | 232/46 | 4169 / 891 | 12 / 8 / 8 / 208 | 659 | 2809/6902 |
| v2 | 374 | 20 / 32 | 54 | 1/1 | 20/32 | 90 / 4 | 2 / 2 / 2 / 24 | 39 | 235/374 |

`pocketsGE2` / `pitFaces` from the flood-flat witness and `maxLenM` of chains are in the raw `AUDIT` lines in `audit_raw.txt`.

## 2. Source-chart local regime features by control zone (p50 / p90)

All columns are source-chart-only (no held-out truth): `w` = nearest-point distance between the bracketing contour rungs; `steep` = Δz/w; `parallel` = angle between smoothed axial tangents of the two bracketing contours; `sndDensity` = cartographic soundings/km² in R=1 km; `sndPlaneRms` = RMS residual of their best-fit plane; `p1ChordDev` = |P1 depth − linear contour chord|; `dWall` = distance to nearest wall/coast segment; `mChannel` = #143 best-cell Channel membership (sum-rule raw score / 4).

| zone / population | n | w p50/p90 (m) | steep p50/p90 | parallel p50/p90 (°) | snd/km² p50/p90 | sndPlaneRms p50/p90 (m) | p1ChordDev p50/p90 (m) | dWall p50/p90 (m) | mChannel p50/p90 |
|---|---:|---|---:|---|---:|---|---|---|---|
| JP44 shelf (10 m) | 120 | 5657.2 / 8973.8 | 0.0010 / 0.0013 | 84.9 / 88.8 | 2.55 / 4.46 | 0.28 / 1.03 | 0.10 / 0.60 | 8115 / 9567 | 0.000 / 0.125 |
| trench_80 linear slope | 300 | 1426.7 / 2059.8 | 0.0140 / 0.0244 | 3.1 / 6.8 | 0.32 / 0.64 | nan / nan | 0.39 / 1.07 | nan / nan | 0.000 / 0.125 |
| GR4 bend (hidden 100 m) | 120 | 421.3 / 2320.3 | 0.0970 / 0.6639 | 19.3 / 84.5 | 3.82 / 5.41 | 23.42 / 37.97 | 2.18 / 5.87 | 96 / 582 | 0.000 / 0.125 |
| GR3 basin | 120 | 889.2 / 2173.2 | 0.0064 / 0.2513 | 4.8 / 30.4 | 1.27 / 1.59 | 2.82 / 10.95 | 3.26 / 9.65 | 109 / 398 | 0.000 / 0.250 |
| v2 channel zone | 120 | 135.6 / 424.9 | 0.0425 / 0.3572 | 57.1 / 86.9 | 16.87 / 16.87 | 8.45 / 8.45 | 0.29 / 1.14 | nan / nan | 0.000 / 0.746 |
| v2 channel-positive | 22 | 202.3 / 662.6 | 0.0399 / 0.1265 | 61.1 / 78.0 | 16.87 / 16.87 | 8.45 / 8.45 | 0.47 / 1.78 | nan / nan | 0.750 / 0.818 |
| v1 whole | 200 | 70.8 / 444.5 | 0.0744 / 0.1955 | 36.4 / 73.8 | 7.64 / 7.64 | 4.10 / 4.10 | 0.34 / 1.29 | 260 / 562 | 0.000 / 0.292 |
| v1 channel-positive | 11 | 106.4 / 296.1 | 0.0470 / 0.1457 | 18.9 / 36.1 | 7.64 / 7.64 | 4.10 / 4.10 | 0.51 / 1.16 | 299 / 482 | 0.625 / 0.792 |
| US3EC08M whole | 300 | 15273.0 / 53235.4 | 0.0003 / 0.0043 | 26.4 / 74.7 | 0.00 / 0.32 | 0.00 / 0.00 | 3.12 / 4.76 | 88 / 5868 | 0.000 / 0.000 |
| AU439145 whole | 250 | 253.9 / 1700.2 | 0.0119 / 0.0734 | 12.5 / 62.6 | 2.55 / 5.41 | 1.70 / 4.02 | 0.13 / 0.89 | 908 / 3062 | 0.000 / 0.125 |
| NO3B1208 whole | 250 | 257.5 / 7810.2 | 0.1244 / 0.8484 | 12.9 / 60.1 | 0.00 / 0.32 | nan / nan | 7.24 / 33.20 | 349 / 8975 | 0.000 / 0.250 |
| JP34NC8G whole | 250 | 6802.4 / 18889.8 | 0.0004 / 0.0302 | 37.0 / 71.7 | 0.95 / 1.59 | 1.25 / 8.20 | 0.73 / 2.83 | 65 / 625 | 0.000 / 0.125 |

## 3. Soft regime separability (source-chart-only features, no answer)

Regime weights are C1-continuous ramps normalized to a partition of unity (`summarize.py`; fixed geometric scales: w 0.8–3 km, steep 0.4–2 %, parallel 3–9°, sounding density 0.5–2 /km², plane RMS 1–6 m, P1 chord deviation 0.8–3 m, channel score `clamp(0.7*m_chain+0.6*m_network+0.15*m_corridor,0,1)`). Entry = fraction of rows whose argmax is that regime.

| zone / population | n | shelf | linear | curved | channel |
|---|---:|---:|---:|---:|---:|
| JP44 shelf (10 m) | 120 | 100% | 0% | 0% | 0% |
| trench_80 linear slope | 300 | 0% | 86% | 12% | 2% |
| GR4 bend (hidden 100 m) | 120 | 6% | 21% | 72% | 1% |
| GR3 basin | 120 | 21% | 14% | 64% | 1% |
| v2 channel zone | 120 | 0% | 17% | 65% | 18% |
| v2 channel-positive | 22 | 0% | 0% | 0% | 100% |
| v1 whole | 200 | 0% | 4% | 91% | 6% |
| v1 channel-positive | 11 | 0% | 0% | 0% | 100% |
| US3EC08M whole | 300 | 86% | 5% | 8% | 1% |
| AU439145 whole | 250 | 14% | 28% | 54% | 4% |
| NO3B1208 whole | 250 | 10% | 15% | 71% | 4% |
| JP34NC8G whole | 250 | 64% | 2% | 30% | 4% |

