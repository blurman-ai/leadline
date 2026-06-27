# 068 — A: product run on real chart via NOAA ENC Direct REST (JSON)

- Type: real ingest (option A — web service, no S-57 parser)
- Stage: 1→4 (real chart ingest + full run)
- Open: author critique "results don't test the product" (2026-06-22, JOURNEY 33)
- Related: 070 (via GDAL — better), 069 (B — ground truth/RMSE), 060 (golden crops)

## Why

All prior runs — on charts I myself synthesized by DTM decimation. Product ("densify between
REAL charted contours") not tested on actual chart. A — fast path: pull real hydrographic
objects via ArcGIS REST as JSON.

## Feasibility proven

NOAA ENC Direct REST (`gis.charttools.noaa.gov/.../encdirect/enc_general/MapServer`): layer 64
`Depth_Contour_line` returns isobaths with `VALDCO` (depth) + polyline (lat/lon); also `SoundingsP` (49),
`Depth_Area` (117). Real query returned isobath VALDCO=18.2 m. Format `f=json` (geojson did not work).

## What to do

1. `fetch_enc.py` (REST): DEPCNT(VALDCO)+SOUNDG+DEPARE in bbox → project lat/lon → metric integer
   grid → `sparse.chart` (CONTOUR level=VALDCO; SOUNDING x y depth; DEPARE).
2. CLI run from `sparse.chart` (readChart → TIN → CT → banks/thalwegs) + gate image.
3. **Product invariants:** originals-exact (real vertices reproduced exactly), bracket (synthetic
   isobaths between real stay bracketed), no NaN/crashes. Visual plausibility of densify.

## Minus A (why both 068 and 070 exist)

Service may GENERALIZE/reproject objects; it is not the chart file itself. Truer — direct S-57 (070).

## Findings → JOURNEY mandatory.
