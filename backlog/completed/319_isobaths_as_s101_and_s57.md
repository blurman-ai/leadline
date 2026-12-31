# 319 — Export computed isobaths as an advisory S-101 overlay

- Stage: product interop
- Module: EXPORT
- Complexity: hard
- Depends on: #243 (GEOREF and export)
- Filed: 2027-01-01 (author request)
- Started: 2026-12-31 (worktree clock)
- Closed: 2027-01-01
- Scope: S-101 delivery. Native S-57 continues in [#320](../new/320_advisory_s57_contour_export.md).

## Use

`leadline export US5SC1LO.chart US5SC1LO --format s101` creates
`1010TSTUS5SC1LO.000` in the output stem's directory. The stem accepts one to
ten ASCII letters, digits or underscores and is uppercased. An already prefixed
`1010TST` stem works as well. The s101 format is selected explicitly. The cell
contains DepthContour, DataCoverage and the required coordinate and record
metadata for reading the overlay. Depths are chart-relative metres. Every
curve has approximate SpatialQuality, and each feature explains its computed
origin and carries model confidence in groups indexed by edge. See the #319
entry in [DECISIONS.md](../../DECISIONS.md).

Missing GEOREF, an existing output path, out-of-domain coordinates, proper
crossings on the rounded grid, or a cell over 10 MB produce errors. Use a
larger interval for a cell that exceeds the size limit. The charted cell is
used separately and is never opened for writing. The shape of the TIN and
which contours are selected remain the job of the existing surface pipeline.

## Evidence

EncDotNet.S100 0.33.0 identified both files as S-101 2.0.0. Its Annex C
conversion transported the decoded curves into S-57, which GDAL 3.12.4 read
via pyogrio 0.13.0. In that translation, each endpoint occurs both in the
translated geometry and in the S-57 node. The comparison removed exactly
those two duplicates per feature and matched all remaining edges, with
multiplicity, by depth and their two WGS84 grid coordinates. Comparing the
rounded coordinates also compares every vertex in every decoded line.

| NOAA input | Interval | Bytes | Decoded curves | Vertices | Compared edges | Collapsed edges | Missing or extra |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| US5SC1LO, Cooper River | 1 m | 5,858,697 | 185 | 138,956 | 138,771 | 403 | 0 |
| US4AK5RJ, Favorite Channel | 10 m | 2,484,572 | 90 | 58,770 | 58,680 | 24 | 0 |

Rules D1, I3 and I4 were exercised before and after by the existing suite.
The GeoJSON reference provides the same surface cuts before S-101 encoding.
The readback retained their full noncollapsed edge population without adding
proper crossings. The collapsed edges' two endpoints have one coordinate at
10⁻⁷ degrees. The fixture exercises an induced crossing that is rejected, two
vertices on every split seam, byte stability, an independent test decoder
round trip, and refusal with no GEOREF or when the output exists.

The S-158 validator evaluated 456 rules per cell. Both returned two critical
findings and no errors. Each also returned two warnings per contour feature.
The four reported checks are:

- `101_0002` (critical) and `101_1211` (warning). A full ENC has a continuous
  skin of the earth and a depth-area relationship for each depth contour.
  This overlay leaves the original chart's areas in the original chart.
- `101_1056` (critical). The sparse chart has no navigational marking system.
  Adding an unknown attribute triggered `101_1004`, so the overlay defers to
  the source chart for buoyage. It is not a standalone navigation ENC.
- `101_1003` (warning). Some TIN vertices are closer than 6.6 m at the declared
  display scale. The exporter retains the vertices instead of generalizing.

The [overlay](../../gates/319_s101/overlay.png) was inspected at full extent
and in a river detail. GDAL read NOAA and the converted overlay. Matplotlib
coloured charted contours in rust and computed contours in blue, with opacity
from the source of the model confidence. The source GEOREF aligned the curves
with the source cell. There is no claim of hydrographic or navigation validity.

## Reproduce

Download both individual ENC ZIPs from the [NOAA chart downloader](https://www.charts.noaa.gov/ENCs/ENCs.shtml).
Use a scratch directory with the extracted base files, including their sibling
updates, and run the repository's [ingest tool](../../tools/enc_to_chart.py).
With EncDotNet.S100 0.33.0, GDAL/pyogrio, Shapely and Matplotlib available:

```sh
leadline export US5SC1LO.chart US5SC1LO --format s101
leadline export US5SC1LO.chart US5SC1LO --format geojson
leadline export US4AK5RJ.chart US4AK5RJ 10 50 --format s101
leadline export US4AK5RJ.chart favorite10 10 50 --format geojson
s100 validate --catalogue-version match 1010TSTUS5SC1LO.000
s100 validate --catalogue-version match 1010TSTUS4AK5RJ.000
s100 s101 convert --to s57 --inform-length truncate -o XX5COOPR.000 1010TSTUS5SC1LO.000
s100 s101 convert --to s57 --inform-length truncate -o XX4FAVOR.000 1010TSTUS4AK5RJ.000
python "$REPO/tests/compare_s101_readback.py" US5SC1LO.isobaths.geojson XX5COOPR.000
python "$REPO/tests/compare_s101_readback.py" favorite10.isobaths.geojson XX4FAVOR.000
python "$REPO/tools/plot_enc_overlay.py" US5SC1LO.000 XX5COOPR.000 \
  US5SC1LO.isobaths.geojson "$REPO/gates/319_s101/overlay.png"
```

The S-57 intermediates in this check are from EncDotNet.S100. Native S-57
requires a second record profile, the S-57 chart metadata and cell-size gate,
and a separate reader check. These are scoped in #320.
