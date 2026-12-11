# #195 slope-profile warp probe — first measurement

## Verdict

The probe does **not** refute the monotone-warp hypothesis. It supports it as a height-source
candidate, with two blocking design facts now measured rather than guessed:

1. the support must be local; kilometre-scale along-strike pooling mixes neighbouring morphology and
   produces depth/order conflicts;
2. the v1 continuation depends on the actual slope line. A straight section along the truth-gradient
   direction works; the automatic nearest-rung direction at the flat downstream bed does not.

No solve or insertion mechanism was changed. The only production-code touch is visibility of the
existing strip-power calibration helpers so the probe measures the same profile family the scheduler
uses.

## v1 downstream bed

Command:

```
./build/debug/slope_profile_probe --scene v1 --at 415.4239727447263 950 \
  --dir 0.145 0.989 --length 800 --corridor 20 --step 10
```

Result (`v1_truegrad_c20.out`): naive `20.000`, canonical `20.033`, contour-only continuation `na`,
warp `25.436788`, analytic truth `25.429778`. The positional evidence chain is monotone:

| depth | kind | s m | lateral m |
|---:|:---:|---:|---:|
| 15.00 | contour | -233.1 | 0.0 |
| 20.00 | contour | -189.3 | 0.0 |
| 23.19 | sounding | -150.7 | -6.5 |
| 24.17 | sounding | -101.2 | 0.8 |
| 24.79 | sounding | -51.7 | 8.0 |

Sensitivity: corridor 20/40/60 m gives the same monotone warp; corridor 80 m admits the 21.64 m
sounding 70 m off the section and breaks ordering. Direction 0.2,1 also works; direction 0,1 and the
automatic nearest-rung direction do not. This is evidence that the warp can carry the amplitude, and
simultaneously a measurement that slope-line construction/allocation is part of the missing mechanism.

## GR4APP12 census sites

Command pattern:

```
./build/release/slope_profile_probe \
  --chart data-local/crossband_typed/GR4APP12.chart \
  --truth-chart data-local/crossband_typed/GR5V6K03.chart \
  --at ... --length 1500 --corridor 300 --power-radius 600|1000
```

Normalized strip-power warp, radius 600 m (full output `gr4_power_all_r600.out`):

| query | truth | canonical | power base | warp | warp-truth | monotone |
|---|---:|---:|---:|---:|---:|:---:|
| (19877.0,21472.0) | 154 | 175.401 | 168.875 | 166.597 | +12.597 | yes |
| (19321.8,21711.7) | 51 | 89.155 | 87.550 | n/a | n/a | no |
| (18745.6,20811.7) | 130 | 138.067 | 130.709 | 126.271 | -3.729 | yes |
| (19317.6,21033.8) | 154 | 161.610 | 153.232 | 153.737 | -0.263 | yes |
| (18889.1,20955.9) | 122 | 132.906 | 124.498 | 125.056 | +3.056 | yes |
| (19056.4,21012.6) | 126 | 139.959 | 132.910 | 133.861 | +7.861 | yes |

For the five sites where the local warp is monotone, mean absolute truth error falls from `12.39 m`
(canonical) to `5.50 m` (warp). Radius 1000 m gives the same ordering of outcomes
(`gr4_power_all_r1000.out`); radius 300 m usually has no support; radius 2000 m admits enough distant
evidence to create ordering conflicts at some sites.

The worst shallow-truth site `(19321.8,21711.7)` remains unresolved: nearby coarse soundings at 54/61 m
exist, but their projected positions conflict with the 50/100 m contour order. That is a measured
allocation/slope-line conflict, not absence of depth evidence.

## Negative control learned during probe construction

The first version of the probe used piecewise-linear interpolation of depth versus section position.
That is not the existing strip profile and was rejected as an instrument artifact: at the 154 m truth
site it linearly filled the 147→200 m interval and produced 178.5 m, inventing a shape the power strip
profile does not imply. The table above therefore uses the normalized `(u,t)` warp of the existing
`u^p` strip family, not that positional-linear control.

## Implementation consequences

1. Extend the existing strip calibration samples to carry `(u,t)` as well as `logP`; the warp probe
   currently recomputes those values independently.
2. Implement deterministic local piecewise-monotone warp construction. Conflicting evidence must be
   diagnosed and excluded by a declared rule, never averaged into a radial depth pull.
3. Measure support radius as part of the implementation; 600/1000 m are the informative starting sweep
   on GR4, not a chosen constant.
4. v1 requires open-rung continuation beyond the deepest charted contour. The current scheduler does
   not even allocate such faces because they lack a bracketing rung pair; profile warp inside existing
   strips alone cannot fix that pin.
5. Only after those two pieces exist is it meaningful to run the ticket's JP44/US3/GR4/depth-guard/v2
   kill-criteria ladder.

## Implementation checkpoint 2026-12-11 — in-bracket warp fails the shape gate in its current form

A default-off experimental implementation was built and measured:

- scheduler candidate heights can now use a nearest-first monotone positional warp inside existing strip brackets (`--sched-profile-warp`);
- ordering-conflicting farther controls are excluded deterministically;
- audit/evidence carries `kProfileWarpedStrip`;
- because canonical `harmonicWarmStart` overwrites free-node initialization before PCG, scheduler heights alone are not a real final height source. A separate default-off diagnostic soft target (`--tension-profile-warp-weight`) was added only to measure what happens if the warped heights enter the elastic solve.

This is an architecture finding, not a preference: the ticket's “height-source modulation” cannot be tested merely by changing candidate heights in the current canonical pipeline.

### Fresh same-binary measurements

GR4APP12→GR5V6K03, canonical control / scheduler-warp / scheduler-warp + soft weight 4:

- depth RMSE: `8.157 / 8.156 / 8.132` — no depth-guard regression;
- hidden-rung bracketed mean: `118.745 / 119.866 / 126.304` — worse;
- census truth errors at the reference points improve in several places under soft guidance, e.g.
  `(19877,21472)` `+21.48→+16.02`, `(18745.6,20811.7)` `+8.07→+5.21`,
  `(18889.1,20955.9)` `+10.91→+7.04`, but not below the ticket's +5 m criterion;
  the conflicted shallow-truth site `(19321.8,21711.7)` remains `+38.14`.

JP44MONC hidden-rung, control / soft4 / soft1: `117.653 / 118.704 / 118.324` — fails the strict beat-118.2 criterion and moves away from the 115.1 target.

US3EC08M→US5BALAD reconstruction, control / soft4 / soft1: `170.303 / 175.306 / 170.266` — weight 4 is a clear regression; weight 1 is neutral within noise.

### Interim verdict

The evidence-profile warp is real signal at census points, but the current insertion allocation and height integration fail the ticket's shape-first kill criteria. This is not yet a refutation of the slope-line doctrine; it is a negative result for the implemented allocation/integration path. The next experiment must separate and fix, in order:

1. allocation: insertion must remain at the positions where the warp displaces isobaths, not migrate away because point benefit falls;
2. height contract: canonical tension needs an explicit evidence-target mechanism if inserted heights are meant to matter (the warm start currently erases them);
3. open-rung continuation: still unimplemented; do not claim the v1 downstream-bed criterion from this experiment.

All product defaults remain unchanged: both warp knobs default off/false.
