# 258 — Channel bed: the line runs along the middle, soundings shape the cross-section

> **Closed 2026-12-25: in the product, on by default.** Each channel of #255 gets a line along its middle where a triangle edge would join its walls, with an estimated, soft depth.
> Edges from wall to wall on ten charts: 1335 -> 4 (2 on US5BALAF, 2 on RU5NTL01). Hidden soundings are met better on eight of ten charts; hold-out gate MET against the plain TIN,
> level with the old product. Decision and rollback: `DECISIONS.md`, 2026-12-25. Evidence: [ledger](../claude/258/LEDGER.md), [gate](../claude/258/holdout/).
>
> **Not met, left open here on purpose:** the four edges above; triangles with all corners on one wall in coves and bends (rule 2, up to 2.9 % of the channel area). Hidden soundings are not scored apart
> for middle and bank in the final version. GR4APP12 has a bed of 71 m near a sounding of 55 m; AU5HAS01 has a small gap in the bed near a sounding of 3.6 m; large charts take up to twice as long.
>
> **Reproduce:** `leadline densify CHART` with and without `--tension-no-channel-beds`; gate: `backlog/claude/258/holdout_gate.sh`.

- Stage: 4
- Module: GEOMORPH / INTERPOLATE
- Complexity: hard
- Filed: 2026-12-24 (author)
- Depends on: #255 (channel object), its review
- Relates: #118 (axis), #254 (line rule), #257 (confidence)
- Replaces items 3 and 4 of the work split of #255. That text ("the axis passes the soundings", bed "between their depths") is wrong.

## Author decision (2026-12-24)

Soundings do not always stand at the deepest place. The bed of a channel runs roughly along the middle between its walls, not from sounding to sounding.

**Main requirement (author, 2026-12-24): no triangle edge may shoot across the channel from one wall to the other.** Such an edge lies at the level of the walls
and is a dam that no one measured. It is certainly unrealistic, whatever the depths are. On AU5HIN01 this is why half of the samples along the middle lie at exactly 0 m.

As a check on the mesh, exact, no tolerance:
1. Inside a #255 channel no edge joins the two walls.
2. Inside a channel no triangle has all three corners on walls (this also covers a short cut along one wall in a bend).
Exceptions only where the channel ends (closed head, mouth) and at a real charted wall or isobath across it; each one is counted and listed.

A way to get 1 by construction: put the middle line into the triangulation as a chain of constrained edges. No edge can cross it, so none can join the walls. Only its
place in the plan is constrained; its depths stay soft. 2 needs nodes on the line close enough to each other for the local width, or an edge swap.

## One idea behind channel and thalweg (author, 2026-12-24)

Channel and thalweg are relatives: a channel is a line, open to deeper water at both ends; a thalweg is a ray, it starts at a head and is open at one end.
In both cases the task is the same: **find the passage to the next deep place. That passage is the bed**, and no dam may stand in it.

- One routine for both: from a deep place (or a head) through the water between the walls to the next deeper place; the middle line gives the way in plan.
- It covers the end rule of #254 (go on until the first triangle with depth) and the river of #118, whose axis stops half-way.
- Limits: the way stays inside one water between walls, it does not join pits across a bank; and a sill that a sounding near the middle shows stays: no dam does not
  mean no sill.
- Look first at what is published for the same task on land: breaching of depressions along least-cost paths, Priority-Flood (the project has routing with breach, 027/081).

## Evidence (AU5HIN01 river, channel 0 of #255, 26 soundings inside)

Offset = |distance to one bank - distance to the other| / their sum; 0 = middle, 1 = at the bank.

| Soundings | n | mean depth |
|---|---|---|
| near the middle (offset up to 0.4) | 18 | 3.7 m |
| near a bank (offset above 0.5) | 8 | 2.1 m |

Depth and offset correlate with -0.66. A line drawn through every sounding would swing from bank to bank and rise to 1.0 m at (1454,1456) and
1.4 m at (1926,1480), where the sounding only says how deep it is 4 m and 8 m from the bank. That would be a sill nobody measured.
Script: compare each sounding with the two banks of `scratch/255/out/AU5HIN01.pairs`.

## Question

What bed do the walls and the soundings support, when each sounding is read at its own place in the cross-section?

## Work

1. Published methods first: river bathymetry in channel-fitted coordinates (along / across; Merwade et al. 2006 and what cites it), cross-section shapes,
   thalweg shift towards the outer bank in bends, medial axis as the first guess. Mark what is ours.
2. Line: the middle between the walls (medial axis of the #255 water, #118 machinery). It may leave the middle where deeper soundings or nested isobaths show it, or
   in bends if a cited rule says so. It never has to pass a sounding.
3. Cross-section: 0 at the wall level, deepest near the line. A sounding fixes the depth at its own offset. What it says about the middle follows from the section shape.
4. Along the channel: smooth from section to section. No monotone descent assumed; a sill or a pool only where soundings near the middle show one.
5. The middle may then be deeper than the nearest sounding. That is an estimate: soft, never held fixed, marked as assumed for #257, and limited by the chart: not
   beyond the next charted level when no isobath of that level is drawn inside. Report how often it is deeper than the neighbouring soundings and by how much.
6. The surface passes through every sounding exactly, side soundings included.

## Definition of Done

- [ ] Wall-to-wall edges and all-wall triangles inside channels: counted before, 0 after, on AU5HIN01 and on every chart of the corpus; exceptions listed.
  A test that fails when one such edge is left, also after every later insertion, swap or relaxation step.
- [ ] AU5HIN01 river: one continuous bed from head to sea, no string of pits; picture of the plan, the long profile and three cross-sections for the author.
- [ ] Hidden soundings, scored apart for near-middle and near-bank ones, against the product and against a line through the soundings (the rejected rule) as control.
- [ ] Too deep and too shallow errors reported separately; a hidden sounding made much deeper than charted is the dangerous case, worst places looked at.
- [ ] Constructed scenes: straight, bend, soundings only at one bank, shoal in the middle, real sill shown by a middle sounding, side pool, no sounding at all.
- [ ] Product default unchanged without #161. `scripts/check.sh` green.

## Do NOT

No edge from wall to wall. No line forced through soundings. No fixed computed depths. No per-chart constants. No DRGARE/FAIRWY as truth.
