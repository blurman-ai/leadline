# Confidence in the outputs (#257)

Every output carries the same two things for a place: a number `C` in `(0, 1]` and an evidence class. What they mean and how they are made: GLOSSARY, "Confidence field" and "Evidence class".
They say how well the chart supports the depth, not how safe the place is.

| class | integer | string |
|---|---|---|
| assumed | 0 | `assumed` |
| bounded | 1 | `bounded` |
| measured | 2 | `measured` |
| land | 3 | `land` |

Bands of the map: green from 2/3 (`kSureConfidence`), amber from 1/3, red below. Assumed ground is always below 2/3. The reverse does not hold: a measured or bounded place can be amber or red, because the
class tells what the depth rests on and the number how far it may be off. Land has `C = 0.001` and is on no scale.

| output | per isobath segment | per vertex | per face |
|---|---|---|---|
| `.iso`, `ISO2` | columns 5 to 7 of a segment row: mean, minimum, class as integer | | |
| GeoJSON (`leadline export`, web client) | `mean_confidence`, `min_confidence`, `evidence` as string | | |
| FlatGeobuf | columns `confidence` (mean), `min_confidence`, `evidence` as string | | |
| GLB (`leadline export`, web client) | | `_CONFIDENCE`, `_EVIDENCE` | glTF has no attribute per triangle: `extras.faceConfidence` and `extras.faceEvidence` name two accessors, `extras.evidenceClasses` the classes in order |
| VTK | | | cell scalars `confidence`, `evidence` |
| service worker, `/recompute` (JSON) | `_CONFIDENCE` (mean), `_MIN_CONFIDENCE`, `_EVIDENCE` of a line primitive | `_CONFIDENCE`, `_EVIDENCE` | `_FACE_CONFIDENCE`, `_FACE_EVIDENCE` |

- A segment has five samples: mean and minimum of the number, the weakest class.
- A vertex has the least value of the water faces around it, each judged from its own side. A face has the value at its centroid. Colour a face by its own value.
- Readers of `ISO2` written before #257 find six numbers in a row and no class; the seventh column is an addition.
- GeoJSON and FlatGeobuf round to six digits and to 32 bits; `.iso` holds the full double.
