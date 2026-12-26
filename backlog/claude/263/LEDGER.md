# 263 — ledger

## 2026-12-25 — shore of LNDARE without COALNE or SLCONS (`max(0, DRVAL1)` foot depth)

### 1. Root cause and rule

- `tools/enc_to_chart.py` emits `WALL QUAY` only for `SLCONS` with `CATSLC ∈ {4, 5, 6}` (excluding linear `CATSLC=4` via `is_open_pier_line`, #194). Almost all bare `LNDARE ∩ (DEPARE ∪ DRGARE)` shore is dropped `SLCONS` (mostly `CATSLC=NA`, `1`, `8`, `9`, `10`, `12`, `13`, plus linear `CATSLC=4` along `LNDARE`).
- Under **IHO S-57 Appendix B.1 Annex A (UOC Ed. 4.3.0), Group 1 ("Skin of the Earth") and §4.5 (`COALNE`/`SLCONS`)**, an open pile pier over water lies over `DEPARE`/`DRGARE`, not on a `LNDARE` boundary (`AU439145`: all `5 947 m` of linear `CATSLC=4` lie off `LNDARE`/`DEPARE`).
- `US5HPWCM.000` is absent from `data/` and `data-local/`; only `data/demo259/cand/US5HPWCM.chart` exists (`bare = 3 906 m`, 442 segments).
- Implemented in `src/cdt_input.cpp` (`addMissingLandShore`, merged with `origin/master` `fb59bcdb` at `fa437fe1`): exact integer edge matching against `chart.land ∩ chart.depare \ chart.walls`. Each new edge gets foot depth `max(0, DRVAL1)` of the adjacent `DEPARE`/`DRGARE` (shallowest across shared areas; shallower sounding wins; `DRVAL1 <= 0` or non-finite → `0 m`). Existing `WALL QUAY` edges are untouched (noted in `backlog/new/264_foot_of_a_quay.md`). Charts without `LAND` are unchanged.

### 2. Closed-face area with centroid in water (14 charts, CDT identical for 0 m and DRVAL1)

| Chart | base ha (faces) | after ha (faces) | dup v | added v |
|---|---:|---:|---:|---:|
| JP34NC8G | 6310.06 (310) | 74.98 (9) | 0 | 4250 |
| US3EC08M | 410782.21 (221) | 398646.73 (52) | 0 | 2659 |
| JP44MONC | 1792.22 (152) | 45.39 (12) | 0 | 1478 |
| GR5QQK08 | 93.34 (1529) | 31.08 (26) | 0 | 2057 |
| JP54NC8H | 6154.84 (845) | 6083.48 (220) | 0 | 2059 |
| GR3CFQQK | 340.77 (150) | 8.66 (2) | 0 | 600 |
| JP54NC8J | 7204.39 (874) | 7236.48 (203) | 0 | 1920 |
| RU5NTL01 | 66.51 (223) | 0.00 (0) | 0 | 1157 |
| JP54MONC | 215.59 (223) | 706.67 (20) | 0 | 473 |
| US5BALAF | 56.74 (110) | 0.00 (0) | 0 | 581 |
| AU439145 | 63.48 (150) | 0.00 (0) | 0 | 330 |
| AU5HAS01 | 29.89 (124) | 0.00 (0) | 0 | 469 |
| NO3B1208 | 5283.27 (15) | 5283.27 (15) | 0 | 0 |
| US5HPWCM | 38.82 (56) | 0.00 (0) | 0 | 406 |

0 constraint crossings and 0 duplicate vertices on all 14 charts. `dangling_interior_ends=0` and `isobath_on_land=0` on `US5HPWCM` (`8815` segs), `JP44MONC` (`40159`), `RU5NTL01` (`17481`), `JP34NC8G` (`398384`).

### 3. Depth changes and dangerous side (P1 `foot(DRVAL1) − master`, water centroids of changed faces)

| Chart | changed | mean \|Δ\| m | max \|Δ\| m | deeper >1 m | worst deeper m | worst deeper (x, y) |
|---|---:|---:|---:|---:|---:|---|
| JP34NC8G | 5537 | 2.631 | 19.709 | 285 | 16.88 | (48648, 22054) |
| US3EC08M | 3376 | 0.646 | 4.986 | 0 | 0.43 | (5340, 265292) |
| JP44MONC | 2104 | 0.979 | 4.968 | 7 | 3.33 | (1998, 23060) |
| GR5QQK08 | 8253 | 1.009 | 11.202 | 69 | 10.62 | (5564, 4392) |
| JP54NC8H | 4612 | 0.641 | 9.398 | 256 | 7.13 | (21238, 12290) |
| GR3CFQQK | 1181 | 2.851 | 10.000 | 62 | 9.16 | (51933, 49024) |
| JP54NC8J | 4733 | 0.732 | 10.002 | 124 | 10.00 | (12120, 10105) |
| RU5NTL01 | 2278 | 1.230 | 9.225 | 219 | 9.22 | (600, 1949) |
| JP54MONC | 969 | 0.241 | 3.690 | 6 | 2.00 | (1718, 2084) |
| US5BALAF | 920 | 0.278 | 1.808 | 0 | 0.32 | (4608, 4991) |
| AU439145 | 912 | 0.423 | 4.840 | 53 | 4.40 | (19943, 76547) |
| AU5HAS01 | 829 | 0.588 | 7.672 | 46 | 7.67 | (2771, 5164) |
| NO3B1208 | 0 | 0.000 | 0.000 | 0 | 0.00 | — |
| US5HPWCM | 626 | 0.130 | 1.667 | 18 | 1.67 | (3588, 4557) |

Relative to the earlier `0 m` variant, `mean |Δ|` and `max |Δ|` drop across nearly all charts; `deeper > 1 m` rises where `master` drew a fake `0 m` (or quay-top) slope into water and `DRVAL1` starts the face at the guaranteed minimum depth.

### 4. Hold-out gate #161 vs `origin/master` (`fb59bcdb`, 12 pairs)

- Earlier `0 m` variant vs `3f8aacf2`: `GR3CFQQK__GR5QQK08` `6.466 → 6.625` (`1.0246`), `AU439145__AU5HAS01` `1.400 → 1.433` (`1.0236`) — both exceeded the `+2%` guard tripwire (`NOT MET`).
- With `max(0, DRVAL1)` vs `fb59bcdb`:
  - [against_naive.md](holdout/against_naive.md): `shape_geomean=0.9131 CI=[0.8452,0.9754]`, `guard_geomean=0.9682`, `guard_worst=0.9962`, **`rule=MET`** (36/36).
  - [against_product.md](holdout/against_product.md): `shape_geomean=1.0029 CI=[0.9952,1.0100]` (`better=3 worse=3 unchanged=1`), `guard_geomean=1.0001 CI=[0.9964,1.0039]`, **`guard_worst=1.0150`** (no cell above `+2%`), `GR3CFQQK__GR5QQK08` `6.466 → 6.444` (`0.9966`), `AU439145__AU5HAS01` `1.400 → 1.421` (`1.0150`). `rule=NOT MET` only on the strict `<1.0` shape CI upper bound against `master`.
- Two gate basins: `GR3CFQQK (52251.8, 50651.7)` (`truth=30`): `old=20.09`, `0m=4.26`, `foot=20.00`; `AU439145 (19947.6, 76424.4)` (`truth=12`): `old=4.72`, `0m=2.34`, `foot=3.05`.

### 5. Unit tests (`tests/cdt_input_test.cpp`)

- `cdt_input_adds_bare_land_depare_shore_at_zero_m`
- `cdt_input_bare_shore_uses_shallower_foot_or_sounding`
- `cdt_input_two_depare_sharing_whole_edge_takes_shallower` (kills `collectDepareFoot` `min→max` mutation)
- `cdt_input_counts_partial_overlap_and_skips_wall_overlap`
- `cdt_input_does_not_duplicate_existing_wall_on_land_depare_edge`
- `cdt_input_without_land_adds_no_shore_constraints`

### 6. After review (merged with `origin/master` `b16d36e1`)

- **Mixed `DEPARE`/`DRGARE`:** kept for consistency with `densify.cpp`, `landform_objects.cpp`, `depare_contour.cpp`, `embayment.cpp`, `route.cpp`; filed `#286` (`backlog/new/286_drgare_type_and_quasou.md`).
- **Partial overlaps:** exact `__int128` collinear overlap counter added (`partialShoreOverlaps`, printed as `partial-shore` in `densify` summary); partial overlaps with `WALL` never emit duplicate constraints.
- **Shared isobath endpoints (script count, 14 charts):** `+665` newly replaced (`US5HPWCM +4`, `RU5NTL01 +37`, `JP34NC8G +17`, max drop `10.0 m`: `10→0`, `20→10`), shallower only (#209).
- **Corpus invariants (29/29 charts: `data/enc/crossband/*.chart` + `US5HPWCM.chart`):** all `partial-shore 0`, `failed-solves 0`, `dangling_interior_ends=0`, `isobath_on_land=0`.
- **Hold-out gate `#161` vs `b16d36e1` (36/36, `failed=0`):**
  - [against_naive.md](holdout/against_naive.md): `shape=0.9085 CI=[0.8274,0.9783]`, `guard_geomean=0.9719`, `guard_worst=1.0127`, `rule=MET`.
  - [against_product.md](holdout/against_product.md): `shape=0.9947 CI=[0.9777,1.0064]` (`better=4 worse=2 unchanged=1`), `guard_geomean=1.0014`, `guard_worst=1.0189` (`GR3CFQQK__GR5QQK08` `1.0009`, `AU439145__AU5HAS01` `1.0189`), `rule=NOT MET`.

### 7. Hidden soundings (8-fold `SOUNDG`, `b16d36e1` vs branch, `crossband_bench --variant tension`)

Every 8th sounding left out per fold (no scored point stays in the chart). Near-shore subset = soundings within `150 m` of a new bare shore edge (`n >= 10`).

| Chart | n | old MAE | new MAE | Δ | 2·SE | deep old→new | near n | near old→new | near 2·SE | near deep old→new |
|---|---:|---:|---:|---:|---:|---|---:|---|---:|---|
| US5HPWCM | 159 | 0.795 | 0.795 | +0.000 | 0.001 | 2.40→2.40 | 4 | — | — | — |
| RU5NTL01 | 3001 | 1.248 | 1.194 | −0.054 | 0.017 | 4.40→4.14 | 831 | 1.829→1.632 | 0.059 | 4.40→3.87 |
| JP44MONC | 2495 | 0.636 | 0.630 | −0.007 | 0.008 | 5.89→5.61 | 98 | 0.983→0.925 | 0.155 | 4.82→3.26 |
| AU5HAS01 | 416 | 1.047 | 1.031 | −0.016 | 0.031 | 3.93→3.93 | 41 | 1.045→0.875 | 0.311 | 1.60→1.60 |
| US5BALAF | 545 | 0.317 | 0.338 | +0.021 | 0.015 | 1.20→1.20 | 183 | 0.351→0.410 | 0.044 | 1.14→1.10 |
