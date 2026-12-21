# 240 — Straight channel axis with a right-angle turn in deep water on GR4APP12

> **Parked 2026-12-21 (product push): low-priority GR4APP12 deep-water channel-axis check; revisit after v1 product milestones ship.**

- Stage: 4 product surface (landform track)
- Module: `src/geomorph/channel_axes.*` (#238 detector)
- Depends on: #238 (detector shipped as `densify` output `<out>.iso.channels`)
- Filed: 2026-12-21 at the author's request (low priority; may be a real small channel)
- Complexity: medium

## Question

On `data-local/crossband_typed_194/GR4APP12.chart` the detector emits a straight supported axis with a
right-angle turn in deep open water, roughly x 6,400–11,000 m, y 26,500–30,000 m (chart world m); see
`gates/238_channel_axes_gr4app12.png` (top left). Is it a real small channel, or a TIN crease between
sparse soundings bridged over unconstrained sections (interpolation wedge)?

## What a useful answer decides

Whether the axis stays. If it is an artefact, fix the class of failure, not this chart. Suspected
cause, not a requirement: the unconstrained-gap bridge length is 2 x the tile's median sounding
spacing, which is long in sparse deep water. Check against an independent source for this area, such
as a finer chart or public bathymetry.

Reproduce: `leadline densify GR4APP12.chart out.iso`, then
`tools/plot_channel_axes.py GR4APP12.chart out.iso.channels out.png --window 0 25000 5000 30000`.
