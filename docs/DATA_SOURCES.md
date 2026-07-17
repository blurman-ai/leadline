# DATA SOURCES

Where each dataset comes from, how to download it reproducibly, and what gets committed.
All sources — **public and free** (clean-room, BRIEF §0, §4). Verified: all portals
below respond `200/301` from current build environment (2026-06-19).

## Policy

Boundary by **size and role**, not "real vs synthetic":

- **Bulk data not committed.** `data/` in `.gitignore`: large real tiles and full
  runs. In repo — only download scripts (`tools/`), exact parameters (bbox, cell ID)
  and checksums. Anyone reproduces download with one command.
- **Test fixtures committed.** `tests/fixtures/` (tracked) — small (KB)
  deterministic inputs and golden outputs for unit/integration tests. Mandatory
  acceptance material (like "fixtures mandatory" in archcheck): what cannot be checked with fixtures
  is not implemented. Details and licenses — [tests/fixtures/README.md](../tests/fixtures/README.md).
- **GDAL at ingest boundary only** (reads GeoTIFF/NetCDF/S-57 → internal types). Does not leak into
  geometric core (CLAUDE.md §4).
- GDAL dependency decision fixed in [DECISIONS.md](../DECISIONS.md), dependency itself —
  in [THIRD_PARTY.md](../THIRD_PARTY.md).

### What goes in `tests/fixtures/` (committed)

- **Synthetic mini-inputs** — hand-crafted tiny charts (few points/edges/polygon),
  entirely ours, no licenses. Main test material.
- **Tiny clips of real data** — small S-57 cell clip (NOAA — public domain) and
  small GeoTIFF tile (EMODnet/GEBCO — free with attribution) for ingest/parse tests
  (tasks 011/012). Nearby — license/attribution file and origin (URL, bbox/cell, date).
- **Golden outputs** — reference for invariants (originals preserved, bracket) and for gates.

Size — kilobytes, not megabytes. Large real run → `data/`, not fixture.

---

## M1 — analytic seabed (NO download)

First visible goal needs no data. Task `005` generates dense "seabed" by formula
(channel + bank + slope + wall) as ground truth. Deterministically, offline. This is failsafe path
per BRIEF §4 and simultaneously known-answer fixture for invariant tests.

---

## M2 — real public data

### Bathymetry (truth): EMODnet Bathymetry

- Service: `https://ows.emodnet-bathymetry.eu/wcs` (OGC WCS 2.0.1).
- Layer (verified in GetCapabilities): **`emodnet__mean`** (mean depth).
- Get bbox clip as GeoTIFF (pattern; before use verify axis names via `DescribeCoverage`):
  ```
  GetCoverage&coverageId=emodnet__mean&subset=Lat(<y0>,<y1>)&subset=Long(<x0>,<x1>)&format=image/tiff
  ```
- License: EMODnet — free, attribution required.

### Bathymetry (global fallback): GEBCO

- Portal: `https://download.gebco.net` — GEBCO_2024 grid, region clip.
- Format: NetCDF or GeoTIFF. License: free, attribution.
- Why fallback: outside EMODnet coverage (non-European waters).

### Real chart objects: NOAA ENC (S-57)

- Catalog: `https://www.charts.noaa.gov/ENCs/ENCs.shtml`.
- Cell: `https://www.charts.noaa.gov/ENCs/<CELL>.zip` → S-57 `.000` inside.
  Example verified: `US5NY1CM.zip` → `200`, ~477 KB.
- Objects: DEPARE (polygons with depth range, incl. 10–20), DEPCNT (contours),
  SOUNDG (soundings), coastline/quay line (→ wall).
- Reading: GDAL OGR, **S-57** driver. Coordinates already quantized (COMF/SOMF) — don't round.
- License: NOAA ENC — public domain.

### AIS (Stage 5, later): Marine Cadastre

- Portal: `https://marinecadastre.gov/ais/` — historical US AIS by year/zone, zipped CSV.
- License: public domain. Needed only for routing-demo (overlay real tracks).

---

## Reproducibility

Each real run records manifest in `data/` alongside download: URL, exact parameters
(bbox / cell ID / coverage date), download date, sha256. Manifest can be committed (it is not
data), files themselves — no. So before/after/truth comparison stays honest and reproducible
by reader (BRIEF §4, §7).

## Real vector charts (NOAA ENC, S-57) — for PRODUCT run

Public NOAA ENC (S-57) — real isobaths/hydrographer soundings (not DTM-synthesized chart).
- Download: `https://www.charts.noaa.gov/ENCs/<CELL>.zip` (e.g., `US5CA13M` — San Francisco Bay).
- Read: GDAL/OGR S57 driver via `pyogrio` (`pip install --user pyogrio geopandas`);
  `OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON"`. Layers: DEPCNT (isobaths, `VALDCO`),
  SOUNDG (soundings, depth in Z), DEPARE, COALNE.
- Convert to our `sparse.chart`: `tools/enc_to_chart.py <.000> <out.chart>` (projection lon/lat → local
  metric integer grid, centimeters). Product run: `tools/chart_audit <out.chart>`.
- **Grid quantum is load-bearing, not cosmetic (task 129):** rounding to the grid must stay far below the
  clearances the ENC itself guarantees, or it flips vertices across features they only touch and
  manufactures crossings the chart does not contain. The decimetre grid did exactly that on 5 of 577
  cells. Ceiling is `kGridMax` (`src/grid.h`): the widest cell reaches 6.5e7 at cm, so mm would overflow
  exact `inCircle`. Audit any fresh batch with `tools/crossing_audit --brief data/enc/*.chart` — expect 0.
- Files `.000`/`.chart` — in gitignored `data/enc/`; commit only tools and manifest.
- Clean-room: S-57 — public IHO standard; NOAA data public; GDAL parsing public. Tasks 068/070.
