# 315 — Confidence without steps between its zones

- Stage: 4
- Module: GEOMORPH / EXPORT
- Complexity: low
- Filed and completed: 2026-12-31 (author: "there is no sharp border there and there cannot be one")
- Relates: #257, #259

## Cause

The number of #257 gives each class a third of the scale and never leaves it, so it jumps by up to a third where a class ends. On a slope, 20 m of
position error make even a charted sounding "assumed": on US5SC1LO 234 of 502 sounding vertices and 73 % of the isobath vertices were red.
The film evened the picture out by averaging, which hid the jump and turned the green away as well.

## Done

- `PlaceConfidence::support`: a Gaussian of the distance to the nearest charted depth on the reference width of the chart. GLB attribute `_SUPPORT`.
- Classes, `_CONFIDENCE`, routes and all depths are as before.
- US5SC1LO: every sounding vertex 1.0; median of the water 0.84; the side creeks near 0.
- Test `confidence_support_is_one_on_charted_data_and_has_no_step`: 1 on an isobath that is not "measured", and no step between two lines.

## Web client

- The client gave each face one colour, taken from its class, and the JSON of the service worker and of `/recompute` did not carry the support at all.
- Both now carry `_SUPPORT`. The client interpolates it between the vertices and makes the colour at the pixel, with one legend bar. The transparency of the depth view and the
  section halo had the same steps and use it too. The class stays in the tooltip and the hatching. The GLB saved by the client has `_SUPPORT`.
- Vertices alone are not enough on a naive surface, where each is a charted depth: 49 % of the water of US5SC1LO would look surer by over 0.1 than it is, 32 % by over 0.25.
  `_SUPPORT_MIDPOINTS` (`src/export/support_midpoints.h`) adds points where the line between vertices is off by over 0.05.
- US5SC1LO, water area drawn surer by over 0.1 than the plain distance to the chart's lines and soundings allows: 0.0 % on the naive and on the
  default surface (it needs 34 846 midpoints on 19 408 vertices, and 3671 on 339 770).
- The hatching drew three lines in every triangle. On the fine mesh of the default surface they merged into a dark patch that ended at the class like a border. It is now made in the
  shader, at one distance on the screen.
- The client could not open this chart at all: the 3D view went through all vertices for the bounds of the scene at every vertex. Now once per scene. The page needs 1.2 GB for it.

## Open

- The distance is to data of the same water, so it can still change quickly round a spit.
