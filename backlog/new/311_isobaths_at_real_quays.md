# 311 — Isobaths at real quays: no bundles and no zigzags

- Stage: 2 / 4
- Module: isobaths at walls; `tension_surface`, contouring.
- Depends on: none. #264 is on `master`.
- Complexity: hard.
- Filed: 2026-12-30. Split from #264 by the author: DECISIONS 2026-12-30.

## What is left

#264 made a quay a vertical wall with the full depth right against it. One acceptance box stayed open and is the
whole of this ticket:

- [ ] Isobaths come up to the wall or run along it: no bundle and no zigzag at RU5NTL01 and 8T62B201.

## Where it stands

From [the #264 report](../../reports/264_VERTICAL_QUAYS.md):

- Contours now reach the quays: exported segment endpoints at the typed quays went from 0 to 362 in RU5NTL01 and from
  0 to 441 in 8T62B201.
- The port crop of RU5NTL01 still has close parallel lines and hooks at the quay.
- The strongest corner in the 8T62B201 crop exists before the change too; other corners remain near the quay.
- A diagnostic that averaged adjacent sounding depths was tried and did not change the product.

## Done when

- [ ] The two crops named in the report show no bundle and no zigzag at the quays, judged by the author on matched
      before and after pictures in `gates/`.
- [ ] A count that can fail: bundles and zigzags at typed quays on both charts, before and after, with the rule that
      defines each.
- [ ] Charted soundings and isobaths exact; the tests of #264 stay green.
- [ ] The cause is named: which step makes the bundle and which the hook (mesh at the wall, the solve, or the slicing).
