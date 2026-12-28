# tests/fixtures/real — source & attribution

Tiny committed clips of public data for offline real-ingest tests. Bulk tiles live in
`data/` (gitignored). Policy: [docs/DATA_SOURCES.md](../../../docs/DATA_SOURCES.md).

## trench_80.grid
- **Source:** EMODnet Bathymetry, coverage `emodnet__mean` (OGC WCS).
- **Service:** https://ows.emodnet-bathymetry.eu/wcs
- **Original request bbox (EPSG:4326):** `Lat(58.0,58.35) Long(4.0,4.45)` — Norwegian Trench, off SW Norway.
- **Processing:** clipped to an 80×80 window (rows 40..120, cols 340..420) of the tile; then
  the `tools/ingest_dtm.py` conversion — elevation → positive depth, lon/lat → local metric
  frame (lat0 = 58.175). Depth range 144.5..286.1 m, cell ≈ 61×116 m.
- **Date downloaded:** 2026-06-19.
- **License:** EMODnet Bathymetry — free to use **with attribution**:
  *"EMODnet Bathymetry Consortium (https://emodnet.ec.europa.eu/en/bathymetry)".*

## enc_us5ny1cm_sub.chart
- **Source:** NOAA ENC cell **US5NY1CM** (New York Harbor), S-57.
- **Service:** https://www.charts.noaa.gov/ENCs/US5NY1CM.zip
- **Processing:** `tools/ingest_s57.py` with bbox `Lon(-74.045,-74.02) Lat(40.66,40.685)`, then
  capped to a tiny subset (3 contours ×≤40 seg, 30 soundings, 2 DEPARE ×≤40 seg) for a small
  committed fixture. Objects: DEPCNT (contours, VALDCO), SOUNDG (soundings, Z), DEPARE
  (depth areas, DRVAL1/DRVAL2). Coords projected to a local metric frame, integer-grid.
- **Date downloaded:** 2026-06-19.
- **License:** NOAA ENC — **public domain**.

## enc_us5ny1cm_wall_sub.chart
- **Source:** NOAA ENC cell **US5NY1CM** (New York Harbor), S-57.
- **Service:** https://www.charts.noaa.gov/ENCs/US5NY1CM.zip
- **Processing:** `tools/ingest_s57.py` with bbox `Lon(-74.025,-74.005) Lat(40.655,40.67)`, then
  capped to a tiny subset (4 contours ×≤40 seg, 40 soundings, 2 DEPARE ×≤40 seg, 3 COALNE and
  4 SLCONS wall polylines ×≤40 vertices). Wall records preserve source type: COALNE at dry-side
  height 0 m; at extraction time CATSLC 4/5/6 were written as quay. This cell carries no HEIGHT/VERLEN
  on the kept quays, so their encoded top height is the approved 3 m fallback. The fixture is retained as
  a typed-chart parser/assembly fixture and predates #194: current ingest ignores zero-width CATSLC 4
  linear piers.
- **Date downloaded:** 2026-12-09.
- **License:** NOAA ENC — **public domain**.

## enc_us5lmoee_channel_sub.chart
- **Source:** NOAA ENC cell **US5LMOEE** (Atchafalaya Bay), S-57.
- **Service:** https://www.charts.noaa.gov/ENCs/US5LMOEE.zip
- **Processing:** `tools/enc_to_chart.py`, then the window x 4400..7271, y 5000..8349 m of the local frame. Of the depth
  areas only those dredged to one depth are kept, and no walls or land. For the ridge along a channel bed (#303).
- **Date of the source chart file:** 2026-12-28.
- **License:** NOAA ENC — **public domain**.
