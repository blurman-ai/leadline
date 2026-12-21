# 232 — Relaxation that may change the mesh: forced insertion, correction, and accumulated error

> **Parked 2026-12-21 (product push): separating tests recorded in `backlog/glm/232/`; further mesh-changing relaxation R&D paused while shipping v1 product.**

- Stage: 4 product surface (research)
- Module: INTERPOLATE (scheduler + local relaxer)
- Depends on: #216 (local QP relaxer), #200 (relax inside the insertion loop); boundary with #228 below
- Filed: 2026-12-19 (author idea; a hypothesis to research, not an order)

## Question

Today the loop has one actor that changes the mesh: the scheduler, which inserts points where the synthesised
surface (Dean strip profile, spline) says the resolution is too coarse. The relaxer only moves heights of
existing free vertices. The author's hypothesis:

1. There are two different reasons to insert a vertex.
   - **Synthesis.** The surface needs more resolution; this is the scheduler's job.
   - **Forced.** The relaxer cannot satisfy the data and the shape rules with the vertices it has.
     The surface is under tension; its sign is a skewed, wrinkled field.
2. Wrinkles on long thin triangles are the visible symptom of the forced case.
3. A mesh that only ever adds points accumulates error. Each insertion freezes a decision made on an
   earlier, worse surface. A loop that may also correct its own mesh could neutralise the accumulation.
   Correction can mean moving, flipping, removing, or re-inserting where the stress is.

None of this is established. "How to weigh the two kinds of insertion" is open.

## Boundary with #228

#228 (DeepSeek) asks WHERE free points go: placement laws from chart quantities. This ticket asks WHO may
change the mesh and WHEN: the loop architecture and its error bookkeeping. If #228 lands a placement law,
this ticket must use it, not compete with it.

## Rival explanations to separate before building anything

- **A. Missing vertex.** The wrinkle is stress the relaxer cannot release without a vertex. Then inserting
  one removes it, while moving heights alone cannot. Where to insert is decided by the author's
  criterion (below), not by the stress maximum.
- **B. Bad element shape.** The wrinkle is the P1 gradient error of a long thin triangle with large angles.
  Shewchuk 2002 says gradient error grows with the largest angle. Then an edge flip, or vertex relocation,
  removes it at the SAME vertex count.
- **C. Wrong relaxation target.** The wrinkle comes from the relaxation target (normals #227, the
  steeper-side slope target). The mesh is innocent, and neither insertion nor a flip helps; fixing the
  target does.
- **D. Order dependence.** The accumulated error is real. Then the same final vertex set reached in a
  different order, or rebuilt from scratch, gives a different, better surface.

## Where a forced vertex goes (author, 2026-12-19)

The author's criterion is not the stress maximum.

- **Insert where one vertex destroys the most thin triangles.** These are typically triangles that touch
  an isobath, with their far corners on the same or the neighbouring isobath.
- **Typical places:** in a local cove of an isobath, on the thalweg principle, near the isobath.
- **Aim:** remove obtuse angles in triangles that have isobath vertices at their ends, and repeat along
  the isobaths until the triangles are roughly even. Perfect equilateral triangles are not the aim.

In Delaunay terms, a new point destroys exactly the triangles whose circumcircles contain it (the
Bowyer-Watson cavity). So the criterion reads as: put the point where the most circumcircles of bad
triangles overlap.

Probably a ready method exists. Candidates to check, all unverified:
- Delaunay refinement (Chew 1989; Ruppert 1995; Shewchuk);
- off-centres (Ungor 2004);
- sink insertion (Edelsbrunner & Guoy 2002);
- medial-axis / skeleton points between isobaths (Thibault & Gold 2000; Dakowicz & Gold), which sit
  exactly in coves and along thalwegs.

Several of these are already in #228's source list. So the placement itself belongs to #228 (DeepSeek).
This ticket adds two things only: the trigger, which is the relaxer finding thin, wrinkled fans; and the
test of whether such insertion, plus correction moves, removes the wrinkles and the accumulated error.

## Cheapest separating tests (first, before any loop change)

1. On a fixed set of wrinkled sites of the #207 x-ray, apply four changes:
   - edge flips only, by the data-dependent triangulation criterion (Dyn, Levin & Rippa 1990);
   - relocation only (ODT step);
   - one forced vertex by the author's criterion (destroys the most thin triangles at the isobath);
   - fixing the slope target.
   Count which change removes which wrinkle. Measure on the same instrument, at equal vertex count where
   the comparison allows it.
