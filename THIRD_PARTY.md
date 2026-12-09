# THIRD PARTY

External code and data, their licenses and purpose. Permissive only; **no CGAL** (GPLv3 — viral,
breaks portfolio goal; CLAUDE.md §4). Entry added when dependency introduced.

## Code

| Component | Version | License | Purpose | Status |
|-----------|---------|---------|---------|--------|
| `__int128` | — (GCC/Clang compiler) | — (compiler extension) | exact orient2d/incircle | used (predicates) |
| own test-harness | — | — (our code) | unit-tests without external dependency | used (see DECISIONS) |
| `rasterio` (+ GDAL in wheel) | BSD / MIT-X11 (permissive) | read real DTM (GeoTIFF) at ingest boundary (Python) | used (`tools/ingest_dtm.py`, M2) |
| `pyogrio` (+ GDAL/OGR in wheel) | MIT (permissive) | read NOAA ENC (S-57) at ingest boundary | used (`tools/ingest_s57.py`, M2) |
| PROJ executables (`geod`, `proj`) | Expat/MIT-style (permissive) | optional WGS84 geodesic/projection oracle for ingest metric audit | diagnostic only (`tools/enc_metric_audit.py`, #134) |
| `shapely` | BSD-3 (permissive) | decode WKB-geometry S-57 in ingest converter | used (`tools/ingest_s57.py`, M2) |
| `numpy` + `matplotlib` | BSD / PSF-style (permissive) | render gates (Python, graphics only) | used (`tools/render_*.py`) |
| `plotly` | MIT (permissive) | interactive (zoom/pan) TIN viewer → self-contained HTML | used (`tools/view_triangulation.py`) |
| `three.js` r160 | MIT (permissive) | 3D scene for interactive viewer (`/view`) | used (vendored `tools/viewer/vendor/three.module.js`, task 052) |
| `three.js` OrbitControls r160 | MIT (permissive) | orbit/zoom with mouse in viewer | used (vendored `tools/viewer/vendor/OrbitControls.js`, task 052) |
| cmocean `deep` colour table | public 256-entry table, 17 samples embedded | MIT (permissive) | perceptually uniform depth ramp for advisory viewer surfaces | used (`web/tokens/src/tokens.js`, license `web/tokens/LICENSE-cmocean.txt`, task 179) |

### Planned (not yet introduced)

| Component | License | Purpose | When |
|-----------|---------|---------|------|
| boost::multiprecision | Boost License (permissive) | big-int for incircle if range exceeds 2^30 | future (if needed) |
| Triangle (Shewchuk) or own CDT | — / our code | constrained Delaunay | Stage 2 |
| Shewchuk `predicates.c` | public domain | alternative to `__int128` for predicates | if needed |

Decision "take/don't take" for each — via DECISIONS.md with public source.

## Data

All datasets — public, free; sources, access and licenses — in
[docs/DATA_SOURCES.md](docs/DATA_SOURCES.md).

| Dataset | License | Where |
|---------|---------|-------|
| EMODnet Bathymetry | free, attribution required | dense DTM (truth), M2 |
| GEBCO 2024 | free, attribution required | global fallback |
| NOAA ENC (S-57) | public domain | real DEPARE/contours/soundings, M2 |
| Marine Cadastre AIS | public domain | routing-demo, Stage 5 |
