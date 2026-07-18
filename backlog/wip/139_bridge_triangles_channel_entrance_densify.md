# 139 — Bridge triangles at the channel entrance: densify the TIN where faces span the dredged cut

- Complexity: medium — the error is in TIN topology, not a z-rule: detect rim-faces that bridge the dredged cut (info is on the chart — isobaths crowd at the mouth) and densify there via CDT insertion; v2 flat/channel scoreboard промер (7589 nodes). New topology detection + insertion, spec'd.

**Status:** new · **Author decision:** 2026-07-17 ("беру bridge-треугольники (данные указывают
туда)" — chosen over the ct curvature-gate after #131's ceiling analysis) · **Owner:** Opus
(research; spec + acceptance Fable per docs/RESEARCH_LOOP.md) · **Blocked by:** nothing ·
**Population:** v2 flat+channel scoreboard categories (7589 of 160801 stride-1 nodes).

## 1. Context and goal (all numbers measured 2026-07-17/18, invocations given)

#131's scoreboard (v2 stride 1) localized the LARGEST remaining error to two categories no
depth estimator touches: **flat 1.313 m / channel 0.982 m mean|err| — together 14.7% of total
field error on 4.7% of nodes** — while a PERFECT category-gated ct moves the whole field only
−1.25%. The error is not in any z-rule; it is in the TIN topology at the **channel entrance**.

Mechanism, seen with the profile eye (`case1_profile v2 70 540 670 4` across the cut and
`case1_profile v2 605 20 200 6 --axis y` along the axis):

- The dredged bed (truth = projectDepth 12.0, horizontal) meets the coast at y≈70. The chart
  DOES carry the entrance: the 2/5/10 m isobaths crowd into y∈[68,70] at the mouth and deflect
  around the cut — the information is on the chart.
- But the TIN's nodes there are all RIM nodes (10 m and shallower) plus backshore land nodes
  (one face corner at −7.0 m, x=650): coarse generalized contours put nodes every ~30 m
  along-contour, and the cut is ~80 m wide → faces **bridge** rim→rim and rim→shore.
  On the axis cut, the first bed-depth node its faces meet is the sounding at y=120
  (`V 120.0 12.000`) — population: faces crossed by the x=605 cut; whether an off-axis bed
  node exists anywhere in y∈[70,120] is exactly what L0's enumeration must establish.
- Result: west of the rim naive reads a flat **10.000 vs truth 12.000** (route 'f'); over the
  mouth naive reads **4.81 vs truth 12.0** at x=604 — the field-worst **−7.28 @(605,70)**
  (== `worst_cell v2 5 5` cell(3,0)). Along the axis naive is 5.79→11.1 over y∈[74,110].
