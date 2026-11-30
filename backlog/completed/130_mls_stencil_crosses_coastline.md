# 130 — The MLS stencil eats land across the coastline

**Status:** new · **Found by:** #125's per-cell worst-vs-naive probe, 2026-07-17 · **Owner:** —

## 1. What was measured (not a hypothesis — a located defect)

#125 partitioned v2 into 5×5 cells and tested every estimator at the node where naive is worst in each
cell. Geo(mls) won 23/25. **The only 2 cells it lost are both in the Dean nearshore sounding-free
strip** — (0,1)@(198,200) and (1,1)@(398,200), truth 3.85 m, 130 m seaward of the shoreline
(`coastY=70`). The mechanism is fully visible in the #122 microscope's stencil dump:

```
$ point_lab v2 --at 198 200
ctx: flat=no wall=no | naive=3.72 geo=4.39 hss=3.88(ok) TRUTH=3.85 | strip[2.0,5.0] hLocal=98m
  corner v=50    w=0.50  ring=24  range=[  0.00,  6.31]  fit=3.82  -> wants +0.10, adds +0.051
  corner v=130   w=0.39  ring=42  range=[ -7.00,  6.31]  fit=5.44  -> wants +1.72, adds +0.671
  corner v=143   w=0.11  ring=40  range=[  0.00, 10.00]  fit=3.22  -> wants -0.50, adds -0.052
```

- Naive is near-exact there (**−0.13 m**): Dean's convex `y^(2/3)` is nearly linear across the 2→5 m strip.
- Geo(mls) breaks it (**+0.54 m**): face corner **v=130's k-ring reaches across the coastline into the
  backshore** — `range=[-7.00, …]`, and −7.00 m is exactly the backshore top (`landSlope=0.10 ×
  coastY=70`, `seabed_verif.h`). Land elevations pull v=130's fit to **5.44** against a local truth of
  3.85; at weight 0.39 that drags the water surface down 0.54 m.

Arithmetic cross-check from the scene params alone: Dean `0.15·(200−70)^(2/3) = 3.849` = the reported
truth exactly; land at `y=0` is `70×0.10 = 7.0` above datum = the `−7.00` stencil floor. Both confirm the
reading independently of the tool.

## 2. Why it happens

[aniso_estimator.h](../../src/interpolate/aniso_estimator.h) `kRingNodes(..., bool blockWalls)` blocks
**wall** edges only — "for DEPTH estimation stencil must not jump across break (054/§59)". The coastline
is a **constrained level-0 contour**, not a wall (`point_lab` reports `wall=no` on this face). So the
stencil walks straight through the shoreline and fits water against land in the same neighbourhood.

The wall case and this case are the same class of error — a stencil straddling a discontinuity the chart
explicitly draws — but only walls are fenced today.

## 3. Why it matters beyond this fixture

Almost every real chart has a coast (that is why the author added one to v2 on 2026-07-12). Any nearshore
node whose stencil is within k hops of the shoreline is exposed. This is memory
`case1-estimator-status` ("geo smooths features") in its sharpest, locatable form — and unlike the
generic smoothing complaint, this one has an exact address and an exact cause.

## 4. Suspected shape of the fix (NOT a decision — measure first)

Candidates, cheapest first. **Do not implement before the промер below can score them:**
- Extend the existing barrier: block the stencil at the **level-0 / coastline constraint** the same way
  walls are blocked (smallest diff; reuses the fenced-BFS that already exists).
- Block at the **land/water sign change** (depth ≤ 0 nodes are not valid support for a water fit).
- Weight-down rather than fence (softer, but adds a knob — prefer a fence if it measures the same).

Open question the промер must answer: does fencing the coastline **regress** anything? The wall fence
exists because breaks matter; a coastline fence could starve genuinely thin nearshore stencils.
Memory `question-guards-before-removing` applies in reverse here — name what a NEW guard costs.

## 5. Промер (the task is under-specified without it)

- **The two known-bad nodes** are the direct eye: `point_lab v2 --at 198 200` and `--at 398 200` must show
  geo's error shrink from **+0.54 / +0.69** toward naive's **−0.13 / −0.15** — and the stencil dump must
  stop reporting `range=[-7.00, …]` on v=130.
- **The regression guard is the whole-field one**: `worst_cell v2 5 5` must keep **≥23/25** (it is 23/25
  today) and no cell's geo error may grow. This is the worst-case bar, not an average
  (memory `worst-case-not-average`).
- **A new invariant test** in `tests/aniso_estimator_test.cpp`: on a scene with a coastline, no node in a
  water face's k-ring stencil has depth ≤ 0. That is the assertion the fix exists to guarantee.
- Real-chart check before "done" (memory `verify-on-real-data`): `case1_cv` on the real chart, since real
  coasts are where this actually bites.

## 6. Scope

Estimator-internal. Do NOT touch the fixture (v2's coast is correct and is what exposed this), the
#125 probe, or the case1 composite. The separate case1 gap #125 found (case1/hss worse than naive at
cell (3,0), shoal/bridge guard failing to veto) is a **different** task — do not merge them.


## Verdict (2026-11-30 — FOLDED into #147)

CLOSED (folded). Fencing water-side neighborhood walks and stencils at the level-0 coastline / land
(`z <= 0`) boundary — together with the located `v2 (198, 200)` / `(398, 200)` check — is absorbed
into **#147** (`backlog/new/147_sounding_aware_elastic_strip_relaxation.md`). Moved to
`backlog/completed/` as the root-cause reference.
