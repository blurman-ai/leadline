# 319 — Export computed isobaths as an advisory S-101 overlay

- Stage: product interop
- Module: EXPORT
- Complexity: hard — ISO 8211 encoding and independent conformance checks
- Depends on: #243 (GEOREF and export); public IHO product and encoding specifications
- Filed: 2027-01-01 (author request)
- Touches: export, CLI, tests, interop gate and documentation

Emit one WGS84 base cell for computed isobaths so chart-aware software can load
them over the original NOAA cell. Preserve each stretch's model confidence and
mark the dataset and its lines as advisory. The author explicitly authorized
this export after the #180 freeze.

- [ ] S-101 DepthContour with depth in metres, per-stretch confidence and
  identification as computed, DataCoverage and required metadata.
- [ ] Preserve the output of the surface (D1, I3, I4); quantize only in the
  encoder and reject rounding-induced crossings. Keep record splits connected.
  Test deterministic bytes, round trip, splitting and missing GEOREF.
- [ ] Compare all depths and vertices on US5SC1LO and US4AK5RJ with GDAL S101
  or EncDotNet.S100. Run S-158 validation and document remaining findings.
  Inspect `gates/319_s101/overlay.png` rendered from independently read cells.
- [ ] Add S-57 using the common ISO 8211 writer and verify with GDAL S57
  and OpenCPN where available. Split S-57 into its own ticket if needed to
  finish S-101 in one agent-day.
