# #195 · Controls of a relaxed TIN and how to test them

14 December 2026 · Stage 4 · laboratory design · advisory reconstruction only

The unit of comparison is a pair of fully solved surfaces on one held-out chart.
The output is a map from visible terrain conditions to **ranges** of settings, their
effects on surface and contour shape, and the places where they fail. A single change
of an output depth in [crossing.cpp](../../../scratch/inverse/audit_1214/crossing.cpp)
only tests the level extractor. Exclude it from all claims about control.

## 1. Which quantities can actually control the result?

| Quantity | Intervention before the solve | Observation after the solve |
|---|---|---|
| Resolution and placement | Change just one scheduler rule, or replay a prefix plus one accepted proposal | Accepted grid coordinates, source, reject counts, changed faces, edge lengths and free nodes per strip |
| Slope at original vertices | Change the normal slope target or the weight of its penalty separately | Active directed edges, target slope and achieved one-sided slopes at each contour vertex |
| Elastic response | Change physical tension length, hinge mask or along-contour conductance one at a time | Effective length, released vertices, principal direction and residual |
| Optional soft height evidence | Supply target and weight for a free node, independently of its initial guess | Achieved height, movement of the other free nodes, attenuation with distance and bracket hits |
| Numerical control | Change the initial iterate or double the iteration cap | Same converged field and same topology of slices within recorded numerical repeatability |

