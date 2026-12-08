# #191 — derivative-aware height contract evidence

Audience: the author/orchestrator deciding whether the corrected Stage-4 mechanism is ready for the #172 gate re-run and the deferred #170 decision. This report is not a promotion claim.

## Reproduce

```bash
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release --target crossband_bench -- -j4
backlog/glm/derivative_height_contract/run_blind_pit_probe.sh
FORCE=1 JOBS=3 backlog/glm/derivative_height_contract/corpus_191_gr3.sh
python3 backlog/glm/tension_gate/render_gate_crops.py \
  --corpus backlog/glm/derivative_height_contract/corpus191 \
  --out backlog/glm/derivative_height_contract/crops \
  GR3CFQQK__GR5QQK01 GR3CFQQK__GR5QQK08
```

Python only renders exported rows. The blind-pit geometry probe is archived as `blind_pit_probe.cpp`; the focused GR3 runner is `corpus_191_gr3.sh`.

## Comparability warning

The focused GR3 numbers in this report were generated after the author's coastline correction to the wall-input contract. They must not be compared directly with pre-#191 tension numbers from #158–#170: those older numbers were measured while wall nodes carried the input placeholder depth zero. An intermediate #191 iteration also copied water depth onto almost all wall nodes, including COALNE; that iteration was wrong and its overwritten GR3 numbers are not evidence.

Current rule: a wall node copies the nearest non-wall depth only when non-wall chart evidence exists on both geometric sides of the wall. If one side is empty, the node intentionally remains at datum 0 because current ENC-derived `WALL` polylines are predominantly COALNE. Explicit coastline/quay typing is the open #107 step-2/format problem and is not solved in #191.

## Blind-pit gate

Figure: `blind_pit_cross_section.png`; rows: `blind_pit_cross_section.csv`; metrics: `blind_pit_metrics.txt`.

The blind fixture keeps the hidden Gaussian pit and the closed 10 m ring but contains no cartographic sounding inside the pit footprint. The old recoverable fixture remains unchanged. Before the mechanism all four surfaces kept every sampled interior point exactly at the 10 m rim plane. After the mechanism:

| surface | interior samples at shelf | maximum reconstructed depth | hidden centre truth | recovered fraction |
|---|---:|---:|---:|---:|
| naive | 31/31 | 10.0000 m | 12.1631 m | 0.000 |
| canonical | 31/31 | 10.0000 m | 12.1631 m | 0.000 |
| strip | 31/31 | 10.0000 m | 12.1631 m | 0.000 |
| tension | 0/31 | 10.6752 m | 12.1631 m | 0.312 |

The tension line deepens inward on both spokes and shallowens symmetrically toward the opposite rim. Recovery is deliberately partial: the closed ring only licenses derivative continuation, not the exact hidden Gaussian amplitude. No truth value is read by the pipeline; truth appears only in the probe output and plot.

The archived probe detail for the same run is:

```text
free 1586, pcg 186, evidence nonP1 1516/1586, coplanar-p1 70, closedct 1/7, clamps 0/0, wall copied 0/0 zero-datum 0
```

Thus 70 inserted/free vertices remain coplanar resolution scaffolding, 1516 measurably depart from the P1 plane, one closed-contour pocket is detected, and seven free nodes receive explicit closed-contour derivative guidance.

## Wall-depth contract

Direct GR3CFQQK audit after the correction:

```text
walls=15535 copied=779 zeroAfter=14756
```

The 779 copied nodes are the legacy two-sided-water case. The 14 756 zero nodes are not accidental placeholder copies of deep water: they either have an empty geometric side or no non-wall one-ring evidence, so under the current untyped WALL/COALNE default they remain at coastline datum 0. `tests/wall_depth_test.cpp` covers both sides of the contract: a two-sided wall still receives non-zero water depth, while a one-sided coastline stays exactly at zero. `tests/densify_test.cpp` repeats both checks through the registry tension entry.

The focused corpus detail confirms the same census in the tension solve:

```text
wall copied 779/15535 zero-datum 14756
```

## GR3CFQQK focused evidence

Figures:

- `crops/GR3CFQQK__GR5QQK01.plan.png`
- `crops/GR3CFQQK__GR5QQK01.section.png`
- `crops/GR3CFQQK__GR5QQK08.plan.png`
- `crops/GR3CFQQK__GR5QQK08.section.png`

The figures show naive, old canonical, the geometry-only insertion control in the coarse-only panel, derivative-aware tension, and the hidden rung/truth reconstruction context. The full machine summary is `corpus191/summary_gr3.md` / `.tsv`; all 10 cells completed with no failures.

Focused shape results for the hidden 10 m rung:

| variant | shape ratio to naive | shape ratio to coarseonly | guard RMSE ratio, QQK01 / QQK08 | interpretation |
|---|---:|---:|---:|---|
| canonical | 0.9985 | 1.0000 | 0.9967 / 0.9821 | essentially unchanged shape |
| coarseonly | 0.9985 | 1.0000 | 0.9969 / 0.9784 | mesh-resolution control, essentially unchanged |
| tensiongeom | 0.9875 | 0.9890 | 0.8733 / 0.9073 | same tension mesh/PDE with `--tension-closed-contour 0` |
| tension | 0.9871 | 0.9886 | 0.8733 / 0.9073 | derivative guidance is only slightly better than tensiongeom |

The tension variants improve the hidden-rung shape measurement on this focused cell and reduce the flat-face census from `48847/142252` in the coarse-only control to `36434/203884` in tension, while the absent-level isobath turn improves from `18.58°` to `16.28°`. The guard also improves, but RMSE remains only a catastrophe guard under project rules.

This is still not promotion evidence. The probe has only one independent coarse chart, so the bootstrap interval is degenerate. More importantly, derivative-aware tension is only 0.0004 better than the identical geometry-only tension control on shape relative to coarseonly (`0.9886` versus `0.9890`) because the GR3 audit still shows just `closedct 1/1`. The focused result supports the corrected tension architecture, but it does not yet demonstrate a meaningful incremental contribution from the closed-contour derivative term outside the blind-pit fixture.

Tension audit in both GR3 pairs is:

```text
free 31840, pcg 250, evidence nonP1 31556/31840, coplanar-p1 284,
closedct 1/1, clamps 335/9, wall copied 779/15535 zero-datum 14756
```

## Current verdict for the author

- The coastline-corrected wall-input contract is implemented and audited. Real wall typing remains open in #107 step 2.
- The height-evidence audit distinguishes tension-spline/non-P1 evidence from coplanar P1 scaffolding.
- The controlled blind-pit acceptance passes qualitatively and quantitatively.
- Focused GR3 evidence is positive for the corrected tension architecture but far too narrow for a default flip.
- The product default remains unchanged. This evidence does not close #172 and does not decide #170.
- Before those decisions, explain why GR3 has only `closedct 1/1`: either qualifying free nodes are absent inside the ring, the detector is too conservative, or the GR3 depression is not actually a blind single-rung pocket under the chart evidence.
