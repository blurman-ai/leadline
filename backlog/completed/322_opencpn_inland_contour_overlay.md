# 322 — Native isobath overlay in OpenCPN

- Stage: product interop
- Module: EXPORT
- Complexity: medium
- Depends on: [#320](../completed/320_advisory_s57_contour_export.md)
- Filed: 2026-12-31
- Started: 2026-12-31
- Closed: 2026-12-31 (overlay delivered and viewer defect diagnosed)

Make the computed isobaths visible and distinguishable over NOAA charts in stock
OpenCPN. Identify the Inland ENC overlay profile from the public specification
and use it for the S-57 export when it applies. Trace NOAA's dashed contour
portrayal and determine whether the exporter can achieve the same treatment
within the published encoding rules.

Verify both cells loaded together at the Cooper River bend (32.972° N,
79.925° W), with charted features visible and computed curves dashed. Save the
stock-viewer result in `gates/320_s57/opencpn.png` with the actual exported name.
Read the geometry and quality back independently with GDAL on the #320 cells.
Surface rules D1, I3 and I4 apply to the unmodified curves.

## Result

- [x] Native overlay file over NOAA in stock OpenCPN.
- [x] GDAL readback of the same computed lines and spatial quality.
- [ ] Dashed computed contours in stock OpenCPN 5.12.4. The viewer drops
  edge quality during import, as shown by the source and the pixel control.

The [2.1 text §5.6.3](https://www.danubecommission.org/uploads/doc/publication/STANDARD/Inland%20ECDIS%202008/Inland%20ECDIS%202008%20FR.pdf#page=100)
confirms L for a usage-range overlay. [Inland ENC 2.5
§§2.1, 5.6.3 and 6.3.2](https://www.cesni.eu/wp-content/uploads/2024/12/ES_RIS_en_annexes_1_to_4.pdf)
specifies A. The exporter uses A, DSID.INTU 174 (range 4–6), PRSP 10,
PRED 2.5, matching DSNM, and Inland `m_nsys` with unknown `marsys`.
OpenCPN's [overlay predicate](https://github.com/OpenCPN/OpenCPN/blob/Release_5.12.4/gui/src/s57chart.cpp#L2496)
accepts A and L. The registered NOAA data is a separate chart.
The fixture tests the header, filename, group 2 and edge quality.

## Portrayal controls

OpenCPN's [line assembly](https://github.com/OpenCPN/OpenCPN/blob/Release_5.12.4/libs/s57-charts/src/s57reader.cpp#L1365)
reads the linked edges for geometry. The
[SENC writer](https://github.com/OpenCPN/OpenCPN/blob/Release_5.12.4/gui/src/Osenc.cpp#L3083)
promotes primitive quality to a feature attribute for points only.
[DEPCNT02](https://github.com/OpenCPN/OpenCPN/blob/Release_5.12.4/libs/s52plib/src/s52cnsy.cpp#L809)
reads that attribute at the feature level and falls through to a solid
line when absent. The [Inland encoding
guide](https://ienccloud.us/ienc/products/files/documents/Inland%20ENC%20Encoding%20Guide%20-%20Edition%202.4.1.pdf#page=16)
assigns approximate position to the spatial primitive. The
[S-52 contour procedure](https://docs.iho.int/iho_pubs/draft_pubs/PresLib_e4.0.0/Part_I/S-52_PresLib_e4.0.0_Part%20I_Redline.pdf#page=148)
looks for quality on each spatial component. The exporter keeps ATTV on edges.

Fixed-camera runs in unmodified OpenCPN 5.12.4 isolate the observations:

1. With and without the exported cell, the views differed by 62,316 pixels
   including the chart bar. Chart shading, aids, labels and charted contours
   were visible in both. See [combined](../../gates/320_s57/opencpn.png)
   and [unloaded](../../gates/320_s57/opencpn-off.png).
2. A scratch copy changing only the 5,864 computed edges' ATTV quality
   from 4 to 1 produced exactly the same pixels as the shipped cell.
   The GDAL test failed at the quality assertion for this copy.
3. Removing only SNDWAV RCID 1701 from a scratch copy of NOAA update .003
   removed the long dashed boundaries in the bend and the sand-wave marks.
   It changed 8,189 pixels. OpenCPN's plain-boundary
   [lookup](https://github.com/OpenCPN/OpenCPN/blob/Release_5.12.4/data/s57data/chartsymbols.xml#L2210)
   assigns the dash to the sand-wave area boundary.

## Reproduction and readback

Ingest the two NOAA cells as in [#320](320_advisory_s57_contour_export.md).
Run the exports and independent comparison in a scratch directory:

```sh
leadline export US5SC1LO.chart SC1LO --format s57
leadline export US5SC1LO.chart cooper --format geojson
leadline export US4AK5RJ.chart AK5RJ 10 50 --format s57
leadline export US4AK5RJ.chart favorite 10 50 --format geojson
python "$REPO/tests/compare_s101_readback.py" --native cooper.isobaths.geojson 0TASC1LO.000
python "$REPO/tests/compare_s101_readback.py" --native favorite.isobaths.geojson 0TAAK5RJ.000
```

GDAL 3.12.4 returned the same depth and rounded endpoints for every noncollapsed
edge, with zero missing or extra. The contour and vertex counts equal #320.
Both cells retain the same generated geometry (D1, I3 and I4).

| Cell | Bytes | Curves | Vertices | Noncollapsed edges | Rounded away |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0TASC1LO.000 | 4,573,809 | 5,864 | 144,727 | 138,863 | 389 |
| 0TAAK5RJ.000 | 1,958,094 | 2,482 | 61,180 | 58,698 | 24 |

Use Xvfb at 1280 × 1000 with separate OpenCPN configuration directories and
`--no_opengl --rebuild_chart_db`. Register the NOAA directory and the export
directory, enable quilting and use the Other ENC display category. Centre
at 32.972° N, 79.925° W with scale 0.65 pixels per projected metre. For the
unloaded view, start with only the NOAA directory registered.
