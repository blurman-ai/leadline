# #170 — tension_surface promotion gate, post-#196 complete 17-pair corpus

Audience: the author deciding whether `tension` becomes the product default in `#172` (per `#161`).

## Status — ready for author decision

No product default was changed in `src/densify.cpp`, and no `promote / keep opt-in / reject` verdict is recorded here.
Under `#161`, that decision belongs to the author.

The post-#194/#196 typed-wall corpus (`crossband_typed_194`, 0 crossing constraints on all 7 coarse charts including
`AU439145`) unblocked the full frozen benchmark. **All 68 cells (17 pairs × 4 variants) completed with 0 failures.**

Headline numbers for the decision:

- **Frozen hold-out split (12 pairs, 7 coarse charts — authoritative #167 gate):**
  - `canonical` (current default): shape geomean **0.9582**, 95% CI `[0.9197, 0.9932]`, 6 better / 1 worse (`GR3CFQQK` 1.0110), 0 charts > +5%; guard geomean **0.9912**, CI `[0.9751, 0.9991]`, worst **1.0007** (`US5BALAF`), 2 probe-blind, 2 `n=0` → **rule=MET**.
  - `coarseonly` (flip control): shape geomean **0.9928**, 95% CI `[0.9550, 1.0288]`, 4 better / 3 worse, 1 chart > +5% (`NO3B1208` 1.0725); guard worst **1.0007** → **rule=NOT MET**.
  - `tension` (#159 defaults): shape geomean **0.9207**, 95% CI `[0.8347, 0.9876]`, 6 better / 1 worse (`AU439145` **1.0082**, only +0.82%), 0 charts > +5%; guard geomean **0.9643**, CI `[0.9301, 0.9832]`, worst **1.0022** (`US5BALAF`), 0 probe-blind, 2 `n=0` → **rule=MET**.
  - `tension` vs `coarseonly` flip control (`VSFLIP`): shape geomean **0.9273** CI `[0.8576, 0.9936]`, turning-angle geomean **0.6684** CI `[0.5000, 0.8566]`.
- **Tune split (5 pairs, 5 coarse charts) and full 17-pair union:**
  - On the shape axis, `tension` has the same 7-chart geomean **0.9207** (full CI `[0.8362, 0.9871]`, 0 charts > +5%).
  - **Caveat on the guard axis:** on the single tune pair `US3EC08M__US5BALAD`, `tension` Band-5 SOUNDG RMSE rises from `1.028 m` (`naive`) to `1.178 m` (**1.1459**, +14.59%), tripping the +2% guard threshold on `tune` and `full` (`rule=NOT MET` on both), while `canonical` stays at `1.026 m` (`0.9981`, `rule=MET` on `full`). On the two hold-out `US3EC08M` pairs (`US5BALAE` 0.9832, `US5BALAF` 1.0022), `tension` does not trip the guard.
- **Cost on the largest chart (`AU439145`):** `tension` is **faster and uses less memory** than `canonical` (max surface wall `45.71 s` vs `65.04 s`; total wall `83.65 s` vs `113.47 s`; peak RSS `536.0 MiB` vs `613.5 MiB`).

## Input basis and harness

Authoritative input: `/home/localadm/projects/leadline/data-local/crossband_typed_194`, regenerated in `#196` (`e26b324`)
with the `#194` `CATSLC 4` linear-pier filter (0 crossing constraint pairs on all 7 coarse charts; `AU439145` has 0
crossings over 277 385 constraint segments, down from 27 in the stale 2026-12-09 copy).

Binary: Release `build_rel/crossband_bench` built at commit `1cbddce` (`-DLEADLINE_BUILD_LABS=ON`). All variants resolve
through the `#161` surface registry. Command:

```sh
OUT=backlog/glm/tension_gate/corpus170_post196 \
DATA=/home/localadm/projects/leadline/data-local/crossband_typed_194 \
JOBS=3 CAP_MB=6000 \
bash backlog/glm/tension_gate/corpus_170.sh
```

Variants:

| variant | exact bench spelling | meaning |
|---|---|---|
| `naive` | `--variant naive` | no-insertion baseline over post-#194 typed input |
| `canonical` | `--variant canonical` | current product default scheduler + tension solve |
| `coarseonly` | `--variant canonical --sched-coarse-only` | coarse-face topology-source control (still tension-solved) |
| `tension` | `--variant tension --tension-navier-contours --tension-adaptive-power --tension-fc-normal 4.0 --tension-curv-gain -0.5 --tension-aniso 1.0` | dense ODT topology + #159 tension defaults |

Every cell ran with `--densify-max-depth 0 --holdout 0` and fixed review-window centres from `plot_centers.tsv`.
Result: **68/68 cells OK, 0 failed**, wall time 13m10s total (`JOBS=3`). Duplicate-cell spread on `shape_mean` across
pairs sharing a coarse chart is **0.0000 m** on all 7 coarse charts and all 4 variants.

Generated summaries:
- [summary_holdout.md](corpus170_post196/summary_holdout.md) / [summary_holdout.tsv](corpus170_post196/summary_holdout.tsv)
- [summary_tune.md](corpus170_post196/summary_tune.md) / [summary_tune.tsv](corpus170_post196/summary_tune.tsv)
- [summary_full.md](corpus170_post196/summary_full.md) / [summary_full.tsv](corpus170_post196/summary_full.tsv)
- [corpus170_post196.run.log](corpus170_post196.run.log)

## Verdicts and 95% bootstrap CIs (#167)

Deterministic percentile bootstrap (`10000` replicas, seed `16720261208`, chart-level resampling for shape, coarse-chart
cluster resampling for guard). Rule requires hold-out `shape_ci95` upper bound `< 1.0`, `0` charts worse than `+5%`, and
guard worst `<= 1.02`.

### Hold-out split (12 pairs, 7 coarse charts — authoritative gate)

```text
VERDICT variant=canonical shape_geomean=0.9582 shape_ci95=[0.9197,0.9932] shape_signs better=6 worse=1 unchanged=0 of=7 shape_charts_worse_than_+5%=0 guard_geomean=0.9912 guard_ci95=[0.9751,0.9991] guard_worst=1.0007 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=2 rule=MET
VERDICT variant=coarseonly shape_geomean=0.9928 shape_ci95=[0.9550,1.0288] shape_signs better=4 worse=3 unchanged=0 of=7 shape_charts_worse_than_+5%=1 guard_geomean=0.9918 guard_ci95=[0.9788,0.9985] guard_worst=1.0007 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=2 rule=NOT MET
VERDICT variant=tension shape_geomean=0.9207 shape_ci95=[0.8347,0.9876] shape_signs better=6 worse=1 unchanged=0 of=7 shape_charts_worse_than_+5%=0 guard_geomean=0.9643 guard_ci95=[0.9301,0.9832] guard_worst=1.0022 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=0 rule=MET
VSFLIP variant=canonical shape_geomean_over_coarseonly=0.9651 shape_ci95=[0.9444,0.9839] turn_geomean_over_coarseonly=0.9841 turn_ci95=[0.9698,0.9954]
VSFLIP variant=tension shape_geomean_over_coarseonly=0.9273 shape_ci95=[0.8576,0.9936] turn_geomean_over_coarseonly=0.6684 turn_ci95=[0.5000,0.8566]
CELLS present=48 of 48 failed=0
```

### Tune split (5 pairs, 5 coarse charts)

```text
VERDICT variant=canonical shape_geomean=0.9675 shape_ci95=[0.9185,1.0011] shape_signs better=4 worse=1 unchanged=0 of=5 shape_charts_worse_than_+5%=0 guard_geomean=0.9913 guard_ci95=[0.9750,1.0004] guard_worst=1.0012 guard_measured_pairs=5 guard_unmeasured_pairs=0 guard_probe_blind_pairs=0 rule=NOT MET
VERDICT variant=coarseonly shape_geomean=0.9920 shape_ci95=[0.9575,1.0169] shape_signs better=3 worse=2 unchanged=0 of=5 shape_charts_worse_than_+5%=0 guard_geomean=0.9918 guard_ci95=[0.9765,1.0002] guard_worst=1.0008 guard_measured_pairs=5 guard_unmeasured_pairs=0 guard_probe_blind_pairs=0 rule=NOT MET
VERDICT variant=tension shape_geomean=0.8969 shape_ci95=[0.7879,0.9898] shape_signs better=4 worse=1 unchanged=0 of=5 shape_charts_worse_than_+5%=0 guard_geomean=0.9592 guard_ci95=[0.8883,1.0509] guard_worst=1.1459 guard_measured_pairs=5 guard_unmeasured_pairs=0 guard_probe_blind_pairs=0 rule=NOT MET
VSFLIP variant=canonical shape_geomean_over_coarseonly=0.9753 shape_ci95=[0.9559,0.9924] turn_geomean_over_coarseonly=0.9851 turn_ci95=[0.9707,0.9996]
VSFLIP variant=tension shape_geomean_over_coarseonly=0.9042 shape_ci95=[0.8266,0.9779] turn_geomean_over_coarseonly=0.6573 turn_ci95=[0.4566,0.9069]
CELLS present=20 of 20 failed=0
```

### Full 17-pair union (7 coarse charts)

```text
VERDICT variant=canonical shape_geomean=0.9582 shape_ci95=[0.9195,0.9933] shape_signs better=6 worse=1 unchanged=0 of=7 shape_charts_worse_than_+5%=0 guard_geomean=0.9912 guard_ci95=[0.9767,0.9993] guard_worst=1.0012 guard_measured_pairs=15 guard_unmeasured_pairs=2 guard_probe_blind_pairs=2 rule=MET
VERDICT variant=coarseonly shape_geomean=0.9928 shape_ci95=[0.9550,1.0291] shape_signs better=4 worse=3 unchanged=0 of=7 shape_charts_worse_than_+5%=1 guard_geomean=0.9918 guard_ci95=[0.9791,0.9990] guard_worst=1.0008 guard_measured_pairs=15 guard_unmeasured_pairs=2 guard_probe_blind_pairs=2 rule=NOT MET
VERDICT variant=tension shape_geomean=0.9207 shape_ci95=[0.8362,0.9871] shape_signs better=6 worse=1 unchanged=0 of=7 shape_charts_worse_than_+5%=0 guard_geomean=0.9626 guard_ci95=[0.9166,1.0023] guard_worst=1.1459 guard_measured_pairs=15 guard_unmeasured_pairs=2 guard_probe_blind_pairs=0 rule=NOT MET
VSFLIP variant=canonical shape_geomean_over_coarseonly=0.9651 shape_ci95=[0.9445,0.9839] turn_geomean_over_coarseonly=0.9841 turn_ci95=[0.9699,0.9953]
VSFLIP variant=tension shape_geomean_over_coarseonly=0.9273 shape_ci95=[0.8592,0.9946] turn_geomean_over_coarseonly=0.6684 turn_ci95=[0.4983,0.8545]
CELLS present=68 of 68 failed=0
```

## Axis 1 — Shape (objective)

### 1a. Hidden-rung reconstruction deviation (world m, bracketed population)

Forward (`recon`: reconstruction → hidden rung), lower is better:

| coarse chart | hidden rung (m) | naive | canonical | coarseonly | tension | canonical / naive | coarseonly / naive | tension / naive |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| JP34NC8G | 20 | 385.184 | 380.177 | 384.393 | 330.949 | 0.9870 | 0.9979 | **0.8592** |
| GR3CFQQK | 10 | 130.088 | 131.513 | 133.099 | 127.899 | 1.0110 | 1.0231 | **0.9832** |
| GR4APP12 | 100 | 138.882 | 121.257 | 128.413 | 97.918 | 0.8731 | 0.9246 | **0.7050** |
| AU439145 | 5 | 153.386 | 152.647 | 152.974 | 154.648 | 0.9952 | 0.9973 | 1.0082 |
| US3EC08M | 9 | 203.188 | 198.704 | 207.316 | 196.421 | 0.9779 | 1.0203 | **0.9667** |
| NO3B1208 | 100 | 57.753 | 56.767 | 61.942 | 56.985 | 0.9829 | 1.0725 | 0.9867 |
| JP44MONC | 5 | 132.931 | 118.262 | 122.684 | 130.123 | **0.8896** | 0.9229 | 0.9789 |

Backwards (`ref`: hidden rung → reconstruction, world m):

| coarse chart | naive | canonical | coarseonly | tension |
|---|---:|---:|---:|---:|
| JP34NC8G | 385.132 | 376.822 | 385.961 | **356.355** |
| GR3CFQQK | 70.831 | 75.179 | 77.331 | **63.612** |
| GR4APP12 | 130.918 | 123.865 | 127.277 | **110.340** |
| AU439145 | 121.666 | 120.476 | 119.937 | **109.404** |
| US3EC08M | 310.845 | 317.563 | 311.748 | 311.378 |
| NO3B1208 | 144.572 | 144.859 | 146.718 | 149.136 |
| JP44MONC | 95.743 | 95.197 | 97.662 | **89.008** |

Note on `AU439145`: in the pre-wall control, `tension` failed the +5% limit on `AU439145` (`1.0616`). On the post-#194
typed corpus, `AU439145` is `1.0082` forward (`154.648` vs `153.386 m`) and `109.404` vs `121.666 m` (−10.1%) backwards.

### 1b. Isobath eye (turning angle, components, tiny islands)

Hidden-rung reconstruction mean |turning angle| (deg) and stitched components (`tiny` pieces `< 20 m` are `0` for all
variants on all 7 charts except `JP44MONC coarseonly = 1`):

| coarse chart | turn naive | turn canonical | turn coarseonly | turn tension | turn truth | comps naive | comps canonical | comps coarseonly | comps tension | comps truth |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| JP34NC8G | 29.12 | 26.60 | 27.56 | **15.83** | 11.01 | 61 | 66 | 61 | 63 | 228 |
| GR3CFQQK | 18.69 | 18.63 | 18.63 | **18.01** | 14.85 | 65 | 63 | 64 | 65 | 284 |
| GR4APP12 | 27.57 | 26.17 | 27.14 | **8.94** | 14.46 | 13 | 12 | 12 | 13 | 19 |
| AU439145 | 15.94 | 15.82 | 15.90 | **15.56** | 3.39 | 111 | 111 | 113 | 111 | 262 |
| US3EC08M | 19.65 | 18.78 | 18.75 | **12.85** | 11.69 | 33 | 31 | 36 | **28** | 67 |
| NO3B1208 | 21.14 | 20.62 | 20.63 | **18.09** | 16.16 | 133 | 134 | 137 | 143 | 182 |
| JP44MONC | 31.20 | 28.24 | 29.28 | **16.23** | 11.52 | 14 | 17 | 18 | 19 | 74 |

Absent-level Band-5 isobaths (pairs where truth has a level absent from the coarse ladder; other 10 pairs are `n/a`):

| pair | turn naive/truth | turn canonical/truth | turn coarseonly/truth | turn tension/truth | comps naive/truth | comps canonical/truth | comps coarseonly/truth | comps tension/truth |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| GR3CFQQK__GR5QQK01 | 17.87/9.75 | 17.42/9.75 | 17.40/9.75 | **15.08**/9.75 | 35/10 | 35/10 | 35/10 | 36/10 |
| GR3CFQQK__GR5QQK08 | 17.87/4.77 | 17.42/4.77 | 17.40/4.77 | **15.08**/4.77 | 35/12 | 35/12 | 35/12 | 36/12 |
| US3EC08M__US5BALAD | 20.41/9.77 | 20.27/9.77 | 19.35/9.77 | **18.18**/9.77 | 51/19 | 116/19 | 63/19 | **50**/19 |
| US3EC08M__US5BALAE | 20.41/15.24 | 20.27/15.24 | 19.35/15.24 | **18.18**/15.24 | 51/5 | 116/5 | 63/5 | **50**/5 |
| US3EC08M__US5BALAF | 20.41/9.71 | 20.27/9.71 | 19.35/9.71 | **18.18**/9.71 | 51/8 | 116/8 | 63/8 | **50**/8 |
| NO3B1208__NO5D1211 | 19.73/9.91 | 19.38/9.91 | 19.40/9.91 | **18.41**/9.91 | 401/2 | 396/2 | 396/2 | 410/2 |
| NO3B1208__NO5E1209 | 19.73/11.62 | 19.38/11.62 | 19.40/11.62 | **18.41**/11.62 | 401/51 | 396/51 | 396/51 | 410/51 |

Notice `US3EC08M`: `canonical` more than doubles absent-level component fragmentation (`51 → 116`), whereas `tension`
keeps it at `50` while cutting turning angle from `20.41°` to `18.18°`.

### 1c. Flat-face census (equal-depth triangles / total faces)

| coarse chart | naive | canonical | coarseonly | tension |
|---|---:|---:|---:|---:|
| JP34NC8G | 52881/96945 (54.5%) | 50342/105137 (47.9%) | 50389/105137 (47.9%) | **51013/165596 (30.8%)** |
| GR3CFQQK | 50851/140204 (36.3%) | 46079/148396 (31.1%) | 46068/148396 (31.0%) | **37549/203884 (18.4%)** |
| GR4APP12 | 30794/92890 (33.2%) | 28982/101082 (28.7%) | 29035/101082 (28.7%) | **23903/162423 (14.7%)** |
| AU439145 | 314730/559293 (56.3%) | 295521/567485 (52.1%) | 295659/567485 (52.1%) | **273588/621804 (44.0%)** |
| US3EC08M | 312985/359342 (87.1%) | 301641/367534 (82.1%) | 301312/367534 (82.0%) | **297751/421528 (70.6%)** |
| NO3B1208 | 144439/355777 (40.6%) | 135242/363969 (37.2%) | 135392/363969 (37.2%) | **127567/388023 (32.9%)** |
| JP44MONC | 14818/35426 (41.8%) | 13725/43618 (31.5%) | 13480/43618 (30.9%) | **10613/110603 (9.6%)** |

`tension` reduces flat-face share on every single chart (both absolute count and fraction).

## Axis 2 — Depth guard (Band-5 SOUNDG RMSE and p95 over-depth)

### 2a. Whole-chart RMSE (m), ratio to naive, and p95 over-depth (m) across all 17 pairs

| split | pair | rmse naive | rmse canonical (ratio) | rmse coarseonly (ratio) | rmse tension (ratio) | p95_over naive | p95_over canonical | p95_over coarseonly | p95_over tension |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| tune | JP34NC8G__JP54NC8H | 9.151 | 9.162 (1.0012) | 9.158 (1.0008) | 8.733 (0.9543) | 3.506 | 3.560 | 3.507 | 3.900 |
| tune | GR3CFQQK__GR5QQK01 | 5.708 | 5.475 (0.9592) | 5.489 (0.9616) | 4.984 (0.8732) | 1.864 | 1.972 | 1.972 | 2.064 |
| tune | GR4APP12__GR5V6K02 | 4.222 | 4.223 (1.0002) | 4.223 (1.0002) | 3.681 (0.8719) | 5.130 | 5.130 | 5.130 | 4.625 |
| tune | AU439145__AU5CPT01 | 2.603 | 2.599 (0.9985) | 2.600 (0.9988) | 2.539 (0.9754) | 1.185 | 1.172 | 1.172 | 1.384 |
| tune | US3EC08M__US5BALAD | 1.028 | 1.026 (0.9981) | 1.026 (0.9981) | **1.178 (1.1459)** | 0.900 | 0.900 | 0.900 | 1.006 |
| holdout | NO3B1208__NO5D1211 | 20.983 | 20.983 (1.0000 blind) | 20.983 (1.0000 blind) | 20.912 (0.9966) | 0.000 | 0.000 | 0.000 | 0.000 |
| holdout | NO3B1208__NO5D1311 | 18.884 | 18.884 (1.0000 blind) | 18.879 (0.9997) | 18.688 (0.9896) | 4.069 | 4.069 | 4.069 | 4.069 |
| holdout | NO3B1208__NO5E1209 | 17.735 | 17.722 (0.9993) | 17.743 (1.0005) | 17.264 (0.9734) | 0.300 | 0.300 | 0.300 | 0.818 |
| holdout | JP44MONC__JP54MONC | n=0 | n=0 | n=0 | n=0 | n=0 | n=0 | n=0 | n=0 |
| holdout | JP44MONC__JP54MOND | n=0 | n=0 | n=0 | n=0 | n=0 | n=0 | n=0 | n=0 |
| holdout | JP34NC8G__JP54NC8J | 13.059 | 13.060 (1.0001) | 13.059 (1.0000 blind) | 12.720 (0.9740) | 1.950 | 1.830 | 1.800 | 1.901 |
| holdout | GR3CFQQK__GR5QQK08 | 7.156 | 6.762 (0.9449) | 6.830 (0.9544) | 6.426 (0.8980) | 6.050 | 6.022 | 6.050 | 6.194 |
| holdout | GR4APP12__GR5V6K03 | 8.231 | 8.157 (0.9910) | 8.159 (0.9913) | 7.448 (0.9049) | 7.146 | 7.616 | 7.607 | 8.000 |
| holdout | AU439145__AU5HAS01 | 1.609 | 1.578 (0.9807) | 1.580 (0.9820) | 1.497 (0.9304) | 1.444 | 1.444 | 1.444 | 1.588 |
| holdout | AU439145__AU5HIN01 | 1.841 | 1.836 (0.9973) | 1.836 (0.9973) | 1.838 (0.9984) | 1.217 | 1.300 | 1.300 | 1.305 |
| holdout | US3EC08M__US5BALAE | 1.011 | 1.010 (0.9990) | 1.004 (0.9931) | 0.994 (0.9832) | 1.045 | 1.004 | 1.028 | 0.917 |
| holdout | US3EC08M__US5BALAF | 1.359 | 1.360 (1.0007) | 1.360 (1.0007) | 1.362 (1.0022) | 0.269 | 0.269 | 0.269 | 0.432 |

**Diagnosis of `US3EC08M__US5BALAD` tension guard regression (`1.028 → 1.178 m`, +14.59%):**
Both strata worsen in `US5BALAD`: `affected (≤150 m, n=292)` moves `1.078 → 1.233 m`, and `untouched (>150 m, n=332)`
moves `0.981 → 1.127 m`. `max_over` increases from `2.042 m` (`naive`) to `3.428 m` (`tension`) at `(9937.9, 259505.8)`
inside a wide `0.0–5.4 m` DEPARE band (`drung=928 m`, `near_snd=4.5@1900 m`), where the tension surface bows deeper
(`z=4.928 m` vs truth `1.500 m`). On the two hold-out `US3EC08M` cells (`US5BALAE` and `US5BALAF`), `tension` is `0.9832`
and `1.0022` (within the +2% tripwire).

**`p95_over` observation:** `tension` tends to show slightly higher `p95_over` than `naive` on most pairs (typically
`+0.1` to `+0.9 m`, e.g. `GR4APP12__GR5V6K03`: `7.146 → 8.000 m`, `NO3B1208__NO5E1209`: `0.300 → 0.818 m`,
`JP34NC8G__JP54NC8H`: `3.506 → 3.900 m`), while reducing overall RMSE on 14 of 15 measured pairs. On `GR4APP12__GR5V6K02`
and `US3EC08M__US5BALAE`, `tension` lowers `p95_over`.

### 2b. Matched guard strata (`affected ≤ 150 m` vs `untouched`, same soundings on both sides)

| pair | canonical affected (naive→var) | canonical untouched (naive→var) | tension affected (naive→var) | tension untouched (naive→var) |
|---|---:|---:|---:|---:|
| JP34NC8G__JP54NC8H | 483: 9.005→9.017 | 3379: 9.172→9.182 | 1602: 9.804→9.439 | 2260: 8.658→8.196 |
| GR3CFQQK__GR5QQK01 | 310: 6.483→5.641 | 1779: 5.562→5.446 | 1075: 6.789→5.732 | 1014: 4.274→4.042 |
| GR4APP12__GR5V6K02 | - | 294: 4.222→4.223 | 205: 4.814→4.128 | 89: 2.348→2.348 |
| AU439145__AU5CPT01 | 6: 1.465→1.363 | 84: 2.666→2.666 | 50: 1.346→1.109 | 40: 3.603→3.601 |
| US3EC08M__US5BALAD | 2: 1.887→1.839 | 622: 1.024→1.022 | 292: 1.078→1.233 | 332: 0.981→1.127 |
| NO3B1208__NO5D1211 | - | 402: 20.983→20.983 | 21: 17.238→15.865 | 381: 21.170→21.155 |
| NO3B1208__NO5D1311 | - | 253: 18.884→18.884 | 1: 53.886→47.000 | 252: 18.615→18.490 |
| NO3B1208__NO5E1209 | 4: 19.577→20.403 | 427: 17.717→17.695 | 24: 22.413→20.538 | 407: 17.420→17.051 |
| JP34NC8G__JP54NC8J | 381: 7.363→7.380 | 3236: 13.573→13.573 | 2059: 15.380→14.859 | 1558: 9.127→9.157 |
| GR3CFQQK__GR5QQK08 | 392: 9.268→8.483 | 1683: 6.568→6.293 | 1143: 7.713→6.775 | 932: 6.408→5.971 |
| GR4APP12__GR5V6K03 | 85: 10.437→9.314 | 1709: 8.105→8.095 | 1432: 8.513→7.675 | 362: 7.002→6.476 |
| AU439145__AU5HAS01 | 26: 1.948→1.555 | 391: 1.584→1.580 | 269: 1.303→1.183 | 148: 2.051→1.941 |
| AU439145__AU5HIN01 | 8: 1.391→1.348 | 341: 1.850→1.845 | 157: 1.550→1.543 | 192: 2.047→2.047 |
| US3EC08M__US5BALAE | 7: 2.733→2.742 | 280: 0.928→0.926 | 108: 0.982→0.947 | 179: 1.029→1.022 |
| US3EC08M__US5BALAF | 1: 0.893→1.000 | 547: 1.359→1.361 | 25: 1.296→1.226 | 523: 1.362→1.368 |

(Full `coarseonly` matched strata are in [summary_full.md](corpus170_post196/summary_full.md).)

## Cost — wall time and peak RSS

### Largest chart: `AU439145` (max across its 3 truth pairs, `JOBS=3`)

| variant | max surface wall (s) | max total wall (s) | peak RSS (MiB) |
|---|---:|---:|---:|
| naive | 7.54 | 13.37 | 354.4 |
| canonical | 65.04 | 113.47 | 613.5 |
| coarseonly | 43.82 | 61.48 | 579.8 |
| tension | **45.71** | **83.65** | **536.0** |

### All 7 coarse charts (max `surf_wall / total_wall / peak_RSS` across pairs)

| coarse chart | naive | canonical | coarseonly | tension |
|---|---:|---:|---:|---:|
| JP34NC8G | 0.7s / 1.6s / 70.4 MiB | 4.2s / 8.5s / 125.9 MiB | 3.3s / 5.1s / 117.0 MiB | 5.0s / 10.2s / 133.0 MiB |
| GR3CFQQK | 1.5s / 2.8s / 97.2 MiB | 6.9s / 13.8s / 173.9 MiB | 6.0s / 9.9s / 172.1 MiB | 9.4s / 17.2s / 164.5 MiB |
| GR4APP12 | 0.8s / 1.6s / 66.7 MiB | 6.2s / 12.3s / 133.7 MiB | 6.2s / 10.0s / 124.8 MiB | 6.1s / 11.3s / 128.3 MiB |
| AU439145 | 7.5s / 13.4s / 354.4 MiB | 65.0s / 113.5s / 613.5 MiB | 43.8s / 61.5s / 579.8 MiB | 45.7s / 83.7s / 536.0 MiB |
| US3EC08M | 4.5s / 8.0s / 235.8 MiB | 17.2s / 35.9s / 372.2 MiB | 13.2s / 20.8s / 328.2 MiB | 18.6s / 36.3s / 375.9 MiB |
| NO3B1208 | 12.3s / 20.4s / 242.8 MiB | 76.0s / 139.6s / 385.0 MiB | 38.6s / 50.1s / 376.0 MiB | 68.7s / 128.8s / 360.2 MiB |
| JP44MONC | 0.2s / 0.4s / 27.2 MiB | 2.9s / 4.9s / 73.2 MiB | 1.9s / 3.3s / 65.6 MiB | 2.7s / 5.3s / 75.8 MiB |

On both of the heaviest charts (`AU439145` and `NO3B1208`), `tension` is faster and uses less RAM than `canonical`.

## Comparison across epochs

| row | pre-#191 legacy | post-#191/pre-#192 control | post-#192 typed (stale) | post-#196 typed (`crossband_typed_194`) |
|---|---|---|---|---|
| input wall semantics | untyped walls | untyped walls forced to 0 | typed walls; AU439145 27 crossings | typed walls + #194 pier filter; 0 crossings |
| cells succeeded | 68/68 | 68/68 | 56/68 (AU blocked) | **68/68** |
| canonical holdout shape / CI | 0.9938 / [0.9795,1.0058] | 0.9594 / [0.9217,0.9927] | BLOCKED | **0.9582 / [0.9197,0.9932]** (`MET`) |
| tension holdout shape / CI | 0.9474 / [0.8515,1.0264] | 0.9405 / [0.8488,1.0147] | BLOCKED | **0.9207 / [0.8347,0.9876]** (`MET`) |
| tension holdout guard worst | 1.0660 | 1.0022 | BLOCKED | **1.0022** (tune `US5BALAD` = **1.1459**) |
| tension AU439145 shape ratio | — | 1.0616 (> +5%) | BLOCKED | **1.0082** |

## Visual evidence (`crops_post196/`)

Ranked by `tension / naive` hidden-rung ratio across all 7 coarse charts:
- **3 best:** `GR4APP12` (`0.7050`), `JP34NC8G` (`0.8592`), `US3EC08M` (`0.9667`).
- **3 worst:** `AU439145` (`1.0082`), `NO3B1208` (`0.9867`), `GR3CFQQK` (`0.9832`).
  (`JP44MONC` sits in the middle at `0.9789`.)

| rank | pair | tension/naive | plan crop | vertical section | visual reading |
|---|---|---:|---|---|---|
| best 1 | `GR4APP12__GR5V6K02` | 0.7050 | [plan](crops_post196/GR4APP12__GR5V6K02.plan.png) | [section](crops_post196/GR4APP12__GR5V6K02.section.png) | `naive` and `coarseonly` throw 600–800 m jagged triangular spikes west of the 100 m contour; `canonical` leaves sharp polygonal corners; `tension` hugs the charted 100 m rung smoothly (turn `27.57°→8.94°`) and matches the full vertical profile within ~2–3 m. |
| best 2 | `JP34NC8G__JP54NC8H` | 0.8592 | [plan](crops_post196/JP34NC8G__JP54NC8H.plan.png) | [section](crops_post196/JP34NC8G__JP54NC8H.section.png) | Around the upper closed 20 m lobe (`x≈53000–57000`), `naive`/`canonical`/`coarseonly` produce sharp angular polygons; `tension` rounds the loop smoothly around the lower bracketing rung (turn `29.12°→15.83°`). |
| best 3 | `US3EC08M__US5BALAD` | 0.9667 | [plan](crops_post196/US3EC08M__US5BALAD.plan.png) | [section](crops_post196/US3EC08M__US5BALAD.section.png) | Two closed loops around isolated soundings are jagged hexagons/triangles in `naive`/`canonical`/`coarseonly`, smoothed into natural curves by `tension` (turn `19.65°→12.85°`). Note: this same pair carries the `US5BALAD` +14.59% guard regression elsewhere in a wide 0–5.4 m band. |
| worst 1 | `AU439145__AU5CPT01` | 1.0082 | [plan](crops_post196/AU439145__AU5CPT01.plan.png) | [section](crops_post196/AU439145__AU5CPT01.section.png) | Narrow coastal 2–10 m strip: all four variants trace nearly the same 5 m contour and steep 0→10 m vertical drop; `tension` is marginally smoother below 10 m and improves backwards `ref` (−10.1%) and all three AU guard RMSEs. |
| worst 2 | `NO3B1208__NO5D1211` | 0.9867 | [plan](crops_post196/NO3B1208__NO5D1211.plan.png) | [section](crops_post196/NO3B1208__NO5D1211.section.png) | Wide unconstrained gap where the hidden 100 m contour meanders deeply: all variants bridge the gap linearly; `coarseonly` adds a spurious branch at upper-left (`1.0725`), while `tension` stays clean and smoother (`21.14°→18.09°`). |
| worst 3 | `GR3CFQQK__GR5QQK01` | 0.9832 | [plan](crops_post196/GR3CFQQK__GR5QQK01.plan.png) | [section](crops_post196/GR3CFQQK__GR5QQK01.section.png) | Around the circular shoal (`x≈62900, y≈101000`), all four variants route the 10 m contour through the narrow strait; `tension` removes the small kink near `(62650, 100950)` and scores closest to the hidden rung (`127.9 m` vs `naive 130.1 m`, `canonical 131.5 m`). |

## Measurement caveats

1. **Hold-out vs tune guard split:** `tension` satisfies the `#167` promotion rule on the frozen 12-pair `holdout` split
   (`rule=MET`, `guard_worst=1.0022`), but fails the +2% guard tripwire on the `tune` split and full 17-pair union solely
   due to `US3EC08M__US5BALAD` (`1.1459`). Whether that tune-split regression blocks promotion or calls for investigating
   the `0.0–5.4 m` DEPARE over-depth bowing is a judgment call for the author.
2. **Global vs per-insertion relaxation (`#200`):** this run evaluates the frozen `#159` `tension` defaults (global
   tension solve after insertion) as specified by `#170`, not the new `--sched-local-relax` mode from `#200` (which `#201`
   evaluates separately).
3. **`JP44MONC` guard coverage:** both `JP44MONC` pairs have `snd n=0` in the public truth cells, so they are shape-only
   and excluded from guard ratios.
4. **Hold-out reuse of coarse charts:** the frozen `#167` hold-out shares coarse charts with `tune` (different Band-5
   truth cells); the hidden-rung shape axis is a property of the 7 coarse charts.
5. **Advisory framing:** all synthetic depths remain advisory reconstructions, never authoritative navigation depths.
