# 123 — Why the geo (MLS) field loses to P1 on VERIFIED case-1 slopes; try a measured fix

- Type: investigation + one measured algorithm/param change (author steer 2026-07-11:
  "понять почему гео хуже на нормальных данных и попытаться изменить алгоритм или параметры")
- Instrument: #122 point microscope (`point_lab v2 --at X Y --z geo`) — ctx line + corner traces.
- Action surface: `src/interpolate/aniso_estimator.{h,cpp}` LEAVES the #122 freeze for this task
  only; the #122 instrument itself stays frozen (промер comparability).
- Related: #063 (ancestor spike; CT/tension answered by #117), #117 (mechanisms, hScale sweep —
  DO NOT re-run), HANDOFF_GEOMORPH §1 (hLocal-v2 KILLED), ALGO_WIKI (HSS = measured case-1
  replacement path between contours).

## Промер (check sounding)

The 22-point battery on the v2 verified scene, machine-selected & analytically verified
(scratch `battery_select.py`, mirror of `verifSeabedDepth`; strata margins: channel clearance
>70 m beyond footprint, bank ring by truth∈(7.9,9.9)):

- **A** (6 pts): Dean sounding-free strip, rungs 2–5 m — the case-1 profile home (no soundings).
- **B** (6 pts): Dean slope rungs 5–10 m — soundings present.
- **C** (8 pts): bank flank inside the 10 m ring (crest sounding 7.83 at r=0, ring at r≈85–88).
- **D** (2 pts): channel-wall shoulder (near-footprint; NOT "normal slope" — kept as contrast;
  the earlier "clean slope (640,80)" turned out to be D — selector gradient filter had picked
  wall-adjacent points, fixed by footprint-clearance criterion).

Per point: errN = naive−truth, errG = geo−truth, errH = hss−truth + 3 corner traces.
DoD: (1) per-stratum table of errN/errG/errH with geo-vs-naive win/loss counts; (2) the LOSS
mechanism named from traces (not narrative); (3) ONE change tested, judged by the SAME battery:
strata where geo lost must improve, strata where geo won must not regress (worst-case rule).

## Facts so far (tool-printed)

- C1 (320,700) truth 9.399: errN +0.198, errG +0.303 — geo pulls DEEPER while truth is
  shallower; all 3 fits want deeper; ring depth range [7.79,15.00] — the k-ring stencil crosses
  the bounding 10 m isobath into the deep shelf (k-ring hops on sparse TIN ≫ feature size).
- D1 (640,80) truth 2.785: errN +1.676, errG +0.938 — geo halves the wall-shoulder sag
  (right direction, ~×0.5 magnitude: fits want −0.73..−1.22, delivered Σ −0.74 after coh·λ).
- Estimator code (read 2026-07-11): correction = Σ λᵢ·cohᵢ·(clampᵢ(mlsᵢ(q)) − naive);
  stencil = kRingNodes(k=2) from each corner, walls block; bandwidth h = meanIncidentLen(v)
  (af.hLocal EMPTY on this path) × hScale(=1.0); clamp = stencil depth range, NOT chart bracket.

## Candidate levers (pick ONE after battery, cite public source)

1. **Bracket-scoped stencil**: drop k-ring nodes whose depth is outside the face-corner depth
   span (chart-native locality; Hormann 2003 between-contours framing — fits stay in the strip).
   Expect: C flips sign (deep-shelf nodes excluded); A degrades to ~naive (strip has no interior
   depth info — honest silence; HSS is the measured strip answer per ALGO_WIKI/091).
2. **Fit-residual gate** (LOESS-style goodness-of-fit; Cleveland 1979): zero the correction when
   the weighted quadratic residual is large vs local relief — silences trend-following fits.
