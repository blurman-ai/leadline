# #238 channel axes — gate renders

- `238_channel_axes_us3ec08m.png`: US3EC08M (Band 3), Delaware channel area. Supported axes (blue) follow
  the channel between isobaths; the band is the estimated width.
- `238_channel_axes_gr4app12.png`: GR4APP12. Known defect: in deep open water (top) a straight axis with a
  right-angle turn follows a TIN crease between sparse soundings (interpolation wedge bridged over
  unconstrained sections). Open in #238.

Produced by `tools/plot_channel_axes.py <chart> <out.iso.channels> <png> --window ...` from
`leadline densify` output.
