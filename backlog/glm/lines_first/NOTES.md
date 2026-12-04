# #156 phases 0–1 — lines-first hidden-isobath construction

## Scope

Implemented and measured only phases 0–1 on the development case: GR4APP12, hidden 100 m rung between
charted 50 m and 200 m (`t = 1/3`). No production default changed; no insertion scheduler wiring and no
sounding constraints yet. The true 100 m rung was used only for measurement and visual validation.

## Implementation

- `src/geomorph/contour_morph.*`: constructs world-metre morph polylines from adjacent chart rungs.
- Reuses the existing #092 `CorrMethod::{Nearest, NormalRay, Mutual}` implementations. Input contours
  are converted to millimetre-scale world coordinates for those routines only; chart input is not
  edited. Output positions are converted back to metres and snapped through the chart quantizer only
  when measured as segments.
- Partial correspondence is interpolated along the source line between anchors. Unsupported open tails
  are dropped. Target-component jumps are broken and counted as branch evidence instead of bridged.
- `tools/lines_first_lab.cpp` emits measurements and plotting rows; `tools/plot_lines_first.py` is a
  rendering-only gate script.
- `src/contour_tin.*` has an opt-in exact-edge extraction probe used for phase 0, exposed in
  `crossband_bench --exact-level-edges` and `StripBenchOptions::exactLevelEdges`.
- Normal-ray now orients the locally arbitrary polyline normal toward the nearest deep-rung point and
  rejects hits beyond four local strip widths. Shooting both sides was not a usable correspondence on
  branching real geometry.

## Exact-level extraction probe

GR4APP12, holdout 100 m, oracle budget 4096, exact oracle depth 100.000 m, 10 m sampling:

| extraction | recon→ref bracket mean | ref→recon bracket mean | recon components |
|---|---:|---:|---:|
| strict straddle | 6.750 m | 11.652 m | 31 |
| strict + exact-exact mesh edges | 15.019 m | 2.857 m | 390 |

The exact-edge probe proves the coverage dropout is real, but the cheap repair is not acceptable: it
turns triangulation edges into contour noise. Phase 0 therefore selects option (b): the constructed
line is output geometry, and z*±epsilon sandwich extraction is the consistency test when insertion is
implemented. Real exact-level manifold extraction remains possible future work, but needs topological
vertex/edge marching rather than unconditional exact-edge emission.

## GR4APP12 morph-line measurement

Rows use raw line-to-line deviation at 10 m arc sampling. `line→ref` is placement/precision of the
constructed components; `ref→line` includes coverage failure. These are not the same filtered
population as the #155 bracketed surface axis, so the 4.10 m oracle ceiling is a scale yardstick only.

| method | comps | length km | anchors | interp | dropped | line→ref mean/p95 | ref→line mean/p95 |
|---|---:|---:|---:|---:|---:|---:|---:|
| nearest, t=1/3 | 85 | 221.2 | 5,940 | 0 | 0 | **423.9 / 1225.8 m** | **533.8 / 1916.5 m** |
| normal-ray, t=1/3 | 190 | 1,825.4 | 4,743 | 1,152 | 372 | 650.2 / 1992.0 m | 324.5 / 1397.0 m |
| mutual, t=1/3 | 34 | 81.1 | 150 | 3,240 | 3,658 | 494.3 / 1938.0 m | 2,487.4 / 10,443.8 m |
| nearest midline, t=0.5 | 85 | 211.1 | 5,940 | 0 | 0 | 484.8 / 1504.8 m | 760.2 / 2255.4 m |

Nearest improves on the dumb midline in both directions: 12.6% lower line→truth mean and 29.8% lower
truth→line mean. It is therefore the starting correspondence. Normal-ray has better reverse coverage
only because it draws about 8.2 times as much line length; its forward placement and images are worse.
Mutual is too sparse to test the method itself: 95.8% of constructed vertices are interpolation or
dropped, so it measures the fallback more than mutual anchoring.

## Visual-gate verdict

Gates (not committed):

- `gates/156_lines_first_overview.png`
- `gates/156_lines_first_zoom_west.png`
- `gates/156_lines_first_zoom_east.png`
- `gates/156_lines_first_nearest_overview.png`
- `gates/156_lines_first_nearest_zoom_west.png`
- `gates/156_lines_first_nearest_zoom_east.png`

Nearest is locally readable and parallels the bracketing rungs through coherent bends; in the eastern
corridor it is visibly closer to the true hidden line than the midline in several long reaches. It is
not a strong pass: coverage is incomplete on the long north-south reach, some components end at target
switches, and nearest correspondence cannot know where the 100 m line should migrate inside a wide
strip. Normal-ray is visually rejected: even after direction/cap repair it draws long chords and
cross-strip connections. Mutual is too fragmentary to judge as a dense method.

**Kill-criterion verdict: do not kill line-first insertion yet.** The evidence is a weak/conditional
pass, not a success claim: nearest is measurably and visibly better than midline, but the absolute gap
to the 4.10 m oracle ceiling is enormous. The correct phase-2/3 question is whether strip soundings
supply the missing cross-strip position information; geometric correspondence alone cannot.

## Honest limitations and plug-in points

1. Distances are raw line populations, not yet the #145 bracketed-strip measurement population. Both
   directions are reported so coverage failure cannot be hidden.