3. NOT hScale/hLocal re-tuning — measured dead end (#117, HANDOFF §1 item 4).

## Findings (battery round 1, 15/22 valid; A + C4 pick-failed — points sat exactly on
## triangulation edges of the lattice, re-run off-lattice in round 2)

- **C (bank flank): geo loses to naive 6/7.** errN +0.08..+0.39, errG +0.17..+0.58, ALL fits want
  DEEPER at coh=1.00. Mechanism (traces): corner k-rings blow up to 226–302 nodes spanning
  [7.79,15.00] — 1 hop from a 10 m-ring vertex fans across the empty bank top AND out to the deep
  shelf; the quadratic regresses toward the dominant contour-chain level (~10 m). The lone crest
  sounding (7.83) is outvoted ~200:1. Coherence measures gradient-DIRECTION consistency (radial
  ⇒ 1.00), not model adequacy — the built-in confidence gate cannot fire exactly where the window
  is wrong. HSS is even worse there (sounding-blind, per its ALGO_WIKI verdict).
- **B (Dean 5–10 m, soundings present): naive deep-biased** (+0.44..+1.49 — faces reach 12 m
  fairway soundings); geo right-direction but delivers ~30% (λ·coh damping + one trend-poisoned
  corner pulling opposite); **HSS ≈ truth** (|err| ≤ 0.18 on 5/6) — confirms the wiki path.
- **A (Dean strip, sanity pt (800.6,60.7)): naive near-exact** (errN −0.05), geo HURTS (+0.11,
  wants +0.17 at coh=1.00), HSS −0.01.
- **h now printed per corner (new trace column): B corners h=139–245 m — bandwidth 2–3× the strip
  width; C corners h=47–96 m ≈ bank σ=70.** Window ≥ feature, in numbers.
- **Answer to the author's "why":** geo loses where its window covers the whole feature plus the
  far side — the fit follows the large-scale trend / regresses to the contour-chain level, and
  the coherence gate passes it at full strength because the DIRECTION field is perfectly coherent
  there. Where geo wins (B, D1) it under-delivers vs the already-measured HSS base.

## Change under test: cell-declustered stencil weights

`AnisoParams::declusterStencil` (default OFF — production untouched, tests green 2/2 suites),
`point_lab --decluster`. Cite: cell declustering (Journel 1983; GSLIB) — weight / local
multiplicity at h/2, a contour chain counts as one curve, a lone sounding keeps its vote.
Sanity: C1 wants +0.13→+0.01 (harm neutralized, errG +0.30→+0.21≈errN); B3 geo unchanged 8.69
(win kept). Caveat: the microscope's rebuilt AFTER-mesh keeps default params (stage4 is outside
this task's surface) — verdict uses BEFORE-mesh field errors only.

## Round 2 — full 22-point dual battery (OFF/ON), errors = value − truth

| stratum | naive mean\|err\| | geo OFF | geo ON | HSS | winner |
|---|---|---|---|---|---|
| A (Dean strip, 6) | **0.10** (−0.05..−0.15 shallow) | 0.23 (all DEEPER, coh=1) | 0.24 | **0.08** | HSS ≈ naive ≫ geo |
| B (Dean 5–10 m, 6) | 0.69 (deep: faces reach 12 m fairway snd) | 0.44 | 0.38 | **0.13** | HSS ≫ geo > naive |
| C (bank flank, 8) | **0.22** | 0.34 (loses 7/8) | 0.24 | 0.38 | naive; geo_on ties on mean |
| D (wall shoulder, 2) | 2.19 | **1.86** | 2.07 | 2.37 | geo_off (only clear geo win) |

Worst cases (the rule that decides): C8 (250,610) geo_on **−0.75** vs naive +0.39 vs geo_off
+0.33 — declustering over-empowers the crest sounding, fits dive to it (wants −1.5/−1.6, ring
[5,10]); D1 good correction weakens 0.94→1.24. Round-1 geo == round-2 geo_off on all 15 shared
points (default behavior value-identical after the code change).

## Verdict — WIN (Case1 composite beats naive on every stratum)

- **Diagnosis (the author's "why") — CONFIRMED, in numbers and on the gate:** the window-average
  quadratic follows whatever dominates its h=47–245 m window: on A the Dean large-scale deepening
  (geo deepens a near-exact naive), on C the contour-chain level + outer shelf trend, on B the
  12 m fairway soundings across the strip. Coherence (direction consistency) is structurally
  blind to this — 1.00 exactly where the fit is most wrong.
- **First attempt (declustering, Journel 1983): MIXED, rejected** — mean win on B/C but worst-case
  C8 −0.75 crest-dive. Knob kept (default OFF) as промер harness. NOT the fix.
- **The fix — `ZRule::Case1` composite (measured WIN):** HSS between-contour prior EXCEPT where a
  cartographic sounding in q's k-ring pokes shallower than that prior (a shoal the two bounding
  contours cannot express → naive, which carries the sounding node, wins). Flat/wall faces and
  strip-refusals fall back to naive. This is the wiki's prescribed shape ("HSS as prior, soundings
  stay first-class anchors"), now MEASURED per-point. Round-3 battery (p1/geo/**case1**, mean|err|):

  | stratum | naive | geo | **case1** |
  |---|---|---|---|
  | A Dean strip (6) | 0.118 | 0.211 | **0.096** |
  | B Dean slope (6) | 0.689 | 0.440 | **0.128** |
  | C bank flank (8) | 0.217 | 0.338 | **0.217** (=naive, shoal-anchored) |
  | D wall shoulder (2) | 2.19 | 1.867 | 1.976 |
  | **all 22** | 0.498 | 0.470 | **0.320** |

  Every stratum case1 ≤ naive; worst-case non-wall 0.393 (C8) vs naive 1.494 (B3) — **−74%**;
  aggregate **−36%** vs naive, −32% vs geo. Only per-point regression vs naive: A5 +0.09 m (HSS
  undershoots Dean convexity near the deep end — sub-visible). Gate: `gates/123_slope_B3_{p1,case1}.png`
  (P1 z=8.94 drags 1.5 m deep; case1 z=7.38 on truth). Invariant test:
  `point_probe_case1_regime_routing` (bank→shoal-anchored→naive; slope→HSS; deterministic).
- **HONEST caveat (next промер, not yet claimed):** measured on the recoverable-by-design v2
  fixture only. On a real chart with dense soundings the shoal gate may fire widely and collapse
  case1 → naive — a CONSERVATIVE failure (never worse than naive by construction), but the win may
  not transfer. Real-chart held-out-sounding CV (the wiki's US5CA13M/US5NY1CM/US4AK3DA promer) is
  the gate before any production wiring. Wiring case1 into geomorphDepthAt (stage4) is deferred —
  stage4 is outside this task; the composite proven here is the read to port, not the read shipped.

## FULL-FIELD eye (`case1_field`) — the 22-point win DID hide a tail; found and fixed (2026-07-12)

The 22-point battery is a SAMPLE. On the author's steer ("augment the eye if you doubt the
result"), I built `tools/case1_field` (+ `fieldAudit` in point_probe): walk EVERY v2 truth node,
bucket by the Case1 route's own decision, report per-bucket mean|err| for naive/geo/case1, the
worst case1 REGRESSION vs naive, and the count of nodes case1 is >0.25 m worse than naive.

- **First full-field run EXPOSED a catastrophe the sample missed:** in the HSS bucket, case1 was
  worse than naive on **294 nodes, worst +2.27 m** (a +12 m absolute at the channel mouth). Locating
  the worst node (the eye now prints its coords) showed it on the DREDGED CHANNEL wall/mouth: a
  coarse-TIN triangle bridges the shore (0 m) to the 12 m channel bed, HSS reads the strip
  bracketing naive and undershoots the incision by 4 m. Two wrong fix hypotheses died fast on the
  eye (symmetric sounding anchor broke the B win — the deep fairway sounding is a 1-ring neighbor
  188 m away on the coarse slope TIN; deepPull didn't separate). The DATA showed the clean
  discriminator: **faceSpan** — channel-bridge faces span [0,12], genuine slope faces span ≤5.
- **The fix — `faceEscapesStrip` (principled):** HSS interpolates strictly between rungs [l1,l2],
  so its premise holds only where the face lies within its strip. A face with a corner far outside
  [l1,l2] (a shore→channel bridge) is routed to naive. Slope/strip/bank faces lie inside their
  strip and keep HSS. Result: channel **worstRegr +2.27 → +0.85 m**, TOTAL case1 0.307 vs naive
  0.361 (**−15% over the WHOLE field**), 22-point battery win UNCHANGED (A .096 / B .128 / C .210 /
  D 1.976). Test `point_probe_case1_regime_routing` now also asserts a channel node routes to naive.
- **Residual, honestly named:** 277 nodes (~1.5%) still case1 >0.25 m worse than naive, worst
  +0.85 m — HSS UNDERSHOOTING Dean convexity near the deep end of a strip (the known HSS limitation,
  wiki: "convexity partially recovered via eq. 5 slopes"). Mild and bounded, not catastrophic; the
  path to close it is HSS-internal (eq. 5 tuning), diminishing returns. The catastrophic tail is gone.

## Instruments this task leaves behind (the "eye+hands base")

- 22-point stratified battery + analytic verifier (`scratchpad/battery_select.py` mirror of
  `verifSeabedDepth`; criteria in §Промер) — re-runnable by a junior cell with self-checks
  (determinism, truth-match ≤0.05, exit codes; 2×~200 s rounds, ~97k junior tokens total).
- `h=` column in corner traces (the window-vs-feature number, single source of truth).
- `--decluster` knob (A/B промер for stencil weighting).
- Gate pair `gates/123_bank_flank_geo_{off,decluster}.png` (described in
  `gates/123_point_lab_GALLERY.md`).

## REAL-CHART held-out CV (`tools/case1_cv`) — the synthetic win does NOT transfer (2026-07-12)

Author steer: verify banks & pits on REAL charts. Built `case1_cv <chart>`: hold out every 5th
cartographic sounding, rebuild the surface without it, predict naive/geo/hss/case1 at its spot,
classify it bank (shoal, shallower than the surface) / pit (deeper) / slope. mean|err| m:

| chart | class (n) | naive | geo | hss | case1 |
|---|---|---|---|---|---|
| US5NY1CM | bank 83 | 0.935 | **0.872** | 0.856 | 0.907 |
| (n=693) | pit 181 | 1.180 | **1.025** | 1.508 | 1.303 |
|  | slope 429 | **0.213** | 0.228 | 0.862 | 0.550 |
|  | ALL | 0.552 | **0.513** | 1.030 | 0.790 |
| US5CA13M | bank 137 | 1.621 | **1.587** | 1.612 | 1.614 |
| (n=608) | pit 174 | 2.435 | 2.473 | 2.567 | **2.432** |
|  | slope 297 | **0.210** | 0.257 | 0.435 | 0.229 |
|  | ALL | **1.165** | 1.191 | 1.172 | 1.311(hss) |

(US4AK3DA n=27 too sparse to weight.) **Findings:** (1) HSS is CONSISTENTLY worst on real charts —
sounding-blind, and held-out CV tests AT soundings, which sit at cartographic extrema HSS is built
to defer to (the wiki's recorded caveat, now per-feature). (2) case1 tracks naive where its gates
route to naive (neutral on CA) but INHERITS HSS harm where it fires HSS on slopes (0.550 vs 0.213 on
NY) — the synthetic base-surface win does NOT transfer to real-chart point accuracy at soundings.
(3) geo (MLS) is the robust real-chart performer — best overall on NY, marginally best on real BANKS
on 2/3 charts; the synthetic "geo −26% on bank" was a fixture artifact (regular synthetic soundings
vs real extremal ones). (4) On real banks all four are within noise; pits (first real measurement)
punish HSS most. CRUCIAL: CV measures point accuracy AT soundings, NOT base-surface fidelity between
contours (where case1 won on v2) — the two are consistent, measuring different things; the
base-surface claim on real charts needs the isobath eye, not yet run.

## Session log

| step | what | result |
|---|---|---|
| 1 | battery round 1 (Sonnet cell; determinism PASS, 22/22 exit-coded, truth ≤0.014) | 15 valid; A stratum pick-failed on lattice |
| 2 | h in CornerTrace + `--decluster` knob; ctest | green; default value-identical |
| 3 | dual battery OFF/ON (same cell; 44/44 exit 0, determinism PASS, no suspects) | decluster MIXED |
| 4 | decluster gate pair rendered + eyeballed | OFF all-red, ON blue V (crest-dive) |
| 5 | `ZRule::Case1` (HSS + shoal-anchor k-ring gate); chart-interval bracket; h= trace col | built |
| 6 | round-3 battery p1/geo/case1 (Fable-run, 22×3); test `point_probe_case1_regime_routing`; 348/348 green | **WIN table above** |
| 7 | gate pair `123_slope_B3_{p1,case1}` rendered + eyeballed (skeptic pass) | P1 z=8.94 deep, case1 z=7.38 on truth |

## PIT added to v2 (author steer 2026-07-12: the chart must carry pits) + bank/pit symmetry measured

The v2 verification chart had a bank but no pit. Added a Gaussian pit (`VerifSeabedParams::pit*`,
center (780,400)) that dips from ~8 m Dean water below the 10 m rung to ~13 m — recoverable from a
closed 10 m ring + a bottom sounding DEEPER than any contour (the real-pit case). Tests: +
`verif_pit_present_and_recoverable` (349 green); the flat-feature detector now sees it
(`verif_gate`: pit=219 faces, was ~0). Gate: `gates/123_verif_scene_pit.png` (dark ring, SE).

**Bank/pit symmetry (microscope, held-out truth) — geo smooths BOTH features, case1 defers to naive:**
- BANK (convex shoal): geo OVER-deepens (fills the shoal); case1 → naive via shoal-anchor.
- PIT (concave hole): geo UNDER-deepens (fills the hole) — bottom (783,403) truth 13.16: naive 12.86
  (−0.29), **geo 12.06 (−1.09)**, case1 12.86 (= naive). case1 → naive via "strip refused" (the pit is
  below the deepest contour, HSS has no bracketing rung, so it correctly defers to the bottom sounding).
- So MLS geo's failure is convex/concave FEATURES in general (it regresses them to the local trend);
  case1's routing (shoal-anchor for banks, strip-refuse for pits) defers both to the sounding-anchored
  naive — never worse than naive on either feature, on the synthetic fixture.

## Fixture made realistic (author 2026-07-12) — and it RECONCILES synthetic with real charts

Author reviewed the viewer and flagged the v2 chart as unrealistic. Fixed (all cited in
docs/refs/CHART_STANDARDS_GENERALIZATION_DIGEST.md §B/§E):
1. **Contours generalized** — `lab_scene` v2 now sets targetScaleDenom=20000 (0.3 mm vertex density
   at 1:20 000 = 6 m, IHO/Skopeliti 2021) + Chaikin corner-smoothing. Segments went from 2.5 m
   marching-squares to 10–360 m; the bank 10 m ring is a clean ~12-vertex loop (verified in the
   exported coordinates).
2. **Pit = ONE deepest sounding** (was a cluster). `addPitSounding` + fishnet skips the pit.
3. **Soundings scattered** across the whole chart — rhomboidal fishnet, one SHOALEST per ~120 m cell
   (Skopeliti 2020; NOAA NCM spacing), not only the channel. `addFishnetSoundings`.
4. **Channel fairway soundings** off the centreline (deterministic jitter within the bed) + irregular
   step (`addFairwaySoundings`).
   Nearshore Dean strip stays sounding-free (recovery-by-design). Mesh: ~2472 → ~208 nodes
   (chart-realistic sparse). Viewer `viewer-export-insert` also gained a `dem/truth` grid layer.

**The finding this surfaced (looked at the pit/bank profiles myself):** with realistic scattered
soundings, **naive and case1 track truth almost everywhere and geo (MLS) loses** — geo bridges over
the pit (touches truth only at the single bottom sounding) and under-shoots the east slope by ~1.7 m,
while naive/case1 follow the soundings. On the OLD few-sounding fixture HSS filled the sounding gaps
so case1 beat naive; with a realistic sounding density there are few gaps, HSS rarely applies, case1
≈ naive, and geo's feature-smoothing loses — **exactly the real-chart CV result**. So the earlier
#123 battery/field numbers were an artifact of the sparse old fixture; the realistic fixture
reconciles synthetic and real charts (geo the smoother loses; sounding-anchored naive/case1 win).
CONSEQUENCE: the battery/case1_field numbers above are superseded on the realistic fixture — re-run
before any case1 claim; the honest standing conclusion is the real-chart one (geo/naive robust,
HSS/case1 no better than naive where soundings are dense).

## The profile eye (`case1_profile` + `plot_profile.py`) — the "why is the height THIS" cut (2026-07-12, fixed 2026-07-17; uncommitted)

Author asked to SEE it: "хочу видеть в разрезе вертикального профиля линию, куда вставляется точка,
и нормали, и почему именно такая высота". `tools/case1_profile.cpp` rewritten (working tree, not
yet committed):
- cut along x at fixed y (default) or along y at fixed x (`--axis y` — for the across-shore
  escarpment); usage `case1_profile <v1|v2> <fixed> <r0> <r1> [step=4] [ins] [--axis x|y]`;
- per step prints truth / naive / mls / tangent-blend / clough-tocher / Case1 route char;
- NORMALS block: vertices of the faces the cut traverses, each with depth + along-cut gradient —
  `plot_profile.py` draws them as slope ticks (truth green, naive gray, mls red, tan orange, ct
  purple; insert vline; route-colored bands);
- INS diagnostic (stderr): face corner bracket vs `cloughTocherControlSpan` — does ct's overshoot
  of TRUTH stay INSIDE the corner bracket, where the bracket-based `tensionGradients` is blind?
Gates (gitignored): `gates/profile_pit_y400.png`, `gates/profile_bank_y700.png`,
`gates/profile_escarp_x150.png` (the last from `case1_profile v2 150 780 920 4 830 --axis y`).
2026-07-17 fix: `--axis y` without positional step/ins mis-parsed the axis value as an insertion
request (bogus `INS 0.0` line); positional parsing now skips `--axis <v>` properly.

**The closing finding (feeds #127).** At the shelf-break knee ct overshoots truth by **+1.7 m and
the overshoot sits INSIDE the face corner bracket** — the bracket-based tension structurally cannot
see it. The plotted normals are TANGENT to truth (the gradient field is right); the error is an
**information gap**: a 29 m band with no node between the 20 m and 30 m isobath nodes, where the
2-point Hermite must invent the curvature and inverts it (concave where truth is convex). Where
curvature IS anchored ct is the best recoverer (pit flank: naive −0.86, mls −1.33, **ct +0.01**).
Author verdict on the geomorph methods (naive is the BASELINE, not one of them): everything except
ct is not the way. The direction once tried was **self-similar SHAPE transfer** — observe the
between-contour profile where soundings anchor it, transfer it into bare strips (HSS = its linear
special case). Spun off **#127** (shape transfer, validated on real charts) and **#125** (per-cell
worst-vs-naive mechanized search).

**UPDATE 2026-07-18 — the transfer direction is CLOSED (see [[case1-estimator-status]]).** #127 and
its #127b extension measured the whole transfer/self-similarity arc dead for accuracy: shape g(t) is
a censoring artifact (`profile_shape --cv`), roughness synthesis is a +41% RMSE theorem, "better
normals" is capped by the Renka-Cline oracle AND unnecessary (normal_gap: production-realistic normals
already median-≈0°), and cross scale-band has no shared water in our corpus (`scale_band_subset.py`).
The escarpment overshoot here is therefore NOT fixable by transfer; the honest remaining lever is the
**curvature-confidence gate** (route ct off / fall back where curvature is unanchored). Digests:
`docs/refs/EXEMPLAR_FRACTAL_TRANSFER_DIGEST.md`, `SCALE_BANDS_CROSS_SCALE_TRANSFER_DIGEST.md`.
What #123 itself still owes: nothing blocking; the standing conclusion is the "Fixture made realistic"
section above.

## Re-baseline on the one-to-one grid (#133, 2026-07-18)

The real-chart CV (the wiki's US5CA13M/US5NY1CM/US4AK3DA промер) reproduces on the native-integer grid —
one-to-one preserved the seabed, so the estimator verdict holds. Per stratum, mean|err| m naive/geo/hss/case1:

| chart | slope | ALL |
|---|---|---|
| US5CA13M (n=608) | 0.21 / 0.26 / 0.43 / 0.33 | 1.17 / 1.19 / 1.31 / 1.24 |
| US5NY1CM (n=693) | 0.21 / 0.23 / 0.86 / 0.79 | 0.56 / 0.52 / 1.04 / 0.99 |
| US4AK3DA (n=26)  | — | 36.27 / 33.06 / 32.88 / 32.46 |

geo/hss/case1 still regress vs naive on the slope stratum (the strata where naive is already near-exact),
exactly as before #133. The v2 22-point battery and `case1_field` are synthetic → unchanged (see #125).

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Verdict: the investigation answered its core question, re-baselined on the #133 grid, and closed the transfer arc on 2026-07-18; its own file states that nothing blocking remains.
