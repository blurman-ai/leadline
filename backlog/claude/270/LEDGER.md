# 270 — ledger

## 2026-12-25 — Deep water inside a closed isobath with no sounding

### Literature and standards (read directly from primary PDFs outside repo)

- **IHO S-4 Ed. 4.9.0 (2021)**: B-410(b) requires least depth over shoals/banks and shows maximum depth "where possible"; B-411.3 notes small closed shoal/deep contours need not be labelled if enclosed soundings prevent ambiguity; B-411.5 mandates shoal-biased contour smoothing.
- **IHO S-57 App. B.1 Annex A (UOC) Ed. 4.3.0 (2022)**: §5.4.3 items 5–6 define a depth area bounded by a single contour with no soundings as spanning only to the next dataset contour (deep: `DRVAL1 = level`, `DRVAL2 = next deeper level`; shoal: `DRVAL1 = next shallower level`, `DRVAL2 = level`).
- **Skopeliti, Tsoulos & Pe'eri (2021)**, *ISPRS Int. J. Geo-Inf.* 10(4):197: during nautical chart generalization, DEM pits are removed while peaks are preserved or integrated.
- **Hormann, Spinello & Schröder (2003)**, *VMV 2003* (`docs/refs/HORMANN_2003_PROFILE_DIGEST.md`): `h = h1 + s * d1` inside a closed contour with no interior data (unbounded without a step limit).

### Corpus experiment (hide soundings inside innermost closed isobaths)

Pre-committed split before viewing any numbers:
- **Tune** (`corpus/tune.txt`, 10 charts): 47 deep rings (117 soundings, median excess 1.20 m, median step 10.0 m) and 450 shoal rings (708 soundings, median excess 1.00 m, median step 5.0 m).
- **Holdout** (21 charts, incl. `corpus/holdout.txt` and `NO3B1208`): 234 deep rings (272 soundings, median excess 14.00 m, median step 50.0 m, max 181.00 m) and 394 shoal rings (538 soundings, median excess 2.00 m, median step 10.0 m).

| Deep candidate | Tune MAE / bias | Tune >1 / >2 m deeper | Holdout MAE / bias | Holdout >1 / >2 m deeper |
|---|---:|---:|---:|---:|
| Flat at level (0) | 2.43 / −2.43 | **0.0% / 0.0%** | 24.38 / −24.38 | **0.0% / 0.0%** |
| 0.25 × step | 3.23 / +1.62 | 29.1% / 12.8% | 17.13 / −14.88 | 26.1% / 15.4% |
| 0.50 × step (lit.) | 6.32 / +5.66 | 66.7% / 40.2% | 15.75 / −5.38 | 55.5% / 47.8% |
| 1.00 × step (spline) | 13.99 / +13.75 | 89.7% / 79.5% | 22.91 / +13.62 | 85.3% / 80.9% |
| `slope·d_in`, cap step | 2.49 / +1.32 | 34.2% / 26.5% | 15.55 / +1.32 | 45.6% / 40.4% |
| `ccg_parab`, cap 0.5×step | **1.81** / +0.34 | 29.1% / 19.7% | **14.97** / −9.45 | 27.6% / 24.3% |

**Selection bias note.** Closed rings that *have* soundings inside are not a random sample of empty closed rings: cartographers keep soundings inside a closed contour more often where the depth is noteworthy (deepest pits, shoal crests, fjord basins such as `NO3B1208`). True excess inside *empty* closed rings may be smaller than the measured sample, which further favours capping deep empty rings at the contour level rather than extrapolating downward.

For **shoal** rings, `flat_at_level` errs on the dangerous side (47.6% tune / 61.2% holdout >1 m deeper than truth), so shoals are **not** flattened.

### Why flat-at-level here does not contradict #227, #254, #266

The flat-triangle concern in #227, #254, and #266 targets false terraces between known depths (where the chart constrains both sides) or unverified holds on computed depths. Inside an **innermost closed deep isobath with no sounding, no bed, and no deeper contour**, the chart asserts only "deeper than `L`". Holding the interior free vertices to `L` as the limiter's output (without pinning any computed depth — they remain `LimiterRole::Free`) does not erase any slope supported by the chart; it is the exact harmonic solution for a constant-depth closed boundary `L`, refusing to invent unconfirmed water depth on the dangerous side. In `contour_tin.cpp`, `vertexBelowLevel` assigns `below = 0` to both the pinned ring vertices and all interior free vertices at exact depth `L` (since `sides[i] == 0`), so interior flat triangles yield 0 crossings, the ring is cut once on the exterior side, and no duplicates or zero-area faces are emitted.

### What #257 (confidence layer) needs

