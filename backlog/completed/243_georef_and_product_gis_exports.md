# 243 — Chart `GEOREF` preservation and zero-dependency GIS/3D CLI export (`leadline export`)

> **Closed 2026-12-21: `SparseChart::georef` now round-trips the header `GEOREF` payload through `readChart`/`writeChart` (canonical `src/georef.h`, also reused by `src/validate/georef.h`), and `leadline export` writes GeoJSON isobaths/channel axes, FlatGeobuf isobaths and a GLB surface from one surface build. `fgb_writer`/`glb_writer` moved from `leadline_lab` to `leadline_product`. `tests/product_export_test.cpp` checks WGS84 New York Harbor bounds, confidence in (0, 1], advisory framing in every format, and byte-identical repeats. Note: the committed ENC fixture carries no `GEOREF` header, so the test attaches the documented source-corner georeference in scratch.**

- Stage: 4 / product IO
- Module: `src/chart.{h,cpp}`, `src/export/`, `src/cli/`
- Depends on: #171 (ISO2 confidence), #172 (`tension` default), #238 (`channelAxes`)
- Blocks: #245 (web `GEOREF` transport)
- Complexity: medium (≤ 1 agent-day; zero external libraries — no GDAL required)
- Touches: `src/georef.h` (new), `src/chart.{h,cpp}`, `src/export/geojson_writer.{h,cpp}` (new), `src/export/fgb_writer.{h,cpp}`, `src/export/glb_writer.{h,cpp}`, `src/cli/export_cmd.{h,cpp}` (new), `src/cli/product_registry.cpp`, `CMakeLists.txt`, `tests/product_export_test.cpp` (new)

## Why

External users (QGIS, ArcGIS, simulators, digital twins) cannot open internal `.chart`, `.iso`, or `.iso.channels` files, and `readChart` (`src/chart.cpp`) currently discards line 1 of real ENC charts where `tools/enc_to_chart.py` already writes exact georeferencing:
`# leadline sparse chart v1 (real ENC) GEOREF lon0=<int> lat0=<int> mx=<double> my=<double>`

Meanwhile, zero-dependency `fgb_writer.cpp` (FlatGeobuf) and `glb_writer.cpp` (binary glTF 2.0) already exist in `src/export/` (currently linked only into `leadline_lab`). Wiring `GEOREF` + `GeoJSON` + `FlatGeobuf` + `GLB` into a product CLI command turns `leadline` into an immediately usable GIS/3D tool without adding a GDAL build dependency.

## Scope

1. **Preserve `GEOREF` on `SparseChart` (`src/georef.h`, `src/chart.{h,cpp}`).**
   - `struct ChartGeoref { bool present = false; std::int64_t lon0Int = 0; std::int64_t lat0Int = 0; double mx = 1.0; double my = 1.0; };` (where `lon0_deg = lon0Int * 1e-7`, `lat0_deg = lat0Int * 1e-7`).
   - Parse `GEOREF lon0=... lat0=... mx=... my=...` from the `#` header line in `readChart`, and write it back in `writeChart` when `georef.present == true` (synthetic charts without `GEOREF` remain unchanged and backward-compatible).
   - Provide one-way export helper `worldToLonLat(const ChartGeoref &g, double wx, double wy)` → `(lon_deg, lat_deg)` (`lon = lon0Int * 1e-7 + wx / mx`, `lat = lat0Int * 1e-7 + wy / my`). **One-way output only:** pipeline integer grid and predicates stay 100% untouched.
2. **Promote writers & add GeoJSON (`CMakeLists.txt`, `src/export/geojson_writer.{h,cpp}`).**
   - Move `src/export/fgb_writer.cpp` and `src/export/glb_writer.cpp` from `leadline_lab` to `leadline_product`.
   - Implement `src/export/geojson_writer.{h,cpp}` writing deterministic RFC 7946 GeoJSON (WGS84 `[lon, lat]` when `georef.present`, else chart-local `[wx, wy]` with explicit `"coord_frame": "chart_local_m"` metadata):
     - Isobaths `FeatureCollection`: each segment/polyline carries `level`, `synthetic: true`, `mean_confidence`, `min_confidence`, `advisory: true`;
     - Channel axes `FeatureCollection` (from `#238` `SurfaceBuild::channelAxes`): `LineString` with `mean_width_m`, `supported_sections`, `total_sections`, `advisory: true`;
     - Top-level `"advisory_disclaimer": "Advisory reconstruction layer for simulation and appraisal — never authoritative navigation depth"` + provenance (`method`, `params_hash`, `git_describe`).
3. **Product CLI command (`leadline export`).**
   Usage:
   ```
   leadline export <chart> <out_prefix> [interval] [maxDepth] [--format all|geojson|fgb|glb] [--surface <name>]
   ```
   - Runs `buildSurface` + `ConfidenceField` once and writes requested artifacts:
     - `<out_prefix>.isobaths.geojson` and `<out_prefix>.channels.geojson`
     - `<out_prefix>.isobaths.fgb` (with `GEOREF` string and confidence)
     - `<out_prefix>.surface.glb` (TIN surface in chart-local metres with `_DEPTH`, `_CONFIDENCE`, `_PROVENANCE`, and `georef` metadata).

## Definition of Done

- [ ] `readChart` / `writeChart` round-trips `GEOREF` losslessly on `tests/fixtures/real/enc_us5ny1cm_sub.chart` and leaves synthetic charts unchanged.
- [ ] `leadline export` produces valid `.isobaths.geojson`, `.channels.geojson`, `.isobaths.fgb`, and `.surface.glb`.
- [ ] `tests/product_export_test.cpp` verifies: WGS84 coordinate bounds on `enc_us5ny1cm_sub.chart` match New York Harbor (`lon` ≈ `-74.1..-73.9`, `lat` ≈ `40.5..40.8`), `confidence` attributes are in `(0, 1]`, advisory disclaimer is present in every exported format, FGB (`fgb\x03`) and GLB (`glTF` v2) headers/chunks are valid, and repeated exports are byte-identical.
- [ ] Follow [docs/ENGINEERING.md](../../docs/ENGINEERING.md) and [AGENTS.md](../../AGENTS.md); `scripts/check.sh` green.
