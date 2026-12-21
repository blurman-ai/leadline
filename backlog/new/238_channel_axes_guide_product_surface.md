# 238 — Channel axes guide the product surface by default

- Stage: 4 product surface (landform → surface link)
- Module: `src/interpolate/tension_surface.*` (skeleton-axis thalweg guidance), landform axis detector
- Depends on: #237 research candidate rI3
  (`backlog/glm/237/session3/candidates/axis_prototype_rI3_final.py`), #170 hold-out gate (how
  `tension` became the default), `--tension-thalweg` (P6+P7, opt-in since 2026-12-07)
- Filed: 2026-12-21 by the author's request
- Complexity: hard (split below)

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
3. **Make it the default** with a dated `DECISIONS.md` entry recording the evidence, the old and
   new defaults and the rollback condition. **No new opt-in flag is left behind:** the result is
   default-on or the code is removed (see #239).

If 1 shows no gain, record the negative measurement. Then decide in #239 what happens to the
landform track's flags and code.
