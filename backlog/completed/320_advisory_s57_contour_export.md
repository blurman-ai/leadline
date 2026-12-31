# 320 — Native advisory S-57 export and chart portrayal

- Stage: product interop
- Module: EXPORT
- Complexity: hard
- Depends on: #319
- Filed: 2027-01-01 (split from #319)
- Started: 2026-12-31 (worktree clock)
- Closed: 2027-01-01

[#322](322_opencpn_inland_contour_overlay.md) supersedes the marine export
profile documented here with a native Inland ENC overlay.

## Export

`leadline export US5SC1LO.chart SC1LO --format s57` writes `0T5SC1LO.000`.
The local test name uses usage 5 and accepts a one-to-five-character stem.
A fixed base edition, reference date and nominal scale 1:12,000 make the output
reproducible. The computed cell has DEPCNT / VALDCO in metres and WGS84. QUAPOS
= 4 is attached to every contour edge. INFORM includes the advisory marking and
an ordered mean/minimum percentage and evidence code for each edge. Stretches
have at most 24 edges so the text fits within 300 bytes. Connected nodes share
stretch boundaries. The writer refuses data over 5 MB, a missing GEOREF or an
existing output file. Original NOAA charts are read separately. See
[DECISIONS.md](../../DECISIONS.md) for the metadata and encoding basis.

## Independent readback

GDAL S57 3.12.4 opened the directly written base cells. Depth and both
coordinates of every noncollapsed edge matched GeoJSON from the same surface.
The test also read the spatial primitive linked by every DEPCNT and verified
QUAPOS = 4, the INFORM limit and its row count. The surface construction and
chart constraints are outside this export boundary. D1, I3 and I4 retain the
existing solver and contour coverage from #319.

| NOAA input | Interval | Bytes | Curves in cell | Vertices | Edges | Collapsed before writing | Missing / extra |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| US5SC1LO | 1 m | 4,573,871 | 5,864 | 144,727 | 138,863 | 389 | 0 / 0 |
| US4AK5RJ | 10 m | 1,958,156 | 2,482 | 61,180 | 58,698 | 24 | 0 / 0 |

These counts and the screenshots were refreshed after #316 changed the
surface. EncDotNet's S-101 readback for Cooper River also matched all
138,863 edges. Its S-158 run reported the same four checks as #319,
with two critical findings, zero errors and 368 warnings.

The offline fixture exercises binary records and connected endpoints,
byte stability, the GEOREF requirement and the 5 MB refusal with maximum-width
confidence values.

## Cooper River portrayal at 32.972 N, 79.925 W

- **S-101.** With NOAA translated to S-101 and the derived cell loaded second,
  EncDotNet.S100 0.33.0 depicts calculated contours as dashed. Removing the
  second layer changes 42,671 pixels with the same view. The mixed S-57/S-101
  composite was pixel-identical to the NOAA-only render in this version.
  [Native portrayal and control](../../gates/319_s101_GALLERY.md)
- **S-57.** OpenCPN 5.12.4 in Xvfb opened both files as vector charts. At
  1:4,900 the overlay's nominal 1:12,000 cell takes priority in the quilt and
  clips the less detailed NOAA chart across the bend. Hide This Chart followed
  by selecting the NOAA chart key restores the original symbols. The computed
  lines are solid. QUAPOS is visible to GDAL on the vector edge, but OpenCPN's
  [DEPCNT02 implementation](https://github.com/OpenCPN/OpenCPN/blob/Release_5.12.4/libs/s52plib/src/s52cnsy.cpp#L809)
  tests for it on the feature. Moving QUAPOS there would break S-57 encoding.
  [Stock OpenCPN and hide control](../../gates/320_s57_GALLERY.md)
- **Name control.** Changing only the external filename to `0TLSC1LO.000`
  caused OpenCPN to render the same data over NOAA, still solid. Its
  [overlay path](https://github.com/OpenCPN/OpenCPN/blob/Release_5.12.4/gui/src/s57chart.cpp#L2496)
  keys off L or A at the third position. The marine ENC product specification
  requires usage 1–6 there. The name control is diagnostic only. The standard
  cell retains the numeric identifier and spatial QUAPOS.

## Reproduction

Download the [NOAA cells](https://www.charts.noaa.gov/ENCs/ENCs.shtml) and ingest
with `tools/enc_to_chart.py` as in #319. Run the four exports and independent
reader comparison from a scratch directory:

```sh
leadline export US5SC1LO.chart SC1LO --format s57
leadline export US5SC1LO.chart cooper --format geojson
leadline export US4AK5RJ.chart AK5RJ 10 50 --format s57
leadline export US4AK5RJ.chart favorite 10 50 --format geojson
python "$REPO/tests/compare_s101_readback.py" --native cooper.isobaths.geojson 0T5SC1LO.000
python "$REPO/tests/compare_s101_readback.py" --native favorite.isobaths.geojson 0T5AK5RJ.000
leadline export US5SC1LO.chart US5SC1LO --format s101
s100 s57 convert --target s101 -o 101US00SC1LO.000 NOAA/US5SC1LO.000
s100 render --catalogue-version match --layer 101US00SC1LO.000 --layer 1010TSTUS5SC1LO.000 \
  --bbox=-79.934,32.965,-79.916,32.979 --width 1150 --height 1010 -o viewer.png
```

Omit the second layer for `viewer-off.png`. For the second viewer run
OpenCPN on a 1280 × 1000 Xvfb display with its own `--configdir`, `--no_opengl`
and `--rebuild_chart_db`. Set `VPLatLon=32.972,-79.925` and `VPScale=0.65`
in `Settings/GlobalState`, enable quilting and register separate NOAA and
advisory chart directories. Select the desired chart with the chart bar at
the bottom. The S-57 comparison and this portrayal test use the original
NOAA and the separately encoded cell without changing either dataset.
