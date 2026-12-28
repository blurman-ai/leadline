# 303 — Explain and repair remaining channel-surface folds on US5LMOEE

- Stage: 4
- Module: INTERPOLATE / CHANNEL BEDS / CURVED SURFACE / EXPORT
- Complexity: hard
- Filed: 2026-12-28, author request during #259 visual review
- Status: queued, not assigned; execution must use a model stronger than Luna, not Luna.
- Relates: #259, #295, #282, #161; local ODT correction integrated by author request in `90cf6883`.

Why does the reconstructed channel retain visible folds and angular features after the local sliver correction,
and what general correction removes the actual defects without contradicting the chart?
The author rejected the remaining surface as unsuitable for the film. Repair the surface, not the presentation.

## Evidence and known result

[Evidence bundle](../../gates/303_channel_surface/evidence.zip) includes the author's marked ROI, matched images,
matched before/after GLBs, parameter provenance, measurements and a candidate-patch snapshot.
Extract under `data/demo259/`; initial input/chart and film materials also exist in `gates/259_film_handoff/materials.tar.gz`.
Live local evidence: `data/demo259/luna_surface_diagnosis_v1/`.
The local correction is integrated in master (`90cf6883`); reproduce remaining defects on that baseline.
The archived candidate patch is historical evidence; do not reapply it. See the [handoff](../../gates/259_film_handoff/INTEGRATION.md).

Chart US5LMOEE; base `4517ace7`; matched CLI interval/max-depth `0.6 / 9`; fixed camera/light/vertical exaggeration 30×.
Clean baseline GLB reproduced v3 byte-for-byte. Initial reviewed ROI: XY `(5902.499087,5890.032967)`,
product face 141501; raw on-TIN faces 50205/27511. Earlier 42450/23174 were filtered-water indices, not raw IDs.
The original sliver was 56.76 m long with 0.595 m altitude, bed endpoints 5.1 m and a computed neighbor 5.8 m.
Exact cubic evaluation showed rapid local slope variation, not merely a lighting artifact.
The candidate adds one ODT relocation of eligible computed neighbors after bed insertion and before solve/clamp.
It removes the selected spike in matched exports; nearby depth changes reach about 0.6 m. Other facets/folds remain.
The candidate changes default execution behavior and is NOT evidence of global smoothness or depth accuracy.

## Investigation and acceptance

- [ ] Reproduce the remaining visible defects and identify their exact XY/faces on the corrected candidate.
- [ ] Distinguish legitimate source-supported relief, solver/constraint effects, curved-patch behavior and display sampling.
- [ ] Explain each selected defect with matched sections and actual evaluator/mesh evidence; do not infer from lighting alone.
- [ ] Repair demonstrated defects generally, with production-path regressions that fail on the original visible failure.
- [ ] Name affected [surface rules](../../docs/SURFACE_RULES.md), show checks before/after, and retain exact source constraints.
- [ ] Compare identical inputs/settings with the previous product, nearby controls and the applicable hold-out gate;
      follow J1/J2/J3/J5 and #161. Naive TIN is explanatory context, not the acceptance baseline.
- [ ] Inspect the whole target channel segment for remaining/new defects, including resulting isobaths, not only one pixel.
- [ ] Deliver reproducible matched images from the unchanged camera and a justified verdict before resuming the film.

Follow [BRIEF](../../BRIEF.md), [engineering](../../docs/ENGINEERING.md) and [research loop](../../docs/RESEARCH_LOOP.md).
Do not hide defects with normals, image smoothing, a different camera, reduced exaggeration or a different site.
The exported detector axis has local turns near 90–108 degrees and is not the bed-construction axis; validate any section path.
Source conflicts and weak evidence remain explicit. No navigational, tide or vessel-clearance claim.
First bound the causal investigation to one agent-day; split further independently verifiable repairs if needed.
No full-film rendering or parallel model launches are part of this ticket. Model selection/launch is a separate action.
