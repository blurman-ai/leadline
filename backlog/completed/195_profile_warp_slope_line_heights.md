# #195 — slope-line profile warp: heights from evidence position, not depth pulls

## Closed 2026-12-14 (author): superseded and split

The surface model is fixed (BRIEF §1.1, DECISIONS 2026-12-14): insert one point → local re-triangulation →
local relaxation, greedily. The B1 doctrine below ("height-source modulation, not a solve penalty")
conflicts with it. The ticket had also grown past one agent-day. The work continues as:

- #198 — shape measurer defects (segment order, empty PASS, a sample that moves with the candidate);
- #199 — derive "near a source-isobath break" from chart density;
- #200 — local relaxation inside the insertion loop;
- #201 — inverse experiment: what the model can reach on two frozen sites.

The uncommitted inverse-study work (experimental flags, study log, measurement audit, scratch measurers)
is preserved in the archive branch `codex/195-inverse`, commit `c927e09`; it is not for merge.

Everything below is history and evidence.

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

## Findings of the contour-hinge study (2026-12-13)

Evidence: `backlog/glm/hinge_study/REPORT.md` (branch `glm/night-hinge`); the solver rule is DECISIONS
2026-12-13. Nothing below changes the DoD of this ticket; the re-scope at the end is a proposal for the author.

- The three "layers" behind zone B (scheduler starvation, contour hinge, harmonic share) were measured on
  2026-12-11/12 with a dense solve that is not converged at the product cap of 250 PCG iterations. Layer 2 does
  not hold: at 5000 iterations every hinge release is worse than the control in zone B (194–208 m against 114)
  and adds 9–11 reconstructed components. Layer 1 is true as a description and not a cause. Layer 3 holds in
  part: tensionScale 10 is worth 1–2 % at converged default nodes.
- Zone B (hidden 100 m isobath of GR4APP12, 82 samples), at converged default nodes: 105.7 m at tensionScale
  2.5, 101.2 m at tensionScale 10. Dense nodes make it worse (113.9 and 156.3). The zone has no independent
  truth (it lies outside the truth cell), so it is a diagnosis site, not a score.
- Giving the shoulder its nodes (13 instead of 0, geometry-only control) makes zone B 8 m worse. The
  strip-profile heights are worth 8–11 m at the same nodes, which agrees with this ticket's premise that the
  missing piece is height evidence.
- The committed P1-kink rule (`--tension-contour-kink-hinges`, default off) moves zone B by −3.4 m on dense
  nodes and adds three components; on default nodes it changes nothing in zone B and is 2.5–3.3 m worse in both
  directions. It is a diagnostic, not a candidate.
- The truth-isobath tripwire at US3EC08M__US5BALAF is an instrument effect (a pocket lying exactly at the
  level; the two surfaces differ by at most 8.6 mm), not a height-source failure. The 2026-12-12 cell
  "charts-agree zone, 178 points, 884 against 214 m" is not reproduced with this tooling: the site sits in the
  disagreement zone.

**Proposed re-scope (author's decision).**

1. A convergence criterion for the solve and the true residual in the product log, before any dense-solve
   claim is repeated (DECISIONS 2026-12-13, "Next").
2. The instrument: truth samples inside a pocket that lies exactly at the level, reported separately from
   ladder terraces.
3. AU439145 measured again (#196): until then every corpus table covers 14 of 17 pairs.
4. Then the height source for shoulders between a contour and nearby soundings, judged at convergence on the
   four test charts.
