# 322 — Native isobath overlay in OpenCPN

- Stage: product interop
- Module: EXPORT
- Complexity: medium
- Depends on: [#320](../completed/320_advisory_s57_contour_export.md)
- Filed: 2026-12-31
- Started: 2026-12-31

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
