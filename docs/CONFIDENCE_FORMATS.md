# Confidence in the outputs (#257)

Every output carries the same two things for a place: a number `C` in `(0, 1]` and an evidence class. What they mean and how they are made: GLOSSARY, "Confidence field" and "Evidence class".
They say what the depth rests on, not how safe the place is.

| class | integer | string |
|---|---|---|
| assumed | 0 | `assumed` |
| bounded | 1 | `bounded` |
| measured | 2 | `measured` |
| land | 3 | `land` |

The number has a third of the scale for each class: assumed below 1/3 (`kBoundedConfidence`), bounded below 2/3 (`kSureConfidence`), measured from there. It is never outside the third of its class, also after rounding to six digits.
On the map: green measured, "charted data right here"; amber bounded, "limited from both sides by charted data"; red "assumed". Inside bounded and assumed the number falls with the distance to charted data relative to the local gap
between them. On hidden soundings green and amber did not differ in error relative to the contour interval: the layer promises no accuracy. Land has `C = 0.001` and class 3 and is on no scale.

| output | per isobath segment | per vertex | per face |
|---|---|---|---|
| `.iso`, `ISO2` | columns 5 to 7 of a segment row: mean, minimum, class as integer | | |
| GeoJSON (`leadline export`, web client) | `mean_confidence`, `min_confidence`, `evidence` as string | | |
| FlatGeobuf | columns `confidence` (mean), `min_confidence`, `evidence` as string | | |
| GLB (`leadline export`, web client) | | `_CONFIDENCE`, `_EVIDENCE`, `_SUPPORT` | glTF has no attribute per triangle: `extras.faceConfidence` and `extras.faceEvidence` name two accessors, `extras.evidenceClasses` the classes in order |
| VTK (`vtk-export`), of `z_naive` | | `POINT_DATA` scalars `confidence`, `evidence` | `CELL_DATA` scalars `confidence`, `evidence` |
| service worker, `/recompute` (JSON) | `_CONFIDENCE` (mean), `_MIN_CONFIDENCE`, `_EVIDENCE` of a line primitive | `_CONFIDENCE`, `_EVIDENCE` | `_FACE_CONFIDENCE`, `_FACE_EVIDENCE` |

- `_SUPPORT` (#315) is a number without classes: `exp(-(d / W)^2)`, d the distance to the nearest charted sounding or isobath of the same water, W the one
  reference width of the chart. It is 1 on every charted depth and has no step where a class ends. Colour a continuous map by it, never by `_CONFIDENCE`,
  whose thirds jump. It says how near the data are, not how good the depth is; the class still decides what is called measured.
- A segment has five samples: minimum of the number, the weakest class, and the mean, which is held under the top of that class.
- A vertex has the least value of the water faces around it, each judged from its own side. A face has the value at its centroid. Colour a face by its own value.
- Readers of `ISO2` written before #257 find six numbers in a row and no class; the seventh column is an addition.
- GeoJSON and FlatGeobuf round to six digits and to 32 bits; `.iso` holds the full double.
