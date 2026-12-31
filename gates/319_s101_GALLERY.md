# #319 — S-101 contour overlay

[overlay.png](319_s101/overlay.png) shows charted NOAA US5SC1LO contours in
rust and independently decoded computed contours in blue. Opacity follows
minimum model confidence. The left frame shows the whole computed extent
and the right frame shows bends in the Cooper River. It is advisory.

The [ticket](../backlog/completed/319_isobaths_as_s101_and_s57.md) gives the
readback and render commands and explains the S-158 findings.

[viewer.png](319_s101/viewer.png) is the EncDotNet.S100 0.33.0 Part 9
render of the derived S-101 cell over NOAA US5SC1LO after converting NOAA
with the same program. The approximate curves are dashed. In
[viewer-off.png](319_s101/viewer-off.png) the second layer is unloaded and
42,927 pixels differ in an otherwise fixed 1150 × 1010 view. The mixed
S-57/S-101 composite in this version was identical to NOAA alone.
