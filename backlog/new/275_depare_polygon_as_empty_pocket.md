# 275 — Use empty DEPARE polygons directly as closed pockets (#270 follow-up)

- Stage: 4
- Module: INTERPOLATE
- Complexity: medium
- Filed: 2026-12-26 (from #270 review 2)
- Relates: #270, #262

Review 2 of `#270` rejected edge stitching (`addDepareClosuresForOpenEnds`) because it risked joining foreign lines and had no effect on `hollow_inLine > 1 m` (24 -> 24). Edge stitching was removed; `#270` keeps closed contour rings only.

A 31-chart side-script count found 8 840 total `DEPARE` polygons and 1 749 with `zmin > 0`, `zmax > zmin`, and no interior soundings (most are inter-contour strips or already-closed rings). When edge stitching was tried in `be9213df`, product code reported `closed_hollows` 75 -> 149 and `closed_shoals` 36 -> 58, but `closed_contradictions` jumped 22 -> 79 and `hollow_inLine > 1 m` stayed 24 -> 24.

**Done when** empty single-boundary `DEPARE` pockets are queried via exact point-in-polygon (`depare_index`, keeping soundings stronger per `#262`), tested against a scene that fails without it, and checked for zero false contradictions on the 31-chart corpus.
