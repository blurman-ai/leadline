# 191 — Rebuild the Stage-4 product surface on derivative-aware spline heights

> **Closed 2026-12-18 as superseded: DECISIONS 2026-12-14 rereads the 2026-12-08 height-evidence contract under the fixed surface model (evidence enters through the controls, not heights written past the relaxation); #172, which it blocked, closed on 2026-12-14. Measurements below stay as evidence.**

- Stage: 4
- Module: INTERPOLATE / VALIDATE
- Complexity: hard — product architecture, spline/slope height solve, wall-depth contract, regression + corpus evidence
- Depends on: #161, #171
- Blocks: #172 re-run/author verdict, #170 re-decision, #173, #174
- Wave: corrective Stage-4 rewrite; run before any downstream Stage-4/5 work
- Touches: src/interpolate/, src/densify.{h,cpp}, src/validate/, tests/, tools/crossband_bench.cpp, tools/headline_stage4.cpp, backlog/glm/derivative_height_contract/ (new evidence), DECISIONS.md
- Executor: agent implementation + evidence; author reviews the new Stage-4 gate before closure/default claims
- Filed: 2026-12-08 (author stopped forensic analysis and ordered the derivative-aware rewrite)
- Start date: 2026-12-08

## Goal
Rebuild the Stage-4 product surface so inserted/free vertices receive heights from explicit derivative-aware geomorphological evidence — slope direction, normals/gradients/tangents/curvature, and/or a cited spline built from them — rather than silently inheriting coplanar P1 planes. The existing spline/gradient/census work must become part of the product height decision, not remain quarantined as display or validation machinery.

## Why (evidence)
Git archaeology on 2026-12-08 showed that least-squares gradients, edge-Hermite/Nielson, Clough–Tocher, Hörmann strip profiles, and tensioned continuous-curvature splines exist in the project, but the canonical insertion path drifted into mostly coplanar P1 resolution scaffolding. The GR3CFQQK shelf/pit artifact made that visible: the product can increase mesh resolution without actually changing surface shape. The author decided not to spend more time isolating the old defect forensically; the corrective action is to rebuild Stage 4 around the intended derivative-aware mechanism and redo the affected evidence.


## Mandatory first gate — blind-pit synthetic fixture before any broad rewrite/corpus

Use the existing verification seabed line as the shortest controlled experiment, but add a **blind-pit variant**:
the Gaussian pit remains in hidden truth and produces its closed 10 m contour ring, while no cartographic sounding
inside the pit footprint is present in the chart. The current fixture deliberately adds a bottom sounding; the new
variant must omit it without disturbing the existing recoverable fixture.

Why this is the right first gate:

- the input evidence is realistic and minimal: a closed 10 m ring in an otherwise sloping seabed;
- the interior is underdetermined in exact depth but not qualitatively ambiguous: crossing the ring inward should
  continue downward, not become an artificial flat 10 m shelf;
- hidden truth is analytic and exact, so naive/product/new-surface error can be measured without waiting for a
  corpus;
- the failure mode is the same shape as the GR3CFQQK author complaint, but small, deterministic, and cheap.

Implementation order is mandatory:

1. Build the blind-pit fixture and export a focused cross-section/rows through rim → interior → opposite rim.
2. Measure the current naive/canonical baseline and show the artificial shelf/plateau honestly.
3. Implement the derivative-aware height mechanism against this fixture first.
4. Only after the fixture passes, run larger GR3CFQQK/corpus evidence. Do not start with a full corpus run.

Minimum acceptance shape for the fixture (calibrate exact constants from the analytic truth, but do not weaken the
qualitative requirements):

- the chart contains no cartographic sounding inside the pit footprint;
- naive or old canonical demonstrably forms a near-level interior shelf if it does so;
- the new surface inside the closed ring becomes deeper than the rim level in the interior, increases inward along
  representative spokes, and reaches a meaningful fraction of the hidden truth depression rather than staying glued
  to the rim plane;
- no fixture-specific coordinate hack and no truth leakage into the pipeline; truth is validation only;
- uncertainty/confidence must not be used to pretend the shelf is acceptable.

