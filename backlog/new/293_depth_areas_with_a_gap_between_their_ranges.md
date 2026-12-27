# 293 — Neighbouring depth areas whose ranges do not meet

- Stage: 2 / 4
- Module: CDT INPUT / INTERPOLATE
- Complexity: medium
- Filed: 2026-12-26 (author, from #292)
- Relates: #292, #270, #263

Two depth areas share a border, but their ranges have a gap: 0–5.4 m beside 9.1–18.2 m, or drying ground
(-2.6–0 m) beside 5.4–9.1 m. Rule D4 restores an isobath only where the ranges meet in one value, so it says nothing
here. The sea floor is continuous, so every level inside the gap runs along this border: the floor is steep there and
several isobaths lie on one another in print.

**To find out first:**
1. How often it occurs on the corpus, by pairs of ranges and by length; beside the shore and in open water.
2. What it is each time: a steep slope, a wall or quay, a dredged edge, a border of two surveys (compare `M_QUAL`), an
   error of the chart. Look at maps, not only at counts.
3. Ranges that overlap (0–9.1 m beside 5.4–18.2 m) are a third case. Count them too.

**To decide by the author:** what depth the border holds, and how the isobaths in the gap are drawn. They may touch
one another, but may not cross.

**Material:** the exact case of an isobath that ends on a shallower line is on branch `t/292-isobath-ends-on-shore`
(`2289021b`): a second line on the water side at a small distance that follows the chart scale.

**Done when** the counts are in this ticket, the rule is decided, and a synthetic scene for each kind has its test.