2. GR4APP12 has 75 stitched 50 m components, 19 true 100 m components, and 9 charted 200 m components.
   Component emergence/disappearance cannot be inferred from one-to-one correspondences; unsupported
   branches must remain absent or broken.
3. The fallback interpolation is straight in morph space between anchors. It is deliberately simple and
   is now isolated in `fillMissing`, so target-arc or profile-aware interpolation can replace it without
   changing measurement call sites.
4. `MorphLine` already carries anchor/interpolation/branch counts, and `morphSegments` is the future
   insertion-candidate adapter. Nothing here writes to the chart or scheduler.
5. The oracle ceiling comparison is intentionally not a ratio claim. A phase-3 report must compare
   surface extraction on the same bracketed population before claiming any fraction of the oracle gap.

## Reproduction

```sh
./build_rel/lines_first_lab data/enc/crossband/GR4APP12.chart --level 100 \
  --out gates/156_lines_first.txt --step 10
python3 tools/plot_lines_first.py gates/156_lines_first.txt gates/156_lines_first
./build_rel/crossband_bench --coarse data/enc/crossband/GR4APP12.chart \
  --truth data/enc/crossband/GR4APP12.chart --variant oracle --holdout 100 \
  --oracle-budget 4096 --oracle-depth-offset-frac 0 --sample-step 10
# add --exact-level-edges for the phase-0 probe arm
```

## Phase 2 worklog

Execution plan:
1. Read the phase-2 mandate, phase-1 notes, contour-morph interface, and strip-bench public surface.
2. Build a measurement harness for bracketed-population line evaluation plus the naive-surface control.
3. Measure the phase-1 backbone as the baseline and commit the harness.
4. Implement sounding constraint-side classification and the simplest smooth deformation/fallback path.
5. Add unit tests for side classification, no-violation behavior, and determinism.
6. Measure fused lines on GR4APP12, render one gate, inspect it visually, and commit the floor.
7. Iterate on oscillation, migration, and coverage gaps with one measurement row and commit per iteration.
8. Produce the final fused/backbone/naive matrix, coverage rows, gates, and phase-3 handoff notes.

Worklog:
- Started Debug and Release builds in background; wrote this execution plan before deeper analysis.
- Completed the mandated read-in: task addendum, phase-1 notes, `contour_morph.h`, and `strip_bench.h`.
- Debug and Release baseline builds completed successfully; starting measurement-harness implementation.
- M1 harness baseline on GR4APP12: naive 141.368/130.432 m bracketed line/ref means, nearest backbone 275.298/251.432 m; nearest coverage100/250/500 = 0.296/0.641/0.869 vs naive 0.466/0.880/0.992.
- Implemented first sounding-fusion path (constraint classification, conflict-resolved cross-strip shifts, Laplacian smoothing); unit tests for both side rules pass, full debug suite 428/428 before lab integration.
- M2 default measurement (influence 500 m, clearance 20 m, 8 smooth passes): fused 242.259/226.269 m vs backbone 275.298/251.432 m and naive 141.368/130.432 m; fused coverage100/250/500 = 0.364/0.701/0.884; 896 strip soundings (583 shallow/312 deep evidence), 4123 constrained vertices, 247 conflicts, violations 323->260.
- Found and fixed a real `SegmentIndex::crossesAny` root-traversal bug while wiring the topological guard; added a packed-tree regression test. Without it the rung-crossing guard only inspected the first leaf.
- M3 iteration: fusion now treats soundings as the primary cross-strip position source. Each compatible strip sounding implies z* by the local strip-linear depth gradient; inverse-distance tapered weighted medians are clamped by correct-side inequality bounds, with influence at least half the local strip width. A frame-consistency check rejects soundings whose cross-frame delta disagrees with the local geometric delta, and rung-crossing influence is rejected topologically.
- M3 GR4APP12 measurement (adaptive influence floor 500 m, clearance 20 m, 8 smooth passes): fused 183.826/192.739 m vs backbone 275.298/251.432 m and naive control 141.368/130.432 m; coverage100/250/500 = 0.466/0.761/0.904 vs backbone 0.296/0.641/0.869 and naive 0.466/0.880/0.992. Fusion stats: 896 strip soundings, 4601 constrained vertices, 863 conflicts, violations 323->289, mean/max shift 389.929/2681.665 m.
- M3 reading: direct sounding positioning closes much of the backbone gap and matches naive coverage100, but does not beat naive placement or 250/500 m coverage. The remaining error is concentrated in branching/medial reaches where the independent nearest-rung frame is ambiguous; the line is visibly improved in simple corridors but still has local angular artefacts in compound bays. Parameter sensitivity was probed only on the development strip (250/500/1000 m influence and 8/32 smoothing passes); these numbers are development iterations, not corpus-tuned constants.
- Phase-2 closeout / phase-3 handoff: use `fuseMorphWithSoundings` output (`FUSED` in `gates/156_phase2_m3.txt`) as the line candidate geometry, not the raw nearest morph. Do not tune further on GR4APP12 truth; the next uncertainty is structural, not scalar. Phase 3 should first measure insertion behavior with this fixed line, then attack (1) medial/branch frame ambiguity, (2) component emergence/fallback reaches, and (3) conflict resolution across dense sounding clusters. The correct-side violation counter is diagnostic only where a constructed line exists; absence still hides violations, so coverage columns must stay in every table.
