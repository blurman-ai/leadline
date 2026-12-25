# 263 — ledger

## 2026-12-25 — shore of LNDARE without COALNE or SLCONS

### 1. Root cause and S-57 standard rule

- `tools/enc_to_chart.py` writes `LAND` from `LNDARE` polygons, `WALL COASTLINE 0` from `COALNE`, and `WALL QUAY` only from `SLCONS` with `is_hard_wall_slcons_part` (`CATSLC` in `{4, 5, 6}`, excluding linear `CATSLC=4` via `is_open_pier_line`, #194).
- Almost all bare `LNDARE ∩ (DEPARE ∪ DRGARE)` shore is dropped `SLCONS` (`CATSLC` absent/`NA`, `1`, `8`, `9`, `10`, `12`, `13`, plus linear `CATSLC=4` along `LNDARE`).
- Under **IHO S-57 Appendix B.1 Annex A (UOC Ed. 4.3.0), Group 1 ("Skin of the Earth") and §4.5 (`COALNE`/`SLCONS`)**, `LNDARE` and `DEPARE`/`DRGARE` partition the chart without overlap; an open pile pier over water lies over `DEPARE`/`DRGARE`, not on a `LNDARE` boundary. Confirmed on `AU439145`: all `5 947 m` of linear `CATSLC=4` lie off `LNDARE`/`DEPARE` (`0 m` on the boundary).
- `US5HPWCM.000` is absent from `data/` and `data-local/`; only `data/demo259/cand/US5HPWCM.chart` exists (`bare = 3 906 m`, 442 segments).
- Implemented in `src/cdt_input.cpp` (`addMissingLandShore`) using exact integer edge matching against `chart.land ∩ chart.depare \ chart.walls`. Charts without `LAND` are unchanged. No corpus regeneration, no `enc_to_chart.py` change, no `DEPARE` depth values used.

### 2. Closed-face area with centroid in water (before vs after, `varA`)

| Chart | base ha (faces) | varA ha (faces) | dup v | added v |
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

CDT succeeded with 0 crossings and 0 duplicate vertices on all 14 charts. `dangling_interior_ends=0` and `isobath_on_land=0` on `US5HPWCM`, `JP44MONC`, `RU5NTL01`, `JP34NC8G`, `US3EC08M` for `base`, `varA`, and `varB`.

### 3. Depth changes and dangerous side (`varA − base`, water centroids of changed faces)

| Chart | changed | mean \|Δ\| m | max \|Δ\| m | deeper >1 m | worst deeper m | max-change (x, y) | >0.1 m & >200 m away |
|---|---:|---:|---:|---:|---:|---|---:|
| JP34NC8G | 5537 | 2.928 | 19.709 | 82 | 14.54 | (64078, 26107) | 334 |
| US3EC08M | 3376 | 0.646 | 4.986 | 0 | 0.43 | (14012, 221501) | 134 |
| JP44MONC | 2104 | 1.374 | 7.834 | 0 | 0.69 | (651, 23933) | 75 |
| GR5QQK08 | 8253 | 1.991 | 16.202 | 22 | 7.29 | (6307, 4281) | 2 |
| JP54NC8H | 4612 | 1.318 | 19.239 | 26 | 5.13 | (6058, 12869) | 14 |
| GR3CFQQK | 1181 | 3.818 | 17.597 | 10 | 2.50 | (33497, 52421) | 34 |
| JP54NC8J | 4733 | 1.837 | 25.194 | 12 | 9.34 | (7291, 9965) | 6 |
| RU5NTL01 | 2278 | 1.498 | 11.699 | 145 | 5.42 | (527, 2011) | 1 |
| JP54MONC | 969 | 0.411 | 5.177 | 3 | 1.28 | (845, 2451) | 0 |
| US5BALAF | 920 | 0.278 | 1.808 | 0 | 0.32 | (2188, 6483) | 2 |
| AU439145 | 912 | 1.038 | 14.445 | 0 | 0.84 | (19670, 69966) | 14 |
| AU5HAS01 | 829 | 1.261 | 10.272 | 4 | 1.03 | (2765, 3355) | 0 |
| NO3B1208 | 0 | 0.000 | 0.000 | 0 | 0.00 | — | 0 |
| US5HPWCM | 626 | 0.256 | 3.398 | 1 | 1.53 | (3806, 4719) | 0 |

### 4. Variant (a) vs (b)

- **(a)** (ordinary 0 m coastline): fixes all three `US5HPWCM` creek gaps `(6180,1590)`, `(6130,1150)`, `(6460,850)`, `US3EC08M (14012,221501)`, and `JP34NC8G (64078,26107)`. Creates fake stacked 0 m→10–12 m slopes next to steep port walls on `JP44MONC` and `RU5NTL01` (same open issue as #264).
- **(b)** (0 m constraint, faces touching the new edge closed like a quay): removes the port wall stack on `JP44MONC` and `RU5NTL01`, but leaves the three `US5HPWCM` creek gaps and `US3EC08M`/`JP34NC8G` broken.

### 5. Hold-out gate #161 (`corpus/holdout.txt`, 12 pairs, `varA`)

- [against_naive.md](holdout/against_naive.md): `shape_geomean=0.9117 CI=[0.8433,0.9748]`, `guard_worst=0.9962`, `rule=MET` (36/36 cells).
- [against_product.md](holdout/against_product.md): `shape_geomean=1.0001 CI=[0.9857,1.0109]`, `guard_geomean=1.0037`, `guard_worst=1.0246` (`GR3CFQQK__GR5QQK08`: 6.466→6.625 m, `untouched n=858`: 6.182→6.571; `AU439145__AU5HAS01`: 1.400→1.433 m, `1.0236`), **`rule=NOT MET`** (2 cells exceed the +2% guard tripwire).
- Kept on branch `t/263-shore-without-line`, not promoted/merged until #264 solves the quay-foot slope (or bare `SLCONS` walls receive two depths/proper foot depth).

### 6. Unit tests

Added in `tests/cdt_input_test.cpp`:
- `cdt_input_adds_bare_land_depare_shore_at_zero_m`
- `cdt_input_does_not_duplicate_existing_wall_on_land_depare_edge`
- `cdt_input_without_land_adds_no_shore_constraints`