- ALL estimators ≥ naive here (scoreboard: flat ct 1.293, best, −1.5%): a z-rule evaluated on a
  face whose corners know nothing of the bed cannot recover the bed. `faceEscapesStrip`
  (#123) already *defends* here (bridge → fall back to naive); this task is the *offensive*
  move: give the TIN bed nodes so there is nothing to bridge.

This is the product thesis itself (BRIEF: densify isobaths BETWEEN charted contours so the TIN
reads channels) — N→N+1 insertion, z chosen from chart evidence, originals untouched.

## 2. Glossary

- **bridge face** — a triangle whose corners violate the between-[l1,l2] one-strip premise
  (`faceEscapesStrip`, [src/validate/point_probe.cpp](../../src/validate/point_probe.cpp));
  route char 'x' in `case1_profile`. At the entrance: corners on the 2/5/10 rims + land.
- **entrance strip** — v2 region where the dredged bed exists but no TIN node samples it:
  axis(y)±bedHalfWidth for y∈[coastY≈70, first bed node y≈120]. Analytic axis =
  `verifChannelAxisX(p, y)`, bed = axis±40, projectDepth 12 (`src/seabed_verif.h`).
- **insertProbe** — lab one-point insertion + local re-read
  ([src/validate/point_probe.h](../../src/validate/point_probe.h):170, #122); the canonical
  N→N+1 product move, already deterministic.
- **CAT axis / skeleton** — Voronoi/chordal medial axis of the bounding contours
  (`contourSkeleton`, [src/geomorph/skeleton.h](../../src/geomorph/skeleton.h), #083 part A,
  Thibault–Gold 2000 — cited in ALGO_WIKI); #120 = its pocket-boundary upgrade (open).
- **scoreboard** — `geo_scoreboard v2 1` per-category table (#131, completed).

## 3. What an inserted bed point may KNOW (chart-only; clean-room)

Truth is held out. The chart evidence available to choose (x,y) and z:

1. **Placement (x,y):** the medial axis of the two rim contours = #083's cited skeleton (works
   from contour shape alone), restricted to the entrance pocket (#120's subject). A cheap v2
   lab stand-in: the rim-pair midline. The spec does NOT fix which — rung L2 measures both.
2. **Depth z:** the deepest bracketing rung says only "≥10" between the 10 m rims. The bed
   LEVEL comes from the axis soundings deeper in the channel (12,12,… — chart features),
   extended along the recovered axis into the entrance. Public grounding: skeleton depth
   assignment between bounding contours (Thibault–Gold 2000, ALGO_WIKI "Thalweg by contour
   skeleton"), + dredged-area maintained-depth semantics (S-57 DRVAL1/DRVAL2 — the *kind* of
   knowledge a dredged channel carries; our fixture encodes it as equal axis soundings), +
   author canon: thalweg is BUILT on the flat, endpoint-anchored to the nearest
   isobath/sounding ([[thalweg-on-flat-no-crossing]]).
3. **Bracket legality:** between two SAME-level rims (10|10) the strip is a case-2 pocket —
   chart constraint is one-sided (≥10), so z=12 from sounding evidence is chart-consistent.
   The scoreboard's bracketViol column must stay 0 — that IS the promер for this claim.
4. Inserted z is a free DOF over the pinned originals ([[inserted-points-on-elastic]], #136):
   if a later relaxation moves it, that is legal by design. This task picks the INITIAL z from
   the evidence above; #136 owns the relaxation question — do not merge them.

## 4. Ladder (RESEARCH_LOOP; each rung gates the next)

- **L0 characterize (instrument, keepable):** `tools/bridge_audit.cpp` — enumerate bridge
  faces (`faceEscapesStrip` over all faces) + per-face: corner depths, span, whether any
  corner is a bed node, truth mean|err| owned (v2 only). Prints counts per scoreboard
  category. Numbers only (canon #100). *Промер:* its entrance-region error total re-derives
  the scoreboard's flat+channel share (≈14.7%) — two eyes, one number.
- **L1 lab intervention (v2):** batch-insert K bed points along the recovered axis through
  the entrance strip (strictly inside faces; K from along-axis node spacing ≈ contour node
  spacing ~30 m → expect K≈2–5), z per §3.2; rebuild the aniso field once after the batch
  (deterministic); re-run `geo_scoreboard v2 1` + both profile cuts on the modified scene.
- **L2 placement A/B:** rim-midline vs `contourSkeleton` axis — compare L1 metrics; verdict
  names both numbers.
- **L3 completeness:** `worst_cell v2 5 5` (field worst must move off (605,70)) and
  `case1_field v2 2` (flat bucket n=348 naive 1.4302 → re-measure; no other bucket regresses).
- **L4 real chart:** run bridge_audit on `data/enc/US409860` (has dredged channels, #133 reads
  it 1:1) — does the phenomenon EXIST there (bridge-face count along channel features)? No
  truth → counts only; decides whether production integration is worth a task.

## 5. DoD (quantifiers intact) and kill criteria

- **DoD:** on v2 stride 1 after insertion: flat AND channel mean|err| each **< 0.5 m** (from
  1.313/0.982); **every** other category row Δmean|err| ≤ +0.02; bracketViol == 0 in all
  rows/columns; consistency invariant intact (all original nodes bit-identical — insertion
  only adds); deterministic (double run byte-identical); L0 instrument + its промер committed.
- **Kill / escalate to author:** (a) if hitting the DoD requires MOVING an original node —
  stop (v2-relax is not licensed for this task); (b) if the recovered axis disagrees with the
  analytic axis by > bedHalfWidth anywhere in the strip — the placement method is wrong, stop
  and report, do not hand-tune; (c) if no chart-only z rule reaches flat < 0.9 (i.e. beats
  the flat-10 plateau by less than half the gap) — record the negative with the WHY trace and
  close honestly (a recorded negative is a step, not an exit).

## 6. Guardrails

- **Lab only** (RESEARCH_LOOP rung 2): production stage4/densify untouched; /view via a probe
  layer `surface/bridge139`, never z_geomorph.
- New points go **strictly inside faces** — and are NEVER constrained edges
  ([[constraints-are-chart-features-only]]); no snap-rounding needed (grid coords).
- No raster anywhere; the axis/skeleton is TIN/contour geometry (TIN-only constraint).
- #130 contamination: the entrance is ALSO where the MLS stencil eats land — do not attribute
  mls numbers here to the insertion; judge on naive/ct/case1 columns (mls is dead anyway,
  scoreboard finding 5).
- Category borders are analytic (categorizeV2Node) — insertion does not change them; the
  scoreboard rows stay comparable before/after by construction.

## 7. Session table (agent fills; verdicts name their population)

| # | rung | invocation | result | verdict |
|---|---|---|---|---|

## 8. Relations

- **#131** (completed) — chose this task; re-run its §8 table after L1 (this is the
  before/after surface). **#132** sweep is orthogonal (estimator knobs, not topology).
- **#083/#120** — the axis geometry this task consumes; a #120-shaped fix may fall out of L2.
- **#136** — inserted-z relaxation (elastic); explicitly out of scope here, feeds on L1 output.
- **#130** — coastline stencil defect sharing the same ground; separate estimator lane.
- **#128** — fixture bumps will re-baseline all numbers; land AFTER L1's before/after pair or
  re-run L1 after it.
