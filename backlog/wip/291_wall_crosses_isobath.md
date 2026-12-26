# 291 — Seven US charts fail to build: wall crosses isobath

- Stage: 4
- Module: INGEST / WALLS / CDT
- Complexity: easy–medium
- Filed: 2026-12-26
- Relates: #129, #194, #263, #257

## Summary

All seven US NOAA ENC charts in `data/demo259/cand/` that abort in `delaunayConstrained` with
`crossing constraints unsupported (v1, single chart)` (#129) fail for **one single import cause**:

Every crossing pair (43 pairs across 11 objects on 7 charts) is a **`DEPCNT`** bathymetric contour crossing a
**`SLCONS` Polygon** with **`CATSLC=4` (pier / jetty)** and **`WATLEV=3` (always under water / submerged)**
(6 of 11 also carry **`CONDTN=2` = ruined**; none carry `HEIGHT` or `VERLEN`).

It is **not** a chart error, **not** quantization/snapping/simplification, and **not** caused by `LNDARE ∩ DEPARE`
derived shore edges (#263). On all 11 objects, vertex positions in `.chart` match the official raw S-57 `.000`
geometry to `0.000000 m` (one cell shows `0.000001 m` from decimal text formatting), and `boundary.crosses(DEPCNT)`
is already true in the raw S-57 cells because depth contours legitimately cross submerged/ruined structures.

The bug is in **`tools/s57_slcons.py`** (shared by `tools/enc_to_chart.py` and `tools/ingest_s57.py`):
- #194 excluded `CATSLC=4` only for `LineString` / `MultiLineString`, leaving `Polygon` / `MultiPolygon` as hard walls.
- The filter never reads `WATLEV` (or `CONDTN`). Consequently, submerged and ruined `SLCONS` polygons with no height
  are emitted as dry vertical walls (`WALL QUAY 3.0`, top 3 m above datum).

Across the 7 raw S-57 cells there are 52 `SLCONS` polygons with `CATSLC ∈ {4, 5, 6}`: all 52 are `CATSLC=4`, with
37 having `WATLEV=3` (always submerged) and 15 having `WATLEV=4` (covers and uncovers). Zero are `WATLEV=2` (always dry).

## Per-chart findings

All crossing walls are `WALL QUAY top=3` (`closed=True` polygons). Crossing magnitudes below are exact-segment
endpoint-to-other-segment distances in metres (`wall_end` / `contour_end`), and for polygons with interior contour
vertices, maximum penetration depth of a contour vertex inside the polygon.

| Chart | Crossing wall (`RCID`) | Location (WGS84) | S-57 attributes | Pairs | `DEPCNT` levels (m) | Max overshoot `wall_end` / `contour_end` (m) | Max contour vertex inside (m) | Raw S-57 vertex diff (m) |
|---|---|---|---:|---:|---|---|---|---|
| `US5FAVCB` | `wall[51]` (`RCID=21`) | `41.732960, -71.142940` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3` | 4 | 2, 3 | 8.50 / 6.92 | 5.62 | 0.000000 |
| `US5FAVCB` | `wall[53]` (`RCID=23`) | `41.705905, -71.160687` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3`, `CONDTN=2` (ruined) | 2 | 2 | 12.55 / 14.80 | 11.39 | 0.000000 |
| `US5FAVCB` | `wall[61]` (`RCID=31`) | `41.714252, -71.158684` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3`, `CONDTN=2` (ruined) | 4 | 2, 3 | 23.80 / 10.07 | 10.07 | 0.000000 |
| `US5MD1EC` | `wall[348]` (`RCID=71`) | `38.333330, -76.459162` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3`, `CONDTN=2` (ruined) | 1 | 1.8 | 16.41 / 0.62 | 0.62 | 0.000000 |
| `US5MD1EC` | `wall[351]` (`RCID=74`) | `38.329597, -76.469962` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3`, `CONDTN=2` (ruined) | 2 | 1.8 | 14.58 / 1.24 | 0.24 | 0.000000 |
| `US5ME1KO` | `wall[249]` (`RCID=47`) | `43.930659, -69.812817` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3`, `CONDTN=2` (ruined) | 2 | 2 | 1.17 / 0.95 | 0.74 | 0.000000 |
| `US5ME1KO` | `wall[254]` (`RCID=53`) | `43.928729, -69.810728` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3`, `CONDTN=2` (ruined) | 2 | 2 | 2.26 / 7.67 | 2.36 | 0.000000 |
| `US5NYCKG` | `wall[64]` (`RCID=51`) | `41.219174, -73.963386` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3` | 4 | 4, 5 | 6.82 / 11.84 | 11.84 | 0.000000 |
| `US5NYCLG` | `wall[37]` (`RCID=21`) | `41.303707, -73.971972` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3` | 8 | 4, 5, 6, 7 | 5.99 / 26.07 | 8.27 | 0.000000 |
| `US5NYCMG` | `wall[24]` (`RCID=12`) | `41.397216, -73.957545` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3` | 12 | 2, 3, 4, 5, 6, 7 | 22.54 / 4.85 | 21.75 | 0.000001 |
| `US5PSMCC` | `wall[189]` (`RCID=69`) | `43.083623, -70.733616` | `SLCONS` Polygon, `CATSLC=4`, `WATLEV=3` | 2 | 3.6 | 3.06 / 4.24 | 2.10 | 0.000000 |

Notes on specific objects:
- `US5NYCMG wall[24]` (`9,155 m²`, 160.5×101.5 m) encloses 3 charted soundings (`1.0, 1.8, 1.9 m`) and 29 contour
  vertices; the 2–7 m slope crosses its northern edge cleanly.
- `US5NYCKG wall[64]` (`9,328 m²`, 182.1×88.4 m) encloses 1 sounding (`4.2 m`) and 6 contour vertices.
- `US5NYCLG wall[37]` (`741.5 m²`, 34.3×41.4 m) is completely detached offshore (`0/10` vertices on `LNDARE`); the
  4–7 m contours pass straight through it.
- `US5ME1KO wall[249]` (`15.4 m²`) and `wall[254]` (`145.2 m²`) are completely detached offshore (`0` vertices on
  `LNDARE`), touching intertidal `DEPARE [-2.8, 0.0]` and `[0.0, 2.0]`.
- Other polygons share part of their shoreward edge with `LNDARE` and project into water where `DEPCNT` passes over
  them. None of the 7 charts has any `WALL × WALL`, `DEPCNT × DEPCNT`, `COASTLINE × DEPCNT`, or `LAND∩DEPARE × DEPCNT`
  crossing.

## Visual inspection

Three close-up plots were generated from the `.chart` files (not committed; kept outside the repo) covering the
sub-cases of the single root cause:
1. **Ruined submerged pier attached to shore** (`US5FAVCB wall[53]`, `RCID=23`, `CONDTN=2`): the `2 m` contour runs
   continuously through the polygon, entering on the west face and exiting on the east face; the southern edge lies on
   the dashed `LNDARE` boundary.
2. **Large submerged pier straddling shore over a steep slope** (`US5NYCMG wall[24]`, `RCID=12`): soundings `1, 1.8,
   1.9 m` lie inside the polygon, and six parallel contours (`2–7 m`) cross its northern edge (12 crossings).
3. **Detached offshore submerged pier** (`US5NYCLG wall[37]`, `RCID=21`): no shore contact; four parallel contours
   (`4–7 m`) slice cleanly across the polygon (8 crossings).

## Secondary finding

A prebuilt `crossing_audit` binary from before #192/#263 does not parse `WALL QUAY` / `LAND` blocks and falsely
reported `0` crossings on all 7 `.chart` files. Rebuilding/updating `tools/crossing_audit` so it checks the full
`cdtInputFromChart` constraint set (including `WALL QUAY` and `addMissingLandShore`) would prevent stale diagnostics.

## Candidate fixes

None moves source chart depths or lines, and none hides the `delaunayConstrained` crossing check (#129).

1. **Exclude submerged `SLCONS` (`WATLEV=3`, and optionally `WATLEV=5` awash) from hard walls in `tools/s57_slcons.py`.**
   - Always-submerged shoreline constructions are not dry vertical walls and may be crossed by `DEPCNT`.
   - Fixes all 11 crossing objects across all 7 charts (and removes 26 additional non-crossing `WATLEV=3` dry-wall
     misclassifications on those same 7 charts).
   - Preserves `CATSLC ∈ {4, 5, 6}` polygons that are dry (`WATLEV=2`) or tidal (`WATLEV=4`).
   - Requires re-converting the `.chart` corpus from `.000` (since `.chart` does not store `WATLEV` or `CATSLC`).
   - Rules touched: `SURFACE_RULES.md` **D1** (kept: no sounding/contour moved), **I4** (unchanged: real dry walls and
     `LNDARE` remain barriers); `BRIEF.md` §1 (chart features preserved), §6 stage 2 (hard walls represent real vertical
     water/land discontinuities, not submerged structures).

2. **Extend #194 to exclude all `CATSLC=4` `SLCONS` geometries (both lines and polygons) regardless of `WATLEV`.**
   - Also fixes all 7 charts, because all 11 crossing objects are `CATSLC=4`.
   - Risk: drops dry solid-surface `CATSLC=4` polygon piers (`WATLEV=2`) on other charts where a polygon pier might
     act as a real wall.
   - Rules touched: same as Option 1 (`D1`, `I4`, `BRIEF.md` §6 stage 2), with a broader semantic change than #194.

3. **Exclude `CONDTN=2` (ruined) `SLCONS` from hard walls.**
   - Fixes only 6 of the 11 crossing objects; `US5FAVCB wall[51]`, `US5NYCKG wall[64]`, `US5NYCLG wall[37]`,
     `US5NYCMG wall[24]`, and `US5PSMCC wall[189]` remain broken. Insufficient alone.
   - Rules touched: same as Option 1.

4. **Store S-57 `CATSLC`, `WATLEV`, and `CONDTN` in the `.chart` format and filter in C++ (`cdt_input.cpp`).**
   - Cleanest long-term auditability and avoids losing source attributes at ingest, but larger format/code change than
     needed to unblock these 7 charts.
   - Rules touched: `D1`, `I4`, `BRIEF.md` §1 / §6 stage 2.

5. **Keep hard failure (no change).**
   - Preserves the #129 guard, but leaves all 7 US charts unbuildable because of a clear import classification bug.

## Recommendation

**Option 1** (`WATLEV=3` exclusion in `tools/s57_slcons.py`, plus re-converting the `.chart` files from S-57 `.000`,
with a unit test in `tests/s57_slcons_test.py`). Optionally combine with **Option 4** in a follow-up ticket so `.chart`
retains `WATLEV`/`CATSLC`/`CONDTN` instead of discarding them at ingest.

Why Option 1:
- Directly fixes the actual defect: an object explicitly coded `WATLEV=3` (always under water) must never be synthesized
  as a dry wall rising `3.0 m` above datum.
- Minimal scope and matches IHO S-57 semantics without over-broadly dropping dry `CATSLC=4` polygon piers.
- Resolves 100% of the crossings (43/43 pairs, 11/11 objects, 7/7 charts) while leaving the #129 crossing guard intact
  and leaving every charted depth and line untouched.
- Note: before treating the change as a new default across the corpus, re-check the full ENC corpus for any `WATLEV=3`
  feature whose boundary is expected to act as a wall (none observed on these 7 charts) and check `US5*` builds after
  re-conversion.

## Done when

- `tools/s57_slcons.py` does not emit submerged (`WATLEV=3`) `SLCONS` parts as hard dry walls, covered by tests.
- All 7 charts are re-converted from raw S-57 `.000` and pass `delaunayConstrained` with 0 crossing constraints and
  the #129 guard unchanged.
