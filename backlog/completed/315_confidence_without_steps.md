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

## Open

- The web client still colours by class. It should take `_SUPPORT` for the coloured layer and keep the class for the legend and the hatching.
- The distance is to data of the same water, so it can still change quickly round a spit.
