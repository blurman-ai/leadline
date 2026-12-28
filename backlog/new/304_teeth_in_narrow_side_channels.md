# 304 — Teeth in the narrow side channels of US5LMOEE

- Stage: 4
- Module: INTERPOLATE / CHANNEL BEDS
- Complexity: medium
- Filed: 2026-12-28, left over from #303
- Relates: #303, #258, #265, #288

After #303 the wide channel is clean. In the narrow side channel at x 6200-6400, y 4600-5500 the sides still show teeth; they were there
before #303 as well. In the ends and narrow places of other channels 13 bed vertices have a computed neighbour more than 1 cm deeper than
they are, 8 more than 5 cm, 2 more than 20 cm; the worst is 0.42 m at (379, 4343).

## Acceptance

- [ ] The cause is shown on sections and mesh vertices, not on the light. A bed that rightly grows deeper along its line is no defect.
- [ ] A general repair with a test that fails before it; rules C1, C2, S5, I1 before and after.
- [ ] The wide channel of #303 stays as it is (its tests and the matched frame).