2. **Order test for D.** Take the final vertex set of a run, rebuild the mesh and re-relax it once,
   then compare. A difference means order-dependent accumulation.
3. **Stress field.** The QP already has residuals and multipliers of the bracket constraints. Map them, and
   check whether wrinkles sit where the multipliers are large, i.e. where the constraints push.

## Measurement traps (this project has hit each one)

- **Compare against truth and variant against variant, never against naive or off.** A well-founded
  change that does not win means a broken stage between it and the metric. List those stages before
  concluding (DECISIONS 2026-12-19, #231).
- **Hold the scale and the vertex count fixed when comparing shape.** #231 used a chord control for this.
- **Insertion and relaxation are both under study here, so neither is a fixed instrument.** Use frozen
  inputs, rebuilds and synthetic cases with a known answer.

## Literature to read first (unverified pointers; check each before citing)

- **Surface fairness in automotive Class-A design.** These detect and remove irregularities from derived
  quantities, not from the surface itself: reflection lines (Klass 1980), highlight lines (Beier & Chen
  1994), isophotes and curvature plots (Hagen, Hahmann et al.). Question for us: is "isobath turning /
  crease across free edges" our highlight line, and what is their correction step?
- **Mesh optimization with an energy and both refinement and simplification moves.** Edge split, collapse
  and swap; Hoppe et al. 1993.
- **Data-dependent triangulations.** Edge swaps that minimise roughness of the P1 interpolant (Dyn, Levin
  & Rippa 1990).
- **Element quality and gradient error.** Shewchuk 2002, "What is a good linear element?".
- **Adaptive FEM.** A-posteriori error estimators that drive both refinement and coarsening (Babuška &
  Rheinboldt 1978); the equidistribution principle.
- **Optimal Delaunay triangulation.** Vertex relocation (Chen & Xu 2004; Alliez et al. 2005).

## Useful answer

1. Which of A–D explains the wrinkles, with the mechanism, on real sites.
2. If A or D: a loop design in which the relaxer can request a mesh change, and the rule that decides
   between a synthesis insertion and a forced one.
3. If B: which correction move to use, and when.
4. If C: hand it to #227.

## Current status (2026-12-19)

Opt-in #232 branches implemented in master:
- Exact-level plateau forced insertion: mode 10 (fixed-fraction first arm) and mode 12 (chart-derived live
  turn >50° trigger + angle-bisector placement at chart scale `h_base`, mesh-global poll source). Mode 12
  gives JP44 hidden 10 m true check corner 74.68°→47.73°, W9 80.43°→39.78°, crop `maxTurn10 42.05°`,
  `unexc50=0`, `spikes50=0`, loops 0, CLI PASS, forced 14; GR4 hidden 30/100 equal mode 0; blind holdout
  12 pairs has no aggregate win over mode 0 (paired shape `1.0002`, CI includes 1.0), so opt-in only.
- Separating tests (`WRINKLE_SEPARATING.md`, `tools/wrinkle_lab`, opt-in slope/ODT flags): **B** (bad
  element shape) explains most #207 x-ray wrinkles and is removed by DDT free-edge flips at equal vertex
  count (unexcused GR4 9498→8950, JP44 1477→1475, GR3 10817→10108; loops fall). **A** (missing vertex) is
  local: one forced vertex by cavity-overlap falls sharply on several worst sites but not all and can add
  a new worst angle; a flips-first + localized-forced-vertex loop is the next opt-in experiment.
  **C** (slope target) shows no systematic effect and **D** (order) is not the cause of frozen worst
  angles (rebuild gives identical triangle sets; post-loop QP changes counts modestly). Stress-field
  multipliers are active in 31–42% of local QP calls but do not correlate with frozen worst sites.
- Correction loop (`LOOP_DESIGN.md`, opt-in `--sched-correction-loop 0|1|2`): mode 1 = DDT swaps before/after
  synthesis, mode 2 = swaps + one forced vertex for a remaining constrained thin fan. X-ray improves (GR4
  unexc 9498→8950, JP44 1477→1459, GR3 10817→10064) but GR4 hidden 30 m crop `1/62.90°→6/107.75°`, GR4
  hidden 100 m crop `2/62.35°→3/64.25°`, slivers rise and loops change; forced phase does not find the
  frozen A-sites. Not recommended for product; next is a turn/stress trigger with #199 excuse, C1 check,
  height/bracket binding for forced vertices and a blind hold-out.
- C1 comparison is in `C1_ARM.md`: the #232 plateau fix does not transfer to C1 (JP44 P1 PASS vs C1 `5/166.87°`).
  Default/product remains unchanged (#161).
