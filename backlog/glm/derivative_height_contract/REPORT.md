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
free 1586, pcg 186, evidence nonP1 1516/1586, coplanar-p1 70, closedct 1/7, clamps 0/0, wall 0/0
```

Thus 70 inserted/free vertices remain coplanar resolution scaffolding, 1516 measurably depart from the P1 plane, one closed-contour pocket is detected, and seven free nodes receive explicit closed-contour derivative guidance.

## Wall-depth contract

A direct GR3CFQQK audit before the propagation fix found 15 535 wall nodes, of which 3 836 had no non-wall one-ring neighbour and therefore kept the accidental placeholder depth zero. `resolveWallNodeDepth` now performs deterministic multi-source propagation through wall-only parts of the triangulation and returns the number of wall nodes tied to reachable chart-depth evidence.

After the fix the same audit reports:

```text
walls=15535 zeroAfter=0 zeroWithZeroNonWall=0 zeroNoNonWall=0 zeroOnlyPositiveNonWall=0
```

The focused corpus detail confirms `wall 15535/15535` in both tension variants. `tests/wall_depth_test.cpp` now includes an inner-wall-inside-closed-wall regression that fails under the old one-ring-only resolver.

## GR3CFQQK focused evidence

Figures:

- `crops/GR3CFQQK__GR5QQK01.plan.png`
- `crops/GR3CFQQK__GR5QQK01.section.png`
- `crops/GR3CFQQK__GR5QQK08.plan.png`
- `crops/GR3CFQQK__GR5QQK08.section.png`

The figures show naive, old canonical, the geometry-only insertion control in the coarse-only panel, derivative-aware tension, and the hidden rung/truth reconstruction context. The full machine summary is `corpus191/summary_gr3.md` / `.tsv`; all 10 cells completed with no failures.

Focused shape results for the hidden 10 m rung:

| variant | shape ratio to naive | guard RMSE ratio, QQK01 / QQK08 | interpretation |
|---|---:|---:|---|
| canonical | 0.9985 | 0.9960 / 0.9826 | essentially unchanged shape |
| coarseonly | 0.9991 | 0.9968 / 0.9832 | mesh-resolution control, also essentially unchanged |
| tensiongeom | 1.0682 | 0.8973 / 0.9252 | same tension mesh/PDE with `--tension-closed-contour 0`; worse hidden-rung shape, better guard |
| tension | 1.0654 | 0.8973 / 0.9252 | derivative guidance slightly improves tensiongeom, but does not overcome the tension shape cost |

Versus the geometry-only control, the summary reports `shape_geomean_over_coarseonly`: `tensiongeom=1.0692`, `tension=1.0663`. Therefore the explicit height evidence earns a small improvement relative to the identical mesh without it, but **does not earn a positive hidden-rung shape result beyond mesh resolution on this focused GR3 evidence**. The absent-level isobath is smoother (`turn` 16.97° versus 19.37° for coarseonly), while hidden-rung components increase from 100 to 111. The guard improves substantially, but RMSE is only a catastrophe guard under the project rules.

Tension audit in both GR3 pairs is:

```text
free 31840, pcg 250, evidence nonP1 31556/31840, coplanar-p1 284,
closedct 1/1, clamps 335/9, wall 15535/15535
```

This is the important mechanistic caveat: only one free node in this GR3 hold-out cell receives closed-contour continuation. The blind-pit fixture proves the mechanism removes the artificial shelf when a qualifying ring actually contains guided free nodes. The GR3 cell does not yet exercise that pathway broadly, so the remaining GR3 mismatch cannot be used either as proof of success or as proof that the blind-pit mechanism is wrong.

## Current verdict for the author

- The wall-depth input contract is fixed and audited.
- The height-evidence audit now distinguishes tension-spline/non-P1 evidence from coplanar P1 scaffolding.
- The controlled blind-pit acceptance passes qualitatively and quantitatively.
- The product default must remain unchanged. This evidence does not promote tension, does not close #172, and does not decide #170.
- Before those decisions, the next evidence step should explain why GR3 has only `closedct 1/1`: either qualifying free nodes are absent inside the ring, the detector is too conservative, or the GR3 depression is not actually a blind single-rung pocket under the chart evidence.
