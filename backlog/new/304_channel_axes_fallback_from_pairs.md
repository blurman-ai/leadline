# 304 — Reuse `#255` bank pairs / `ChannelNet` where `#238` returns no channel axis (`US5FL7JY`)

- Stage: 4
- Module: `geomorph` (`chart_forms.cpp`, `channel_axes.cpp`)
- Complexity: small–medium
- Filed: 2026-12-27
- Relates: #238, #255, #118, #259

## Problem

On the public-domain NOAA chart **`US5FL7JY`** (Entrance to Suwannee River and Suwannee Sound, FL; `1:22,000`, `0.1–4.5 m`, `2.48 snd/km²`, `CATZOC B,C,D,U`, `naive` dams `371 → off 7 → on 0`), `#238` (`detectChannelAxesTiled`) returns **`0` axes** even after `t/238-axis-fragmentation` (`f8a5bd40`, merged in `4517ace7`).

Preview: `data/demo259/board/US5FL7JY_preview.png`.
Source chart: `/tmp/noaa_search3/pre/US5FL7JY/US5FL7JY.chart` (ENC `/tmp/noaa_search3/keep/US5FL7JY/US5FL7JY.000`).

## Root cause (verified in read-only diagnosis, 2026-12-27)

`ridgeResponse` and `extractPaths` both find candidates on `US5FL7JY` at the default `15 m` step, with or without tiling. Both river branches are dropped during cross-section / shape checks before tile stitching:

1. **West branch (`src/geomorph/channel_axes.cpp:2346`):** `closedChainRejected` drops a real **`461 m`** supported candidate (median width **`94 m`**). Peak depths of the two segments are `2.17 m` and `1.36 m`, median depth between them is `0 m`; the drop `1.36 m` exceeds the `0.81 m` threshold, so the two river segments are mistaken for a chain of closed pits. Disabling only that check in a diagnostic build restored one axis on the west branch.
2. **East branch (`src/geomorph/channel_axes.cpp:2017`, `:2867`):** On the two `#118` river lines (median widths `96 m` and `134 m`), the coarse base TIN P1 gives exactly **`0 m` at `164` of `193` axis points** (all in water, outside `LNDARE`). With zero cross-section relief `classify` marks them `Absent`; one of the few supported candidates reaches only `85 m` (below the `120 m` minimum) and is also dropped by the closed-shape check. Masking land still left `0` axes; halving the step to `7.5 m` produced one axis outside both branches. The chart's actual `CATZOC` is not passed to the detector.

## Proposed minimal fix

In `classifyChart` (`src/geomorph/chart_forms.cpp:11`), reuse the already-computed `#255` bank pairs and `ChannelNet` geometry (`channelsOnly` mode) for stretches where `#238` produced no axis:
- Take only `ThalwegRank::Channel` lines backed by a `#255` bank pair.
- Keep the pair's width and mark the axis origin as pair geometry with profile status **`Insufficient`** (do not relax `#238`'s depth-evidence bar).
- On `US5FL7JY`, `channelsOnly` already yields **`8` pairs and `8` channel lines** covering both river branches.
- Note: in `src/densify.cpp:863`, `#118` (`findThalwegs`) currently runs after `buildTensionSurface`, yet it only consumes `base.tin` and `out.forms.channels` (`#255`), so that geometry is already available at classification time.

## Verification & regression checks

- Regression test on `US5FL7JY`: both river branches covered, zero land crossings.
- Existing controls stay clean: `US5AK2HT` (1 continuous N–S axis `n=581`), `US5AK1NB`, `US5VA1KT`, `US5LMOEE`.
- `ctest` passes and `dangling_interior_ends == 0`, `isobath_on_land == 0`.
