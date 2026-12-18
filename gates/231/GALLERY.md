# #231 gallery — source isobaths: as charted vs curve through the same vertices

Branch `exp/231-curved-isobaths` only (see the experiment exception under AGENTS.md §2). For the author's
visual review; no decision is implied.

Each image: left — the window as charted (straight segments); middle — the same window with each source
isobath drawn as a centripetal Catmull–Rom curve through its original vertices (orange = straight fallback
where the curve would cross another chart line); right — zoom ×6 at the sharpest source corner of the window
(sub-2 m steps ignored), charted polyline black with its vertices, curve red. Land grey, coast black, quays
magenta, soundings grey dots.

Images are not tracked (`.gitignore`: `gates/**/*.png`). Regenerate: `scripts/research_231_review.sh` (needs `isobath_curve_probe` built with `LEADLINE_BUILD_LABS=ON`).
Windows are picked by `isobath_curve_probe` (`SITE` lines): densest source corners, largest curve bulge,
a charted quay.

| image | chart | site | window |
|---|---|---|---|
| `01_jp44_corners.png` | JP44MONC | densest source corners | 1600 m |
| `02_gr4_corners.png` | GR4APP12 | densest source corners | 1600 m |
| `03_gr3_corners.png` | GR3CFQQK | densest source corners | 1600 m |
| `04_us3_corners.png` | US3EC08M | densest source corners, coarse chart | 4500 m |
| `05_no3_bulge.png` | NO3B1208 | largest curve bulge (130 m), step p50 99 m | 4000 m |
| `06_no5e_corners.png` | NO5E1209 | densest source corners, dense chart | 500 m |
| `07_no5e_quay.png` | NO5E1209 | harbour with quays, one fallback | 600 m |
| `08_gr5q8_quay.png` | GR5QQK08 | harbour quay | 600 m |
| `09_jp54j_quay.png` | JP54NC8J | harbour quay | 800 m |
| `10_no5d_quay.png` | NO5D1311 | harbour quay | 800 m |

Not drawn here: the coastline as a curve (only contour levels > 0 are curved), and soundings on the wrong
side of a curved level.