`LimiterStats` now exposes `closedRingHollows` and `closedRingNodes`, and `LL_DIAG=1` logs `closed_hollows=<n> closed_nodes=<m>`. To mark these areas visually as uncertain in #257, export a per-vertex flag (e.g. `inClosedRingNoSounding`) from `capClosedRingHollows` alongside the mesh so faces touching any capped vertex receive reduced confidence.

### Implementation and verification

- Implemented as an extension of #267 in `src/interpolate/extremum_limiter.{h,cpp}` and `src/interpolate/tension_surface.cpp` (`limitClosedRingHollows = true` when `limitExtrema` is enabled; no computed depth is pinned; no channel bed, sounding, nested deeper contour, open/shore/frame contour, or shoal ring is touched).
- Unit tests in `tests/extremum_limiter_test.cpp`: empty deep closed ring, ring with sounding, ring with bed, nested deeper ring, open/shore/frame rings, shoal ring.
- Existing tests `verif_blind_pit_tension_continues_slope_downward` and `tension_surface_empty_pocket_flat_is_opt_in_no_invented_crest` explicitly set `limitExtrema = false` because they test pre-#270 downward continuation.
- Target chart diagnostics (`LL_DIAG=1`, `MemoryMax=6G`, one big chart at a time, 2-colour side + deep `L->L+0.1` + shoal `L->nextShallower+0.1`):
  - `JP34NC8G`: `closed_hollows=0 closed_nodes=0 closed_shoals=0 closed_shoal_nodes=0 closed_contradictions=2 closed_no_next_level=0 closed_ambiguous=0`.
  - `AU439145`: `closed_hollows=12 closed_nodes=217 closed_shoals=2 closed_shoal_nodes=2 closed_contradictions=5 closed_no_next_level=0 closed_ambiguous=0` (global BFS before stopping at data: 21 contradictions).
  - `NO3B1208`: `closed_hollows=51 closed_nodes=515 closed_shoals=25 closed_shoal_nodes=38 closed_contradictions=2 closed_no_next_level=30 closed_ambiguous=0` (global BFS before stopping at data: 108 contradictions).
