# 282 — Beds of channels move depths kilometres away

- Stage: 4
- Module: SURFACE
- Complexity: medium
- Filed: 2026-12-26 (seen in #281)
- Relates: #258, #262, #267, #280

On US5AK1NB the surface with the beds and the one without them differ far from every bed that could tell why. South of the island, at (7175, 5759), the product has 110.4 m and the surface without beds 102.3 m.

| Surface against the one without beds | Nodes that differ by > 0.1 m | > 1 m | Greatest |
|---|---|---|---|
| all 16 beds (product) | 302 | 94 | 8.07 m |
| all beds, `referToBeds` (#262) left out | 70 | 3 | 1.24 m |
| only the bed at (7627, 8030), the one nearest to the place | 8 | 0 | 0.39 m |

- The triangles there are the same in both. Of 22,459 common nodes only those beside beds change their triangles.
- `referToBeds` raises the charted depth of 99 nodes by up to 3.3 m; the greatest are at the entrance, round (5000, 2455), 4 km away. None of the raised nodes with the greatest change is near the island.
- Two runs of one binary give the same bytes, so it is no chance.
- 0.70 km² of 71.6 km² change by more than 0.1 m, 0.46 km² of them round the island.

Not known: why a small change at one end moves the answer at the other by 8 m. Between the two depths there the chart tells little; the solution may have two states that lie close.

**Done when** the cause is found, and a change of input at one place changes the surface only as far as the chart leaves it free there, or the reach is explained and bounded by a test.
