# 238 — Channel axes guide the product surface by default

> **Closed 2026-12-21: C++ source-evidence channel-axis detector (`src/geomorph/channel_axes.*`) shipped as product `densify` output (`<out>.iso.channels`) with tests and gates (`bf320a0`). Surface guidance (`--tension-thalweg`) regressed hold-out shape (0.9207 → 0.9247) and stays off; flag disposal moves to #239, whole-chart 5 s / RSS budget to #241, deep-water GR4APP12 check to #240.**

- Stage: 4 product surface (landform → surface link)
- Module: `src/interpolate/tension_surface.*` (skeleton-axis thalweg guidance), landform axis detector
- Depends on: #237 research candidate rI3
  (`backlog/glm/237/session3/candidates/axis_prototype_rI3_final.py`), #170 hold-out gate (how
  `tension` became the default), `--tension-thalweg` (P6+P7, opt-in since 2026-12-07)
- Filed: 2026-12-21 by the author's request
- Complexity: hard (split below)
- Started: 2026-12-21 (worktree `.worktrees/238`, branch `t/238-channel-axes`, research build only)

## Why

The landform track has produced channel detectors for weeks: v12, #236, and #237 up to rI3. None
of them reaches the product, and nothing in the product consumes their output. The author's point
(2026-12-21): a working detector with known limits is better than none. A channel axis can only
mislead where the chart itself says the bed is shallow, and Leadline is advisory. So the measure
is not "precision against DRGARE labels". The measure is **whether the reconstructed surface gets
better in channels without getting worse elsewhere**.

The product already has a channel hook. `--tension-thalweg` (default 0) guides the tension
surface along a skeleton axis that it computes from the contours. It ignores soundings, and it has
stayed opt-in since 2026-12-07.

## Question

Do source-evidence channel axes (rI3 method: per-section sounding or isobath-bracket support at
the CATZOC A1 bar, closed-depression rejection), used as the axes of the existing thalweg guidance
(soft guidance only, no new constraints, AGENTS.md rule 2), improve the hidden-isobath result in
channel sites, and keep it neutral elsewhere on the hold-out set? If yes, the default changes.

## Work, split into verifiable results

1. **Measurement first (research input).**
   - Export rI3 axes (polyline, width and supported sections) for the hold-out and tune charts.
   - Add a C++ reader that feeds them to the thalweg guidance in place of the skeleton axes.
   - Run the #170 hold-out report three ways: default, `--tension-thalweg` with skeleton axes,
     and with the rI3 axes.
   - Report hidden-isobath shape/position at the worst channel sites (AGENTS.md "What verified
     means") and the aggregate hold-out numbers.
2. **If 1 shows a channel gain without regressions:** port the axis detector to C++ (pipeline
   logic belongs in C++), with invariant tests and a gate render.
   **Performance budget (author, 2026-12-21): a whole chart, isobaths and channel axes included,
   is processed in at most 5 s.** The research path is far from this. `regions_bench` samples a
   dense grid with features the detector does not use, and takes 15+ min for one 440x790 window;
   the Python detector takes ~70 s for 11 cropped charts. The port must work on the TIN and the
   source soundings/isobaths directly, with no intermediate raster. Report per-chart timings
   on the 7 coarse hold-out charts.
3. **Make it the default** with a dated `DECISIONS.md` entry recording the evidence, the old and
   new defaults and the rollback condition. **No new opt-in flag is left behind:** the result is
   default-on or the code is removed (see #239).

If 1 shows no gain, record the negative measurement. Then decide in #239 what happens to the
landform track's flags and code.

## Status 2026-12-21

- **Shipped:** C++ port of rI3 (`src/geomorph/channel_axes.*`, `channel_axes_chart.*`); identical to the Python
  reference on all 11 tune charts (`tools/channel_axes_bench` + `tmp/landform-experiment/S238/compare_ref.py`).
  Whole charts run tiled (320-cell cores, 96-cell halo, 8 threads): detector 0.8-1.8 s per coarse hold-out
  chart. `leadline densify` (tension) writes `<out>.iso.channels`; the .iso body is byte-identical to master.
  Tests: `tests/channel_axes_test.cpp`. Gate: `gates/238_channel_axes_*`.
- **Not default:** surface guidance (`--tension-thalweg`, now along these axes). Weight 0.5 on the #167 corpus:
  sounding RMSE in channels -1.5 %, but hidden-rung shape geomean 0.9207 -> 0.9247 (US3EC08M +2.9 %,
  JP44MONC +1.5 %; weight 1.0: JP44MONC +12 %) from spurious rung fragments next to wide axes.
- **Open:** interpolation-wedge axes in deep sparse water (GR4APP12 gate); guidance regression; memory
  80 -> 312 MB on GR4APP12; whole-chart 5 s budget is dominated by the existing TIN/surface build.

## Repair 2026-12-27 — fragments across uncharted interpolation dams

US5AK2HT exposed a detector defect distinct from surface guidance: a continuous north-south channel was
emitted as four pieces where interpolation made finite shallow dams at y ≈ 6850 and y ≈ 2900. The old
gap bridge only recognised missing depths, and the physical end of one fragment was an unsupported
geometry-only tail bending toward the island. Gap candidates now start at the nearest supported or weak
section, use a width-scale tangent, discard disagreeing unsupported fringe pieces when joining, and bridge
a finite gap only when no charted shallow sounding or isobath crosses its corridor.

Measured on US5AK2HT: six axes became three; the main axis is continuous for 8.397 km from y = 774 to
y = 8338 and crosses both dam necks, while the two transverse side branches are unchanged. US5VA1KT is
byte-identical; US5AK1NB improves a matching split entrance channel (five axes to four). Regression scenes:
uncharted finite gap joins; a shallow sounding or shallow isobath in the gap keeps the fragments apart.
