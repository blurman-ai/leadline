# 070 — GDAL: read real S-57 charts directly (.000) via pyogrio

- Type: real ingest (most trustworthy — chart file itself, no web service)
- Stage: 1→4 (real chart ingest + full run)
- Open: author question "what if we download GDAL and read real charts?" (2026-06-22, JOURNEY 33)
- Related: 068 (A — REST, workaround), 069 (B — RMSE)

## Feasibility proven

Environment lacks system ogrinfo/osgeo, BUT `python3 -m pip install --user pyogrio` installed (self-contained
wheel with GDAL 3.x + OGR), and **S57 driver is present** (`list_drivers()` → `'S57'`). So real
NOAA ENC `.000` reads directly in Python — most trustworthy source (chart file, not generalized service).

## What to do

1. Download public NOAA ENC cell (`.zip` → `.000`) for coastal region with relief (banks/channels).
2. `read_enc.py` (pyogrio): open `.000`, layers **DEPCNT** (isobaths, attribute `VALDCO`), **SOUNDG**
   (soundings; depth in Z of 3D geometry — verify), **DEPARE**, **COALNE** (coastline). Project
   lat/lon → metric integer grid → `sparse.chart`.
3. Pipeline run (TIN → CT → banks → thalwegs) — **product on REAL chart file** + gate.
4. Product invariants: originals-exact, bracket, no NaN/crashes.

## S-57 subtleties (verify when reading)

- SOUNDG: depth usually in **Z** of 3D point (multipoint), not in attribute — pyogrio return with Z geometry.
- DEPCNT: `VALDCO` = isobath value.
- Depth units (meters — standard for ENC), sign (depths positive downward).
- S57 driver: environment variables `OGR_S57_OPTIONS` (SPLIT_MULTIPOINT, ADD_SOUNDG_DEPTH) — study
  to split SOUNDG into points with depth.

## Clean-room

S-57 — public IHO standard; NOAA ENC — public data. Parse via public GDAL — OK. Record
data source and command (docs/DATA_SOURCES.md).

## Findings → JOURNEY mandatory.
