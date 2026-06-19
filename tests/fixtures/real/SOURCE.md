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
