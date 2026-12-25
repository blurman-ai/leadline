# 261 / 262 — ledger

## 2026-12-25 — #261: who used the closed mask, and what is drawn now

**Why the mask was closed (#151, `81ca084`).** First because point samples missed islands inside one face; the overlap test cured that. It was closed (touch counts) so that no isobath ends exactly on
the shore: the ray cast of the checker answers at random for a rounded point on a land edge. The new checker asks the face: a segment of a face without land inside is not on land. It takes the exact
mask from the chart itself, not from the slicer. Test: `isobath_that_ends_on_the_shore_is_not_on_land`.

**The masks now** (`src/land_mask.h`):

| Mask | A face is closed if | Users |
|---|---|---|
| `landFaceMask` | land enters its interior (separating lines, `orient2d` only; else its centroid times three, ray cast in integers) | the checker |
| `isobathFaceMask` | the same, or a corner is on a quay, or it lies past the end of the data | slicing, `tension_recompute`, slices of the insertion lab |
| `shoreFaceMask` | it touches the shore: the old meaning | relaxation, seeding, routing |

- **Relaxation** keeps the old mask. Open, it couples the free nodes to the shore. Hidden soundings (13 charts, every 8th in turn), mean error closed -> open: worse on 8T62B201 (1.610 -> 1.752 m,
  n 2079), NO5D1211 (2.871 -> 3.271, n 235), RU5NTL01 (2.109 -> 2.192, n 914) and US5VA1VF (0.935 -> 0.959, n 52); within 0.01 m on the other nine. The first version of this line had other
  numbers: the script took soundings of equal depth for one.
- **Seeding** keeps the old mask. Open, it puts nodes between the bed and the shore and the isobaths of the creek get teeth.
- **Routing** keeps the old mask, so no route comes closer to the shore than before. It must not take the mask of the build, which is the one for isobaths.
- So every depth of the product is the same as before; only isobaths are added or taken away.

**What the maps showed and the counts did not**

| Seen | Cause | Now |
|---|---|---|
| fans of isobaths outside the chart (NO5E1209, JP54NC8H/J, US3EC08M), some new, most old | the hull of the triangulation is wider than the data | closed past the end of the data |
| 8T62BD06 lost all its isobaths by that rule | an inland chart, 1141 of 2012 soundings lie in no depth area | the areas count only if they hold every sounding: true on all 29 sea charts, false on both inland ones |
| breaks in open water, RU5NTL01 (6700, 7200), US5BALAD (300, 7200) | single areas are missing in the conversion | only what is connected to the rim is past the data |
| bundles of isobaths along quays, RU5NTL01 | a quay vertex holds the height of its top | faces of a quay stay closed, #264 |
| gaps in the creek, US5HPWCM (6180, 1590) | shore without a coastline | #263 |

S-57 App. B.1 (ENC product specification), group 1: the areas of depth, land and the like cover all data of a cell and do not overlap. That is the source of the rule for the end of the data; that it is
believed only where the soundings confirm it, and from the rim only, is ours.

**Segments of the product** (default settings): US5HPWCM 4058 -> 6581 (creek 0 -> about 6000 at 0.5 m), GR4APP12 361917 -> 569524, GR5V6K03 174952 -> 249374, NO5D1211 54595 -> 68083,
JP34NC8G 257720 -> 358180, US5VA1WE 3336 -> 5548. `dangling_interior_ends` and `isobath_on_land` are 0 on all 32 charts of the corpus.