## Architecture direction
- Preferred direction: repair and complete the existing dense-TIN + tensioned continuous-curvature spline line (`src/interpolate/tension_surface.*`) as the shape-bearing product mechanism, or use the insertion scheduler only as topology/scaffolding below such a height solve.
- Do not create another permanent method zoo. The result should be one explainable Stage-4 product height architecture with explicit evidence classes.
- Coplanar P1 insertion may exist only as `p1_resolution_only` scaffolding and must never be counted as geomorphological shape evidence.
- Every shape-bearing inserted/free vertex height must have an auditable evidence class and a measured departure from coplanar P1 (`z - zP1` or an equivalent coplanarity metric).
- Repair the wall-depth/input-height contract before trusting spline evidence: wall nodes must not enter the height solve as accidental depth-zero seabed samples.
- Use the project’s existing public/clean-room machinery where it is valid: Hörmann strip profiles, edge-Hermite/Nielson/Clough–Tocher gradients, slope/census/anisotropy fields, tensioned biharmonic spline. Cite public sources for any non-trivial method chosen.

## Scope
- Choose the smallest coherent product architecture after reading the existing implementation; do not blindly stack CT, Nielson, tension, and scheduler as parallel mechanisms.
- Implement derivative-aware height assignment for inserted/free vertices in the Stage-4 product path. If a full default flip is unsafe, expose the new surface as an explicit registry variant for measurement, but do not call the old coplanar path a successful geomorphology surface.
- Add instrumentation: counts/fractions of height-evidence classes, coplanar fraction, nonzero `z - zP1` coverage, clamp counts, wall-depth resolution counts.
- Add a focused synthetic regression where a slope entering a face/strip must not collapse into an artificial flat shelf unless a source constraint requires it.
- Re-evaluate the GR3CFQQK depression/profile locally: show old naive/canonical/new surface/truth in one focused figure and state whether the new mechanism behaves mechanistically as intended. Matching truth exactly is not required if evidence is absent, but artificial shelf behaviour must be explained and tested.
- Run corpus evidence with naive and geometry-only insertion controls. The report must separate mesh-resolution effects from height-evidence effects.
- Do not close #172, do not promote a default, and do not decide #170 in this ticket. Produce the corrected machinery and evidence needed for those re-runs.

## Definition of Done
- [x] Blind-pit fixture exists, is truth-clean, and the new surface passes its slope-continuation/non-shelf acceptance before broader evidence is run.
- [x] One documented Stage-4 height architecture is implemented or a precise blocker is recorded; “CT exists elsewhere” is not closure.
- [x] Every inserted/free vertex height carries an explicit evidence class; audit/summary proves the coplanar/P1 fraction and nonzero height-effect coverage.
- [x] The wall-depth input contract is fixed or ruled out with evidence; no accidental depth-zero wall nodes participate in the height solve.
- [x] Slope-continuation regression test detects the artificial-shelf failure mode.
- [x] Focused GR3CFQQK evidence is archived under `backlog/glm/derivative_height_contract/` and shows naive/product canonical/tension/truth; see the caveat in the current-state note.
- [x] Corpus evidence compares naive, resolution-only and raw-topology controls, final canonical, and dense tension (frozen 17-pair crossband corpus, 102/102 cells, 0 failures); the report separates mesh-resolution, raw-height, tension-solve, and strip-allocation effects.
- [x] Debug `ctest` green; scoped lint green; no regression in exact-predicate/originals/bracket invariants.
- [x] DECISIONS.md records the chosen architecture, rejected alternatives, and what must be re-run next. #172 remains open pending the new author gate.

## Rules
Work in branch `t/191-*` (own worktree). Stay inside **Touches**; report necessary deviations exactly. Do not merge, do not create a PR, do not push master. Commit and push only the `t/191-*` branch. Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.


---

## Current implementation state (2026-12-09, not closure)

The ticket remains open. The controlled blind-pocket mechanism, the exact GR3 causal separation, and the frozen
crossband corpus comparison are done; author gate review is not.

What exists now:

- the zero-candidate mechanism was instrumented in `blind_pit_scheduler_zero_prebootstrap.out`: all 68 blind-ring
  interior faces were flat, coarse insertion stopped at `flat_face`, ear insertion stopped at `no_polarity`, and
  the scheduler generated zero interior candidates;
- a generic closed-blind-pocket topology bootstrap exists in the insertion scheduler. It is driven by chart
  geometry/evidence only: evidence-free closed contour ring, consistent exterior slope, deterministic initial
  mesh-face centroids, exact strict-inside predicates, ring-width spacing, no truth and no fixture coordinates;
