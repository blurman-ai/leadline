# 261 — Isobaths in narrow channels

- Stage: 4
- Module: CONTOUR
- Complexity: medium
- Filed: 2026-12-25 (seen while making the demo #259), started 2026-12-25
- Relates: #151 (the mask), #258 (the bed), #263, #264

`landFaceMask` closed every face that touches the shore, if only at one corner. Where the water is one or two faces wide, every face does, and no isobath was written: the creek of US5HPWCM
(5600..6640, 300..1830), 100 m wide with soundings to 5.4 m, had no segment. The bed of #258 was in the surface and did not reach the user.

**Done when**
- [x] A face that only shares a corner or an edge with the shore is water, a face with land inside is land; exact.
- [x] The case the mask was closed for (#151: ends exactly on the shore) keeps working; `isobath_on_land = 0` and `dangling_interior_ends = 0` on the whole corpus.
- [x] Every user of the mask is looked at.
- [x] The largest changes on every chart are drawn and looked at.
- [x] Entry in `DECISIONS.md`. The hold-out gate has nothing to measure: every depth is the same, and its bench slices without the mask.

Evidence: [ledger](../claude/261/LEDGER.md).
