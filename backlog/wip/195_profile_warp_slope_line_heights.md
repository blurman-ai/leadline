# #195 — slope-line profile warp: heights from evidence position, not depth pulls

## Scope from 2026-12-14 (author) — read this first

The surface model is fixed (BRIEF §1.1, DECISIONS 2026-12-14): insert one point → local re-triangulation →
local relaxation, greedily. The B1 doctrine below — "implement as height-source modulation, not a solve
penalty" — conflicts with it and is **superseded**: a profile-warp height may only rank or initialise a
candidate, or feed a control (slope targets at contour vertices); it never becomes a node's height past the
relaxation. Everything below this section is history and evidence.

#195 now means the work that answers: **which settings of the model's controls give correct and beautiful
isobaths, where, and why.** In order:

1. **Measurers first.** Fix the defects found on 2026-12-14 with tests: max-turn depends on segment order
   (NO5D1211: 67.53° vs 82.95° for the same segments reversed); an empty filtered sample reports `PASS`;
   `kink-split` changed the scored sample (1 688 points of the same hidden JP44MONC 10 m isobath dropped).
   Every candidate is scored on one frozen sample. **Derive *near*:** the distance from a break of a
   source isobath within which a synthetic isobath may break (BRIEF §0.1), as a function of the chart
   density — contour vertex spacing, distance to neighbouring isobaths, soundings. Today
   `phi_allow` uses `R ~ 2 x median contour link`, a chosen constant; replace it with the derived rule
   and show on real charts that it excuses the breaks a hydrographer would keep and no others.
2. **Bring the code to the model.** Relax locally inside the insertion loop and choose the next candidate on
   the relaxed surface; relaxation length in metres, not in chart-wide median edges. Invariant tests and a
   gate image as usual; the product default changes only through #161.
3. **Inverse experiment on the model.** With the hidden isobath visible while scoring ("with answer"), find
   what the model can reach: families of valid control settings, their sensitivities, the spatial scale on
   which settings must vary, and the places it cannot reach. Shape and position together, worst place first.
   Freeze each discovered site for later comparisons.
4. **Blind step.** Only then: choose the controls from visible relief without the answer, judged on blind
   hold-out.

The kill criteria of the B1 spec below (mean recon distances such as JP44 118.2) are guard readings, not the
gate.

**Status:** WIP. **Implementation checkpoint 2026-12-12:** the first default-off in-bracket warp is measured and FAILS the shape gate in its current allocation/integration form: GR4 hidden-rung 118.745→125.436 even at diagnostic soft weight 1, JP44 117.653→118.324, although several GR4 census truth errors improve. Do not continue to open-rung continuation or corpus promotion until allocation and the canonical height contract are fixed; see `backlog/glm/profile_warp/REPORT.md` implementation checkpoint. **Probe checkpoint 2026-12-11:** step 1 is positive but conditional; see
`backlog/glm/profile_warp/REPORT.md`. Do not close as a negative: local normalized power-warp improved
5/6 GR4 census reads (mean abs truth error 12.39→5.50 m where monotone) and the v1 y950 evidence-warp
hit truth (25.437 vs 25.430). Implementation must solve local evidence support/conflict selection and
open-rung allocation before the kill-criteria ladder. **Spawned from:** #191 plan-B (2026-12-11), doctrine DECISIONS 2026-12-11,
dead-end JOURNEY 2026-12-11, literature digest `docs/refs/HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md`
(+ critical review §H). **Depends on:** nothing — master `05dbb36` is green and pushed.

## Why

Measured gaps nobody owns, all the same shape-class — depth must flow along slope lines and does not:

1. GR4APP12 open slope: BOTH product surfaces carry a +10.5 m departure from the strip-proportional
   read on a featureless concave slope (pit census, `glm/night-pit-census` b70b7bb).
2. v1 natural channel: bed deeper than the last charted rung does NOT recover (honest pin in
   densify_test — err down to −5.4 m at y950).
3. v2 dredged channel: mid-reach residual −0.9 m (y450), inversion at y550.
4. JP44 hidden-rung recon residual: 118.2 vs baseline-era 115.1 (allocation/height-evidence split
   unresolved — measurement debt C of #191).

## Doctrine (citation-locked, do not widen)

- A sounding is evidence for the POSITION of isobaths on the slope line through it, never a depth
  pull on neighbours (Inaba/Gousie monotone slope-line interpolation; Hörmann strip machinery).
- Monotone continuation is the default; flattening needs evidence, not the other way round
  (Ware 1998 anti-terrace; contours-always-close map reading — digest §H).
- Partial wrap of an isobath licenses inward continuation and axis orientation — never amplitude.
- Amplitude comes only from the evidence profile itself; uncertainty goes to the confidence field.
- Extremum caps: spline-rounded, size ∝ feature radius (B2, after B1); fractal roughness calibration
  from the chart's own strip-profile variograms (B3, after B2). Anchors: Wood scale morphometry,
  geostatistical variogram range, Burrough 1981 / Mark & Aronson 1984.
- FORBIDDEN shapes (recorded dead ends, do not re-propose): radial broadcast of depth values in any
  kernel shape (burned 4b9982d); depth-class affinity weighting (measured, rejected); enclosure
  octant gates feeding solve permissions (burned with the broadcast).

## B1 experiment spec

1. **Probe first** (no mechanism yet): extract slope-line profiles through the worst GR4 departure
   sites and the v1 bowl — verify the monotone-warp hypothesis on data before writing solve code:
   does the strip profile through the deep soundings, warped to pass through them, remove the
   departure while keeping isobaths on evidence positions?
2. **Implement as height-source modulation, not a solve penalty**: inserted free nodes on a slope
   line get strip-profile heights warped to pass through sounding evidence positions (piecewise
   monotone warp of the existing Hörmann/strip profile — the project already owns the strip
   machinery; the warp must stay monotone by construction so pits are impossible).
3. **Measure with kill criteria** (the experiment dies honestly if any fails):
   - JP44 hidden-rung recon must beat 118.2 (weight-0 pin); target ≤ 115.1.
   - US3 recon must not regress vs 170.x pin; GR4 open-slope strip departure must shrink below +5 m
     at the census reference points.
   - Depth guard corpus-wide: worst ratio ≤ 1.02 (the standing tripwire).
   - v2 channel axis: no degradation of the 11.10–11.99 pin; v1: measurable improvement toward truth.
4. **Corpus verification** through the established harness (backlog/glm/flat_floors/corpus pattern),
   then the #161 promotion artifacts if it survives: holdout report + DECISIONS entry.

## Rules for the implementing session

- Debug builds, `ctest` green before every commit; small commits; `run_capped.sh` for heavy runs.
- Do not weaken pins: v1/v2 tests are honest capability statements — improving them is welcome,
  loosening is forbidden.
- Clean-room tripwire is hot on this ticket: every non-trivial form needs a citation in GLOSSARY or
  the digest; if you cannot cite it, STOP and record the gap instead of implementing.
- If the probe (step 1) refutes the hypothesis, close the ticket with the negative result — that is
  a legitimate outcome and saves the implementation cost.