An initial guess is a numerical control **only** when all evidence derived from it is
fixed. In [solveAndClampDepths](../../../src/interpolate/tension_surface.cpp#L1763),
`referenceFromOriginals` selects the original P1 field for the slope prior and brackets.
The warm start still reads the proposals. [buildFcPenalty](../../../src/interpolate/tension_surface.cpp#L754)
uses valid two-sided contour slopes. `fcNormalWeight` scales confidence in those slopes.
It cannot specify an arbitrary normal at each vertex. A local normal experiment would
store a signed slope multiplier per original vertex and log the actual affected edges.
Keep contour tangents level and both wall sides separate.

For a free node i the existing [profile penalty](../../../src/interpolate/tension_surface.cpp#L1196)
adds a diagonal term a and a right-hand term a·u(target), with u(z) = z^p and
a = weight × rowSum[i] / medianEdgeM². This is a soft constraint in solver coordinates.
Zero weight leaves it out. All free nodes participate in every solve. The current
implementation projects depths into brackets **after** PCG. Log pre-projection and
final values separately. A small PCG residual alone says nothing about equilibrium
after projection. For a design requiring equilibrium at active bounds, check the free
residual again and the one-sided optimality signs at those bounds before accepting it.

A synthetic perturbation tests controllability. For prediction each target needs a
visible source, for example the existing sounding-calibrated strip profile. A fitted
height chosen using the hidden curve is an inverse experiment only. Keep proposed
height, initial iterate, target, evidence source and stiffness in separate fields
before exposing the experiment to the generator.

## 2. Freeze, vary, replay

1. Split the chart once with `holdOutLevel`. Preserve wall sides, sounding pins and
   chart constraints. Audit coincident DEPARE boundaries for leakage before any blind
   claim. Hash inputs, code including local changes, actual options and solver version.
   Only the scorer receives hidden line geometry. Never feed held-out nodes to the TIN.
2. Use [buildCanonicalSurface and solveCanonicalProductHeights](../../../src/densify.cpp#L659).
   Save the accepted insertion journal, integer mesh, constraints, starting depths
   and evidence. Clone the same state for each relaxation. Rebuild explicitly for
   each placement. Keep ODT, DDT, second-pass splitting and changes to original
   heights off. Adaptive splitting needs its own experiment with both passes saved.
3. Compare budgets A and B at physical tension lengths L and 2L. First measure each
   graph's median h. Request `tensionScale = L/h` and verify max(1 m, scale × h)
   in the run. Keep a same-scale run to measure the confounding. Fix depth power.
   For a controlled ablation disable other h-dependent soft terms or adjust their
   weights to hold weight/h² fixed. Graph masses, row sums and slope stencils still
   change with placement. Report them as part of the placement effect.
4. For each site and observable y compute y(B,L) − y(A,L), y(A,2L) − y(A,L)
   and the difference between the budget effects at 2L and L. A sign reversal
   requires joint tuning. Repeat for slope confidence × tension at fixed XY.
   Record the null cases separately when a rule fired nowhere, the target already
   matched, or the clamp absorbed the change.
5. For each active control run equal positive and negative perturbations from the
   same state. Compare changes of z at fixed world stations, slopes and crossing
   locations. Halve the perturbation to check stability. Store branch births and
   losses separately from displacement. Test whether different controls produce
   distinguishable responses before fitting several at once.

## 3. Measure the surface, then justify the contour judgement

Freeze a site as chart hash, visible bounding rungs, reference component and arc
interval, cross-section endpoints, width, and the evidence available on the chart.
For blind use, locate sections from visible geometry before revealing the hidden
level. Sample the same world locations on every TIN. Keep the full chart in the
solve, and measure collateral change outside the intervention as well.

| Question | Measurement | Counterexample the measurement must catch |
|---|---|---|
| Was the intervention valid? | Check the actual solved mesh against the input, constraints, brackets, residual, land mask and open-water endpoints. Compare the same XY and triangle IDs for a height-only change. | One moved sounding, flipped edge, iteration cap, missing reference or empty output blocks ranking. |
| Did a feature survive? | Use `section_profile` across and along a candidate channel or bank. Read signed slopes on each flank, extremum position, relief and width at adjacent levels. Trace persistence across consecutive sections. | A straight shortcut across a channel can have tiny turning error. An artificial pit may pass one level and fail both neighbours. |
| Is the contour in the right place? | Record covered and lost reference metres, and unmatched reconstructed metres, by component and tolerance. Use `coverageByReferenceComponent` in both directions with fixed spacing and arc weights. Keep full and supported populations separate. | Dropping a branch must cost its length. Adding a distant ring must affect reverse coverage. Lack of chart support is unknown. |
| Is the bend in the right place? | On one continuous, ordered pairing use [fixed.h](../../../scratch/inverse/fixed.h) for the distance bound and matched signed turns at several physical spans. Record both run lengths, breaks, worst station and local width. | Nearest points hopping between banks cannot form a run. A shifted apex can have the same total turn. A valid reversal of both chains must preserve the verdict. |

Repair order before any automated ranking:

1. Freeze reference stations and support once. [strip_bench.cpp](../../../src/validate/strip_bench.cpp#L867)
   currently chooses reach from the reconstruction. Log every excluded metre and its reason.
   Zero reconstructed length with nonempty reference means complete loss of coverage.
   Missing evidence leaves affected metrics undefined. Reserve zero error for measured agreement.
2. Rebuild the [turn audit](../../../scratch/inverse/iso_quality.cpp) from indexed TIN
   crossings and wall sides. Trace degree-two chains, split ambiguous junctions, canonicalize
   start and direction of rings and arcs. Measure turns at fixed physical offsets including
   original bends. Test shuffled and reversed edges, collinear splits, ring rotation,
   varying sample phase and half step. Preserve spikes and display scale dependence.
3. Keep the same P1 extractor at the hidden level and adjacent intermediate depths.
   Compare candidates only on valid runs. Show the worst deterioration alongside each
   gain. Retain non-dominated families by terrain type, including weak and coupled
   effects. A one-level holdout measures chart agreement. Validate terrain claims on
   independent bathymetry and a locked chart split. Sparse sounding error is a guard.

The public precedents are [Smith & Wessel](https://doi.org/10.1190/1.1442837) for
tension, [Sorkine et al., §3](https://igl.ethz.ch/projects/Laplacian-mesh-processing/Laplacian-mesh-editing/laplacian-mesh-editing.pdf)
for least-squares positional constraints and [NIST](https://www.itl.nist.gov/div898/handbook/pri/section3/pri333.htm)
for crossed experiments. The scalar penalty and TIN discretization here are the project's
existing implementation. See [DECISIONS](../../../DECISIONS.md#L2080) and the
[earlier measurement audit](../../../scratch/inverse/audit_1214/AUDIT.md).

## 4. Predict before measuring the next solve

For one soft target, keep the mesh, pinned values, depth power, slope terms and
linear operator H fixed. Let b be the free-node right-hand side, e the selected
coordinate, c = rowSum[i]/h² and t the target in solver coordinates. Then

    (H + w c e eᵀ) u = b + w c t e
    u_i(w) = u_i(0) + g(w) [t − u_i(0)]
    g(w) = w k / (1 + w k),    k = c eᵀ H⁻¹ e.

This follows from the [Sherman–Morrison identity](https://nhigham.com/2020/09/29/what-is-the-sherman-morrison-woodbury-formula/).
It gives an operational control. Measure the response g to one pair of targets,
divide by the target difference in power space, and infer k = g / [w (1 − g)].
A requested fraction f of the available motion requires w = f / [k (1 − f)].
Compare this prediction to fresh solves at other weights. Keep a zero-weight
replay and record the response at the other nodes. A point that responds at
one weight may leave the rest of the patch practically unchanged.

This check assumes nonsingular H and an interior, unclipped observation.
If g is indistinguishable from zero or one, select a more informative calibration
weight. If an active bound, reweighting, a topology change or an unresolved
residual intervenes, report it separately. Never force the output to the predicted
value. The formula tests actuation and can reduce trial solves. It cannot choose
a plausible target from a chart or certify geomorphological quality.

### Planned first control

On JP44MONC with 10 m held out, fix insertion index 4093 at budget 4094.
Run the three targets (proposal and ±0.2 m) with weights 0, 0.01, 0.1, 1 and 4.
Calibrate from the outer pair at 0.1 alone. Predict all three depths at 0.01, 1
and 4 before using them to estimate anything. Use 0.001 m as an experimental
resolution for this test only. Repeat at index 0 and on another ENC. Compare
median edge and nominal tension length at two budgets on the same chart.

