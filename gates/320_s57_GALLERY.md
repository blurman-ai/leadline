# #320 — Native S-57 in OpenCPN 5.12.4

The view is centred on 32.972° N, 79.925° W. In [opencpn.png](320_s57/opencpn.png)
both chart files are in the chart bar. At 1:4,900 OpenCPN quilts the finer
advisory cell over the entire visible bend and clips the underlying NOAA chart.
It draws the computed contours solid against the no-data background.

In [opencpn-off.png](320_s57/opencpn-off.png), Hide This Chart excluded the
derived cell. Selecting the NOAA chart key restored its usual portrayal at the
same scale and centre. NOAA's pre-existing dashed contours are visible here.

[opencpn-alias.png](320_s57/opencpn-alias.png) is a diagnostic on the same
native S-57 geometry. The third character of an external filename alias was
changed to L. OpenCPN then drew both cells in one view, with the computed
contours still solid. The alias is outside the marine ENC naming rule and is
not part of the export. See the [ticket](../backlog/completed/320_advisory_s57_contour_export.md).
