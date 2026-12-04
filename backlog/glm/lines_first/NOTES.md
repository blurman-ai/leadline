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


## Phase 2 — sounding-constrained fusion probe (GR4APP12)

Implementation added in this phase:

- `src/geomorph/sounding_constraint.*`: a world-metre normalized strip frame (`u=d50/(d50+d200)`),
  cartographic-sounding side constraints (`zs<z*` ⇒ line must pass deep of the sounding; `zs>z*` ⇒
  shallow; |zs-z*|≤1 m ignored), snake-smoothed displacement of the scalar coordinate, and a
  normalized-distance isoline fallback clipped away from the existing morph backbone.
- `src/validate/strip_bench.*`: arbitrary-line measurement on the same #145 bracketed population and
  per-reference-component arc coverage.
- `tools/lines_first_lab.cpp`: fused construction, naive-surface control, component coverage rows, and
  gate plotting input.

The first optimizer version smoothed the scalar coordinate itself. That was wrong on strips whose
baseline normalized coordinate already varies along the line: it over-straightened the cross-strip
coordinate and left 131/885 assigned soundings residual-violated. The energy was changed to smooth the
**displacement** `u-u0`, preserving the backbone’s baseline gradient. Together with iterating the
nonlinear move solve five times, residual violations dropped to 57/885 (maximum residual 0.128 u).

### Like-for-like GR4APP12 matrix

All rows use bracketed samples at 10 m. `line→ref` measures constructed-line placement; `ref→line`
also charges coverage failure. Reference coverage is arc-length over the 19 true 100 m components.

| arm | line→ref bracket mean/p95 | ref→line bracket mean/p95 | coverage 100/250/500 m |
|---|---:|---:|---:|
| naive surface control | **141.368 / 374.303 m** | **130.432 / 318.537 m** | **45.19% / 85.21% / 98.28%** |
| nearest morph, fixed t=1/3 | 275.298 / 939.915 m | 251.432 / 794.906 m | 20.18% / 43.61% / 62.19% |
| fused probe | 282.475 / 1013.605 m | 173.951 / 492.257 m | 28.26% / 58.28% / 77.78% |

Constraint/fallback counts: 1,681 cartographic soundings; 896 inside the strip; 5 ignored in the
z*±1 m band; 885 assigned; 6 too far from any constructed line; 11 conflict vertices; 7 weighted-out
conflict contributions; 1,181 constrained vertices; 39 fallback lines / 54.4 km before deformation.

Per-component 250 m coverage: fused improves over nearest on 14/19 true components, ties 4, and is
worse on 1. Components 6 and 11 move 0→100%; component 13 moves 0→81.7%; component 16 moves 0→47.7%.
Components 4, 5, 7, and 18 remain 0% fused coverage while naive covers them completely.

### Density/width decomposition

A gate-derived reference-sample decomposition (dense = at least two strip soundings within 500 m;
wide = local d50+d200 above the 2,034 m median) explains the failure shape:

| population | reference km | nearest mean | fused mean | naive mean |
|---|---:|---:|---:|---:|
| dense narrow | 103.4 | 190.0 m | **146.2 m** | **118.6 m** |
| dense wide | 79.8 | 719.8 m | **441.2 m** | **150.2 m** |
| sparse narrow | 21.5 | 309.3 m | **265.0 m** | **143.8 m** |
| sparse wide | 44.8 | 1066.2 m | **625.1 m** | **192.1 m** |

Fusion improves every population over the fixed-t morph backbone and the largest absolute win is the
wide-strip population. It still loses to naive everywhere; the wide/sparse reaches are the main loss.
The failure is therefore not “soundings do not help”; it is that the current line-first construction
has too little well-supported line density and hallucinates unsupported normalized-distance fallback
branches in sparse/wide areas.

### Visual verdict

Personally inspected gates:

- `gates/156_phase2_iter2_fused_overview.png`
- `gates/156_phase2_iter2_fused_zoom_west.png`
- `gates/156_phase2_iter2_fused_zoom_east.png`
- `gates/156_phase2_iter2_fallback_zoom_west.png`

In the dense hugging western corridor the black fused line leaves the red fixed-t backbone and follows
the green truth/orange naive line smoothly for kilometres; there is no dense-constraint oscillation or
sawtooth. The decisive defects are elsewhere: isolated cyan/black normalized-distance fallback branches
(the long near-horizontal southeastern artifact and the vertical western artifact) and whole true
components still absent. These artifacts come from geometric isoline extraction in weakly supported
regions, not from sounding motion. The next implementation should gate fallback branches by independent
sounding support rather than retaining geometry merely because it is far from the morph backbone.

### Phase-2 verdict and remaining probes

Fusion is real but not yet competitive: it improves reverse placement (251.4→174.0 m) and coverage
(43.6%→58.3% at 250 m) over the pure morph backbone, but its forward placement does not improve
(275.3→282.5 m) and the naive control remains much better in both directions. Do not promote the
current fused construction to insertion. The next unit is support-gated fallback plus component-aware
construction; only after that should spatially variable t or transfer to US3EC08M be interpreted.
Those optional probes were not run in this phase because the support/artifact failure is already
first-order and would contaminate both measurements.

## Probe worklog

- start: branch bb/probe-naive-worst off 5cba131; builds current; read NOTES/strip_bench/lines_first_lab/iso_eye; probe design: per-sample feature emission in strip_bench + naive_worst_probe tool + committed python analysis.
- M1 ready: per-sample emission via probeStripSamples in strip_bench + naive_worst_probe tool + analyze_naive_worst.py; reproduction exact (141.368/374.303 dir0, 130.432/318.537 dir1); verification: width/u/snd/bend/end all match independent python brute force on 5 samples incl. both worst; archcheck duplication 61<=64 after upscale_audit writeDump dedup and rung-index reuse; bend redesigned to net signed turning + wig (abs-sum was digitization wiggle, mean 15.7deg per 43m vertex); compn replaced by brsh/brdp (compn was width-confounded).
- M2: Q1 verdict evidence complete. CONCENTRATED, not noise floor: (1) rule snd>=500 OR width>=2000 OR closed-rung = 34% of population captures 89.5% of dir0 p95+ tail (outside mean 113/p95 275 vs inside mean 197); snd>=500 alone conc 8.8 (5.7% pop, 49.8% tail). (2) tail clusters geographically at island/bay/loop complexity (map verified). (3) truth hugs shallow: 50.9% of true 100m arc at u<0.2 with mean dev 165 vs 80 mid-strip — systematic structure for morphology to exploit. (4) narrow+dense floor mean 26-61m — tail is not proportional noise. dir1 (coverage) concentration weaker but same direction.
- M3: Q2 iso-eye measured. Raw isoStats (density-confounded) plus fair uniform-resample turning comparison: at 100m resample mean turn naive 13.0 / fused 19.6 / truth 18.9 deg; turn/km naive 132 / fused 197 / truth 191. Fragmentation: naive 13 comps, fused 124 comps, truth 19. Verdict: fusion does NOT win the look — texture slightly closer to truth than over-smooth naive, but 6.5x fragmentation dominates; naive over-smooths but is continuous.
