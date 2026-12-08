# #191 — derivative-aware height contract evidence

Audience: the author/orchestrator deciding what part of the Stage-4 height architecture can be integrated and what must remain open. This report is **not** a closure report, not a promotion claim, and not evidence that the product blind-pocket defect is fixed.

## Current status

#191 remains open in `backlog/new/`. The controlled blind-pit mechanism is real, and the registered `canonical` entry now routes inserted-node heights through the derivative-aware tension solve without changing the registry selection. The product architecture is nevertheless **not rebuilt enough to close the ticket**: canonical insertion topology still places no vertex inside the controlled blind ring, so the product surface remains flat there. The precise blocker is now insertion topology, not the spline solve.

No broad corpus was rerun. The archived focused GR3 corpus numbers predate the final wall rule and the canonical rewiring; keep them only as historical context.

## Reproduce the current diagnostics

```bash
cmake --build build/debug -- -j4
( cd build/debug && ctest --output-on-failure )
backlog/glm/derivative_height_contract/run_blind_pit_probe.sh
backlog/glm/derivative_height_contract/run_gr3_ring_diagnostic.sh
```

Do not run `corpus_191_gr3.sh` as current validation: it is a focused multi-cell benchmark, its archived outputs are stale after the wall/architecture corrections, and the author ordered exact headline/profile reruns to wait until the central confidence/SegmentIndex performance defect is controlled (#193).

Python is plotting/rendering only. Ring membership, hidden-rung anchoring, and surface geometry are computed by the archived C++ probes.

## Blind-pit gate

Figure: `blind_pit_cross_section.png`; rows: `blind_pit_cross_section.csv`; metrics: `blind_pit_metrics.txt`.

The blind fixture keeps the hidden Gaussian pit and the closed 10 m ring but contains no cartographic sounding inside the pit footprint. The old recoverable fixture remains unchanged. Current measured cross-section:

| surface | interior samples at shelf | maximum reconstructed depth | hidden centre truth | recovered fraction |
|---|---:|---:|---:|---:|
| naive | 31/31 | 10.0000 m | 12.1631 m | 0.000 |
| canonical | 31/31 | 10.0000 m | 12.1631 m | 0.000 |
| strip | 31/31 | 10.0000 m | 12.1631 m | 0.000 |
| tension | 0/31 | 10.6752 m | 12.1631 m | 0.312 |

The positive controlled result is real: tension deepens inward on representative spokes and recovers 31.2% of the hidden centre depression without reading truth in the pipeline. It is still only a controlled fixture, not product proof.

The same probe now prints the exact mechanistic difference:

```text
METHOD canonical ... tension-heights nonP1 999/1024 ... closedct 0/0
RINGDIAG canonical level=10.0 centroid_world_m=780.0,408.0 interior=0/0 free=0 guided=0 reject=no_free_nodes_inside
METRIC canonical inside=31 shelf=31 maxz=10.0000 ... frac=0.000

METHOD tension ... evidence nonP1 1516/1586 ... closedct 1/7 ...
RINGDIAG tension level=10.0 centroid_world_m=780.0,408.0 interior=0/0 free=7 guided=7 reject=accepted
METRIC tension inside=31 shelf=0 maxz=10.6752 ... frac=0.312
```

Interpretation:

1. The canonical height wiring is not a no-op: 999 of 1024 inserted vertices measurably depart from coplanar P1 heights.
2. The detector itself is not rejecting this blind ring on evidence or slope grounds.
3. The canonical scheduler simply provides zero free vertices inside the ring. A height solve cannot shape a pocket for which the topology has no degree of freedom.
4. Therefore canonical still forms the artificial shelf. The open architectural blocker is the insertion-topology contract: derivative-relevant closed pockets need vertices before derivative-aware heights can matter. This must be solved generically in the scheduler/topology architecture, not by inserting a hard-coded pit centre.

## Canonical product wiring implemented here

The registry still selects `canonical` by default; no default flip was made. Inside that selection:

- the insertion scheduler supplies topology/scaffolding;
- `solveCanonicalProductHeights` runs the existing tensioned continuous-curvature spline height solve on that same mesh;
- height evidence bits and tension audit counts propagate into the registered `SurfaceBuild`;
- raw scheduler surfaces remain available to validation controls (`coarseonly` / ears-only ablations), so geometry-only controls do not silently become the product height solve;
- the crossband holdout path was adjusted to use the same product height solve for canonical rather than measuring a different surface under the same name.

This is a partial architecture implementation. It does not close the ticket because the blind-ring topology blocker above means the product still fails the motivating shape case.

## Wall-depth contract

Under the 2026-12-09 author decision, geometry must not infer wall type from water on two sides. The previous two-sided-copy heuristic has been removed. Until #192 carries wall type in the chart format, untyped ENC/COALNE `WALL` nodes in surface paths are forced to coastline datum 0; `resolveWallNodeDepth` returns zero copied nodes by construction.

The architectural leak is explicitly **not** solved: `cdtInputFromChart` still creates wall nodes through a stub-depth protocol and callers still must remember resolution. #192 item 1 owns typed walls and single-point input repair.

Current regressions:

- `wall_depth_untyped_walls_stay_at_zero_datum`
- `wall_depth_empty_dry_side_stays_at_zero_datum`
- `densify_surface_tension_keeps_untyped_wall_at_zero`
- `densify_surface_tension_keeps_empty_dry_wall_side_at_zero`

## Exact GR3CFQQK ring diagnostic

Artifact: `gr3_ring_diagnostic.txt`; reproducible by `run_gr3_ring_diagnostic.sh` / `gr3_ring_diagnostic.cpp`.

The probe reproduces the exact benchmark setup relevant to the hidden-rung measurement: `widestHoldoutLevel` selects the 10 m rung, `holdOutLevel` removes it, and the diagnostic scans the exact ODT free-node mesh used by tension. It does not scan merely the full chart surface.

Headline row:

```text
RUN chart=data/enc/crossband/GR3CFQQK.chart variant=tension-holdout
holdout=10.0 ref_lines=284 ref_closed_lines=25 ref_vertices=13315
ref_centroid_world_m=35664.3,55356.7
ref_bbox_world_m=0.0,0.0..87721.4,111320.0
originals=57373 free=33630 wall_zero=15829/15829 closedct=1/1 rings=90
```

Direct answer to the diagnostic question:

- The hidden 10 m reference is not a single blind depression ring. It has 284 stitched lines, only 25 closed lines, 13 315 vertices, and spans essentially the whole chart bbox.
- Eight closed detector rings contain at least one hidden-reference vertex. All eight are rejected as `interior_evidence`; none is accepted.
- Some of those rings do contain qualifying free vertices, so “no free nodes” is not the general GR3 explanation. Examples from the exact run:
  - ring line 285, level 20 m, centroid `(76695.0,29476.4) m`: `free=9`, `hidden_inside=21`, rejected because `interior=5/0`;
  - ring line 350, level 50 m, centroid `(49608.2,1943.1) m`: `free=3`, `hidden_inside=18`, rejected because `interior=2/0`;
  - ring line 354, level 50 m, centroid `(44212.3,8546.3) m`: `free=2`, `hidden_inside=37`, rejected because `interior=4/11`;
  - ring line 356, level 50 m, centroid `(25191.9,34695.2) m`: `free=16`, `hidden_inside=38`, rejected because `interior=2/0`.
- The only accepted ring is line 428 at level 200 m, centroid `(47584.3,17510.2) m`, with `free=1 guided=1`; it contains **zero** hidden-reference vertices. Thus the archived `closedct 1/1` is unrelated to the actual GR3 hidden-rung shape problem.

Conclusion: the tiny `0.0004` tension-over-tensiongeom difference in the old focused run must not be interpreted as closed-contour value on the GR3 depression. The depression/hidden-rung system is broad and evidence-bearing under the current detector contract, not a blind single-rung pocket. That is a diagnosis of applicability, not proof that the detector threshold is correct or incorrect.

## Stale focused GR3 corpus evidence

The archived `corpus191/` run had 10/10 cells completed and produced these headline numbers before the final wall and canonical corrections:

| variant | shape ratio to naive | shape ratio to coarseonly | caveat |
|---|---:|---:|---|
| canonical | 0.9985 | 1.0000 | old raw coplanar-P1 canonical, not current product wiring |
| coarseonly | 0.9985 | 1.0000 | raw geometry-only control |
| tensiongeom | 0.9875 | 0.9890 | same tension mesh/PDE, closed-contour weight 0 |
| tension | 0.9871 | 0.9886 | only 0.0004 over tensiongeom, and the single accepted ring is unrelated to the hidden reference |

These figures must not be quoted as current product evidence. They also used the rejected two-sided wall-copy heuristic (`779/15535` copied). They remain in the directory only to preserve the measurement trail.

## Validation already run on this branch state

- Debug build: green.
- `(cd build/debug && ctest --output-on-failure)`: 2/2 suites passed; `leadline_tests` reported 479 tests, 0 failed.
- Blind-pit probe: reproduced after the canonical wiring; metrics and ring diagnostics above.
- GR3 exact ring diagnostic: reproduced; artifact above.

Scoped `scripts/lint.sh` over the changed C++ files: clang-format, cppcheck, and lizard all green.

## What remains open

1. Repair insertion topology so derivative-relevant blind pockets receive free vertices generically; then re-run the blind-pit product acceptance through `canonical` itself.
2. Decide whether the closed-contour applicability contract should remain strictly evidence-free inside a ring. GR3 shows that the real hidden-rung system is broad and evidence-bearing, so the current mechanism is not a general answer to it.
3. Leave typed walls and the leaky stub-depth caller protocol to #192 item 1; do not deepen that leak here.
4. Only after the central confidence/SegmentIndex performance defect is controlled (#193), rerun the exact focused GR3/profile evidence against the then-current product surface. Do not use the stale corpus numbers for promotion.
5. #170 and #172 remain external decisions; this ticket does not flip the default or close either gate.