- **Why BFS stops at data (`ev != 0`):** walking past faces with chart data carries the 2-colouring into unrelated open contours far away, turning 2 local contradictions into 108 on `NO3B1208`. Stopping at the first data face in each region resolves every ring (`closed_ambiguous=0`).
- **Note on #266 & intermediate whole-metre levels inside shoals:** #266 only governs levels *below* the deepest contour of the chart; shoal rings sit *above* it, so intermediate whole-metre levels inside a shoal are drawn normally between `nextShallower + 0.1` and `L`, while no new *chart* contour (`nextShallower`) ever appears inside.
- **Depth resolution source:** IHO S-57 App. B.1 Annex A (UOC) Ed. 4.3.0 (2022), §5.3: *"As the sounding multiplication factor (SOMF) for ENC is always 10, soundings must only be encoded to one decimal place of a metre."* Gradient precedent: Barnes, Lehman & Mulla (2014), *Comput. Geosci.* 62:128–135 ([arXiv:1511.04433](https://arxiv.org/pdf/1511.04433)), building on Garbrecht & Martz (1997), *J. Hydrol.* 193(1–4):204–213.
- **Skeleton choice:** existing free vertices inside the pocket with multi-source Dijkstra distance from the ring boundary suffice without inserting new vertices; any interior vertex sitting flat at `L` is lifted to `L + 0.1 * d / d_max`.

### DEPARE closure and side check (31 charts)

- **Open contour endpoints (`deg == 1`):** 12 576 total
  - Closed by DEPARE split (`DRVAL1 < L <= DRVAL2` vs `L <= DRVAL1 < DRVAL2`): **12 073 (96.0%)** (`AU439145`: 1 194/1 194; `NO3B1208`: 623/640; `JP34NC8G`: 1 152/1 298).
  - On shore / chart frame (1-sided DEPARE edge): **196 (1.6%)**.
  - Inside a single DEPARE (no range split, intermediate/floating contour): **307 (2.4%)**.
    - Examples: `8T62B201 level=2.0 (1497, 12923) [(0, 4)]`, `8T62B201 level=4.0 (4353, 14408) [(0, 4)]`, `8T62BD06 level=2.0 (1726, 0) [(0, 2)]`.
- **DEPARE side vs hidden sounding truth on closed rings:** `agree=1419`, `disagree=17` (1.2%, sounding wins per #262), `ambig_depare=3`, `no_depare=0`.

| Chart | Level (m) | DEPARE [DRVAL1, DRVAL2] | Median sounding (m) | Location (m) |
|---|---:|---|---:|---|
| AU439145 | 5 | [4.1, 5] | 5.2 | (15929, 62646) |
| AU439145 | 10 | [8.9, 10] | 10.05 | (38418, 66201) |
| JP54NC8H | 20 | [10, 20] | 24 | (22192, 8603) |
| NO3B1208 | 150 | [100, 150] | 174 | (90896, 200707) |
| NO3B1208 | 200 | [150, 200] | 208.5 | (32674, 189027) |
| NO3B1208 | 200 | [150, 200] | 213 | (50211, 163824) |
| NO3B1208 | 200 | [100, 150] | 243.5 | (42248, 18835) |
| NO3B1208 | 200 | [100, 200] | 244 | (61660, 144785) |
| NO3B1208 | 250 | [250, 300] | 213.5 | (31583, 7993) |
| US3EC08M | 5.4 | [0, 5.4] | 5.5 | (26488, 34193) |
| US3EC08M | 5.4 | [0, 5.4] | 5.6 | (27854, 33717) |
| US3EC08M | 10.9 | [9.1, 10.9] | 11.1 | (40956, 63595) |
| US3EC08M | 10.9 | [9.1, 10.9] | 11.1 | (42316, 65104) |
| US5BALAD | 5.4 | [3.6, 5.4] | 5.5 | (2800, 5229) |
| US5BALAD | 5.4 | [3.6, 5.4] | 5.6 | (2827, 2948) |
| US5BALAD | 5.4 | [3.6, 5.4] | 5.6 | (2841, 3199) |
| US5BALAD | 5.4 | [3.6, 5.4] | 5.7 | (2881, 2814) |

### Before (#267) vs After (#270) on the 3 dominant charts and 4 named sites

| Chart | `hollow_inLine >1m` | `hollow_open >1m` (beds #269) | `shoal_inLine >1m` |
|---|---:|---:|---:|
| `NO3B1208` | **429 → 0** | 574 → 574 | 19 → 33 (safe-side shoal lifts) |
| `AU439145` | **47 → 0** | 14 → 14 | 0 → 1 |
| `JP34NC8G` | **3 → 3** (2 contradictions) | 89 → 89 | 0 → 0 |

- **`NO3B1208 (41621, 76203)`**: `450.00 m → 400.05 m` (max `|Δ| = 49.96 m` at `(42486, 74840)`).
- **`NO3B1208 (52544, 7263)`**: `300.00 m → 250.05 m` (max `|Δ| = 49.97 m` at `(52945, 5872)`).
- **`AU439145 (18235, 74268)`**: `9.77 m → 5.09 m` (max `|Δ| = 4.68 m`); N–S channel band (`|x-18235|<120`, 541 nodes): 33 nodes moved >0.1 m, southern sounding `6.5 m` at `y=73400` untouched; channel remains continuous at `5.0..5.1 m`.
- **`JP34NC8G (87470, 34936)`**: `24.03 m → 24.03 m` (untouched: real sounding `14.7 m` lies 174 m away at `(87296, 34949)`).
- **`NO3B1208` 30 `closed_no_next_level` shoals**: `chart.contours` starts at `20.0 m` (`[20, 50, 100, ..., 1200]`); shoreline `0 m` is stored in `walls`/`land`, not `chart.contours`, so `nextShallowerChartLevel` returns `-1`.
- **Renders (gitignored):** `gates/270_before_after.png`, `gates/270_au439145_channel.png`.

### Full 31-chart sweep after merging `origin/master` (#118)

- `out_of_rounds = 0` on all 31 charts.
- `hollow_inLine >1m`: **513 → 24** (−95.3%): `RU5NTL01` 11, `GR3CFQQK` 7 (1 contra), `JP34NC8G` 3 (2 contra), `US3EC08M` 3 (9 contra); all other 27 charts **0** (incl. `NO3B1208` 429→0, `AU439145` 47→0).
- `closed_hollows`: **75 (808 nodes)** — `NO3B1208` 51/515, `AU439145` 12/217, `NO5E1209` 7/33, `US3EC08M` 3/34, `GR5QQK01` 1/7, `AU5HAS01` 1/2.
- `closed_shoals`: **36 (73 nodes)** — `NO3B1208` 25/38, `GR3CFQQK` 4/4, `GR4APP12` 2/2, `AU439145` 2/2, `NO5D1311` 1/12, `NO5E1209` 1/2, `US3EC08M` 1/13.
- `closed_contradictions`: **22** (`US3EC08M` 9, `AU439145` 5, `NO3B1208` 2, `JP34NC8G` 2, `GR3CFQQK` 1, `GR4APP12` 1, `JP44MONC` 1, `NO5E1209` 1).
- `closed_no_next_level`: **31** (`NO3B1208` 30, `US5HPWCM` 1 — follow-up #274).
- `closed_ambiguous`: **1** (`GR5QQK08`).
- Follow-up tickets filed without expanding code: `#273` (per-vertex flag for `#257`), `#274` (`0 m` shore level for shoal rings).

### SWE review fixes (narrow edits, `extremum_limiter.h` unchanged for #280)

1. **DEPARE closure now live in code** (`src/interpolate/tension_surface.cpp`, `addDepareClosuresForOpenEnds`): open contour endpoints (`deg == 1`, `L > 0`) are connected by exact integer-grid DEPARE edges shared by two DEPARE polygons whose ranges bracket `L` (only when both endpoints carry depth `L`, so edges from other levels never close it). On `AU439145`, `closed_hollows` rose from `12 (217 nodes)` to **`15 (238 nodes)`**, `closed_shoals=2 (2)`, `closed_contradictions=6` (was 5).
2. **Pit profile fixed** (`src/interpolate/extremum_limiter.cpp`, `applyPocketRamp`): every free vertex in the pocket receives `L + 0.1 * d / d_max`, including uniform `10.05 m` pockets (tested by `limiter_ramps_uniform_10_05_pocket_to_10_1`).
3. **Island inside a ring**: shore (`z == 0`) is chart data, so such a pocket is left untouched (tested by `limiter_keeps_closed_ring_with_island`).
4. **Exact sounding on the ring**: tested by `limiter_handles_exact_sounding_on_ring` (no contradiction, sounding unchanged).
5. **Determinism**: `AU439145` with `OMP_NUM_THREADS=1` vs `OMP_NUM_THREADS=20` is byte-identical (`DIAG extrema` and `.iso` output `cmp` identical).
6. **What is in code vs offline calculation**:
   - **In code:** DEPARE closure of open contour ends (`addDepareClosuresForOpenEnds`), 2-colour side check stopping at data, deep `L -> L + 0.1 m` ramp for all pocket nodes, shoal `L -> nextShallower + 0.1 m` ramp, island exclusion.
   - **Offline calculation only (not in product code):** the 31-chart hide-the-sounding experiment, the 17 DEPARE-vs-sounding contradiction table, and the `DEPARE` side-confirmation check (not duplicated into `faceEvidenceForLevel` so `extremum_limiter.h` stays untouched for #280).

### Full 31-chart sweep on `be9213df` (DEPARE closure + full pocket ramp live in code)

- Open contour endpoints (`L > 0`, 31 charts): 11 210 total; offline vertex-range split 10 770 (96.1%); exact 2-sided DEPARE edge touching open end **9 763 (87.1%)**; gap 1 007 (9.0%) from 3+ DEPARE junctions or edges without both endpoints at `L`.
- `out_of_rounds = 0` on all 31 charts.
- `hollow_inLine >1m`: **513 → 24** (−95.3%): `RU5NTL01` 11 (`rim=-3.00` wall), `GR3CFQQK` 7 (contra), `JP34NC8G` 3 (contra), `US3EC08M` 3 (contra); all other 27 charts **0**.
- `closed_hollows`: **149 (1 290 nodes)** (up from 75/808 before DEPARE closure): `NO3B1208` 104/910, `AU439145` 15/238, `NO5E1209` 10/73, `US3EC08M` 8/40, `GR3CFQQK` 5/14, `GR5QQK08` 2/2, `GR5QQK01` 1/7, `AU5HAS01` 1/3, `JP54NC8H` 1/3.
- `closed_shoals`: **58 (115 nodes)** (up from 36/73): `NO3B1208` 44/76, `GR3CFQQK` 6/6, `AU439145` 2/2, `GR4APP12` 2/2, `GR5QQK08` 1/1, `NO5D1311` 1/12, `NO5E1209` 1/2, `US3EC08M` 1/13.
- `closed_contradictions`: **79** (`US3EC08M` 45, `NO3B1208` 16, `AU439145` 6, `JP34NC8G` 3, `JP44MONC` 3, `GR3CFQQK` 2, `NO5E1209` 2, `AU5HAS01` 1, `GR4APP12` 1).
- `closed_no_next_level`: **71** (`NO3B1208` 68, `NO5E1209` 1, `US3EC08M` 1, `US5HPWCM` 1 — `#274`).
- `closed_ambiguous`: **3** (`NO3B1208` 2, `GR5QQK08` 1).

### Review 2: edge stitching removed (#275)

- `addDepareClosuresForOpenEnds` was removed from `src/interpolate/tension_surface.cpp`: it raised `closed_contradictions` 22 -> 79 and left `hollow_inLine > 1 m` unchanged (24 -> 24).
- `#270` keeps closed contour rings only, with the `applyPocketRamp` fix (all free vertices in the pocket receive `L + 0.1 * d / d_max`, catching uniform `10.05 m` pockets) and unit tests for uniform `10.05 m`, island inside ring, and exact sounding on ring.
- Side-script count across 31 charts: 8 840 total `DEPARE` polygons, 1 749 with `zmin > 0`, `zmax > zmin`, and no interior soundings (mostly inter-contour strips or already-closed rings). Filed as `#275`.