- the blind-pit product gate passes through canonical itself: `shelf=0/31`, maximum reconstructed depth about
  10.8 m versus hidden centre truth 12.1631 m, recovery about 36–37%; naive and strip remain on the artificial
  10 m shelf;
- canonical inserted-node heights are solved by the derivative-aware tension spline on the scheduler topology.
  Scheduler topology/evidence bits are merged into the final audit instead of being overwritten by the spline;
- canonical insertion now uses the already existing sounding-calibrated Dean strip-profile evidence class for
  spanning candidates, and the scheduler default budget is 4096. This is not a registry/default flip: the product
  remains `canonical`; `tension` remains experimental;
- `canonicaltopo` exists only as a diagnostic non-registry raw-topology control used by measurement tools;
- untyped ENC/COALNE walls remain at coastline datum 0 in surface paths. Geometry does not infer wall type from
  water on two sides. Full typed-wall/input repair remains #192 item 1;
- exact GR3 allocation evidence is archived in `gr3_allocation_diagnostic.txt` and
  `gr3_allocation_diagnostic_profile.txt`. At budget 1024 strip-profile allocation places zero insertions in the
  source-visible depression capsule; resolution-only budget 8192 reaches the broad capsule but leaves only five
  inserted nodes in the 250 m core. Candidate generation exists inside the region, but resolution-only coarse
  candidates carry zero isobath benefit and are not preferentially allocated to the depression;
- exact GR3 causal rows/figure are archived in `gr3_headline/budget_ablation/`. Recovery of the mean naive depth
  deficit in the fixed 3.9–4.45 km validation window:
  - canonical 1024 resolution-only: 1.8%;
  - canonical 4096/8192 resolution-only: about 20.7%, then plateau;
  - raw topology control without shape heights at 4096: about 0%;
  - raw topology control with strip-profile heights at 4096: 33.4%;
  - final canonical 4096 with strip-profile evidence plus tension solve: 48.0%;
  - dense tension reference on the same single profile: 40.0%.

Causal conclusion: the broad evidence-bearing depression failure was not a missing truth-fitted filler. It was a
combination of topology starvation at 1024, non-evidence-bearing resolution allocation, and failure to wire the
existing Dean strip-profile height/benefit evidence into canonical. That evidence uses adjacent source contour
rungs, strip width, and cartographic soundings, calibrated by Shepard IDW. Final heights remain the
derivative-aware tension spline on the same scheduler mesh.

- post-#192 typed-wall validation on merge head `d3418b7` (`gr3_headline/postwall_typed/SUMMARY.md`):
  charts regenerated from raw `.000` with the typed converter — GR3CFQQK carries 366 walls, all COASTLINE 0,
  zero SLCONS quays; all three exact GR3 controls byte-identical to the accepted rows; blind-pit metrics
  byte-identical; causal ordering unchanged; `wall zero-datum` symptom retired — input assembly owns typed
  wall depths at ingest. Legacy-input backward-compatibility rerun kept separate in `gr3_headline/postwall/`;
- frozen crossband corpus evidence (5 tune + 12 holdout pairs x 6 variants; `corpus191_controls/`, frozen
  #154/#167 summarizer): final canonical is the only variant passing the frozen shape-first verdict rule on the
  holdout file — shape geomean 0.9594, ci95 [0.9217,0.9927], no chart worse than +5%, guard worst 1.0002. Causal
  controls on the same corpus: mesh resolution alone 0.9827; raw strip-profile heights without the tension solve
  are guard-hostile (worst +10.4% on US3EC08M__US5BALAE) and buy no shape (0.9902); the tension solve is the
  dominant shape term and repairs the guard (canonical worst 1.0002); strip allocation adds robustness rather
  than mean score (tighter interval, clamps 2218 vs 7729 resolution-only, no NO3B1208 guard regression).
  Dense tension reference itself fails the rule (shape +6.2% on AU439145; +14.6% guard regression on tune
  US3EC08M__US5BALAD). Independence caveat is load-bearing: the frozen split reuses tuned-region coarse charts
  with different truth cells; only NO3B1208 and JP44MONC are region-separated, and canonical is better than
  naive on both (0.9776 / 0.9325) with clean guard.

Do not treat this as promotion. The corpus verdict is necessary-but-not-independent evidence: GR3CFQQK is a
development chart, the mean shape gain over naive is ~4%, and two tuned-region-overlap charts still regress
slightly (+1.4%/+1.1%). The remaining requirement is author review of the Stage-4 gate and the corpus evidence;
the promotion/default question itself belongs to #170/#161 and is not advanced here.

## Backlog hygiene placement (2026-12-09)

Moved from `new/` to `wip/` in the 2026-12-09 hygiene pass because implementation/evidence is merged and the remaining action is the active author gate review recorded in this file. This placement is not closure and does not advance promotion/default claims.

## 2026-12-10 late — open decision: sounding guidance default (evidence complete, verdict deferred to author)

Session measurements after the enclosure-gate commit (`c8a7035`), all on typed corpus pairs with
`crossband_bench`, canonical variant. The sounding guidance term (`tension.soundingWeight`, default 4.0)
is shape-hostile in dose-response EVEN WITH the enclosure gate, and its depth-guard benefit is marginal:

JP44MONC hidden-rung reconstruction deviation (`recon_br_mean`, lower better, naive 123.5, baseline
canonical without the term 115.1):

| soundingWeight | recon | ref |
|---:|---:|---:|
| 0.0 | 118.2 | 94.3 |
| 0.5 | 122.0 | 95.0 |
| 1.0 | 123.2 | 95.1 |
| 2.0 | 127.1 | 94.7 |

Zero-weight cross-checks: US3EC08M recon 181→170 (better than naive 177) at guard rmse 0.984→1.010
(naive 1.011); GR4APP12 recon 118.1→118.7, guard 8.090→8.149 (naive 8.231). v2 fixture channel axis
with weight 0: 11.0–12.07 m vs 12.0 truth (with weight: 11.7–12.09) — the allocation spacing cap, not
the guidance, is the load-bearing channel mechanism, but guidance adds ~0.5–0.7 m mid-channel depth.

**Open questions for the author (do not resolve unilaterally):**

1. Default `soundingWeight` → 0? Project doctrine (CLAUDE.md §5: depth RMSE is a guard, shape is the
   objective) says yes; the cost is partial mid-channel depth loss and slightly worse guard rmse.
   Alternative: redesign guidance symmetric / enclosed-target-only instead of deleting.
2. Does zeroing guidance raise shelf-at-rung counts (flat floors)? Guidance pulls surfaces off rung
   levels deep-ward, so part of the measured floor improvement may be an artifact of the broadcast
   itself. Needs the gated flat-floor census comparison (in progress 2026-12-10 night) plus a
   weight-0 census before deciding.
3. Clamp-gate (enclosure gate extended to the strip-bracket widening permission) is implemented and
   test-green (506/506) with no measured shape or guard effect either way — committed as hygiene or
   dropped, both defensible; it closes the symmetric leak in principle.
4. Residual JP44 gap (118.2 at weight 0 vs 115.1 baseline) is unexplained — attributable to the
   allocation cap or the v1 height-evidence change; not yet isolated.
5. US3EC08M regression is only partly explained by guidance: canonicalres (resolution-only + solve)
   at 1.128 remains the worst decomposition cell; insertion budget saturates at exactly 4096 nodes on
   dense charts, so the spacing cap redistributes rather than densifies there.

## 2026-12-11 — what next (ordered plan, pick up here)

State: master `cf09195` pushed. Allocation cap + enclosure gate (guidance and clamp) shipped.
Evidence base: `backlog/glm/flat_floors/corpus_gated/` (w=4), `corpus_sw0/` (w=0), GLM pit-census
report in `leadline_glm_night_pits/backlog/glm/pit_census/REPORT.md` (unfinished, TODO-FINAL).
Failed experiment recorded: depth-class affinity kernel 2026-12-11 — no effect (zP1 self-masking
inside enclosed areas), reverted uncommitted. Do not retry that variant.

### A. Author decision pending (evidence complete)
`soundingWeight` default 4.0 → 0. For: dose-response shape damage (JP44 table above), sw0 corpus
shape geomean 0.9669 vs gated 0.9853 with clean guard (worst 1.0007), GLM clean-baseline control
showing the broadcast manufactured defects that never existed at baseline. Against: ~0.5–0.7 m
mid-channel depth in v2 fixture (axis 11.0–12.07 vs 11.7–12.09 at truth 12.0). If yes: flip the
default in `tension_surface.h`, update param-schema hash tests, run full ctest + the two corpus
harnesses, DECISIONS entry, commit.

### B. Next mechanism experiment — profile warp, not node pull (the literature-native direction)
Replace sounding-pull-on-z entirely: deep soundings inside a bracket are evidence for the POSITION
of the deeper isobath, not for cross-slope depressions. Design: warp the strip-profile height
assignment monotonically along the local slope line so the profile passes through the sounding
(Inaba/Gousie slope-line interpolation, Casey & Monahan contour adjustment; monotone by
construction so no pits can form; shape-axis-native because it moves isobath positions, which is
what the axis measures). Steps:
1. Probe first: extract slope-line profiles through the GR4 worst cluster and the JP44 damage
   sites; verify a monotone 1D warp through the soundings would move isobaths the right way.
2. Implement as a strip-height-source modulation (NOT a tension penalty term); keep the enclosure
   gate as the open-slope guard.
3. Measure: JP44/US3 recon (target: at/under baseline 0.932/0.940), GR4 guard + worst cluster
   (≤ +15 m), v2 channel axis (≥ 11.7), flat-floor census unchanged or better.
4. Kill criterion: if recon does not beat plain weight-0 on JP44/US3, the mechanism is dead —
   record and stop, do not stack it.

### C. Open measurements owed
1. US3EC08M: GLM TODO-US3 section (550k rung-flats, 78k DEPARE-evidence conflicts) — is the
   regression chart-coding friction or solve mechanics; canonicalres 1.128 decomposition cell.
2. Residual JP44 gap at weight 0 (118.2 vs baseline 115.1): isolate allocation cap vs the v1
   height-evidence change (build-level A/B, not param sweep).
3. Flat-floor census with weight 0 vs committed (does the broadcast artifact inflate floor gains?).
4. GLM pit-census corpus table completion + commit of its uncommitted instrument fixes.

### D. 4096 insertion-budget saturation on dense charts (US3) — unexamined design input
The cap redistributes instead of densifying when the budget saturates; whether the budget itself
is right for sounding-dense charts is unmeasured.

## 2026-12-11 resolution: decision A executed in strengthened form — broadcast deleted

The author ruled the mechanism wrong in principle ("каналы восстанавливаются вдоль по линии, впадины —
кратером от изобаты, которая может огибать лишь частично") and ordered it burned. Done in master
`4b9982d`: `addSoundingGuidance`/`soundingWeight`, the enclosure-octant machinery, and the clamp
bracket widening all deleted; solve back to the `8ea0e20` formulation; allocation cap stays. v1/v2
tests recalibrated to honest capability (v2 axis 11.10–11.99 of 12.0; v1 downstream bed does not
recover — the open gap this ticket's experiment B must close). Doctrine + dead-end recorded in
DECISIONS 2026-12-11 and JOURNEY 2026-12-11. GLM's pit census finalized in branch
`glm/night-pit-census` (`b70b7bb`): confirms baseline defects ranked — GR4 +10.5 m open-slope strip
departure, NYC rung-seeking flats, US3 neither-minima; tension worse than canonical on every census
axis, evidence against #170 promotion. A doctrine audit of partial-enclosure crater deepening +
hydrographic bank/depression sounding practice is commissioned as a docs/refs digest.

## 2026-12-11 author refinement: extremum-cap shaping + fractal calibration (steps after B)

Author, verbatim idea: apex of a reconstructed bank/pit must be neither sharp (cusp on the deepest
sounding) nor a plateau — spline-rounded, with cap size proportional to the feature radius, exposed as
a tunable; later, fractal calibration of roughness from the chart's own data. Literature anchors found
the same day: cap-size ∝ feature radius ≈ Wood scale-dependent morphometry + geostatistical variogram
range (form of rounding is parametric, amplitude still read from the evidence profile — the distinction
that separates this from the dead radial crater); fractal calibration ≈ Burrough 1981 (Nature) /
Mark & Aronson 1984 fractal dimension from variogram, power-variogram Kriging — measurable directly
on the project's existing strip-profile forest. Ordered as: B1 profile warp → B2 extremum cap
(spline rounding, radius-proportional, tunable) → B3 fractal roughness calibration.
