# 237 — Replace the global depth gate with source depth/isobath evidence for channel axes

- Stage: 4 product surface (research; landform track)
- Module: GEOMORPH / lab region classifier and tools
- Depends on: #236 (axis-first terrain-only prototype, completed 2026-12-20, not promoted), #233
  (DRGARE/FAIRWY control-only rule), #226 (classifier research)
- Filed: 2026-12-20 (author follow-up to #236 depth-gate checks on FAIRWY 1698 and shallow axes)
- Complexity: hard

## Context and reason

#236 delivered a depth-only axis-first prototype using raw `z_p1` and a global chart quantile
gate `DEEP_FRAC = 0.55`:

`z_deep = p50(z_p1) + 0.55 * (p95(z_p1) - p50(z_p1))`

The gate was an empirical patch for false shallow axes on shallow TIN ridges and shelves, not a
physical rule. It raises precision on the tune set but removes real shallow channels and fairways.
The author's follow-up position: small channels outside fairways are not a problem if they are
determined by real chart depths and isobaths; they must not be produced by TIN triangulation
peculiarities. The next research task is to replace the global shallow-depth rejection with
evidence from the chart's own depths and isobaths so real shallow channels stay while
interpolation artifacts are rejected.

## Measured evidence from #236 and its follow-up diagnostics

All scratch paths are under `tmp/landform-experiment/`; they are ignored by git.

- **FAIRWY 1698 is a real shallow fairway and is killed by `DEEP_FRAC`.** In RU5NTL01 it is
  `Korabel'nyy Channel` (Petrovsky Canal to the Bolshaya Neva mouth / Nevskie Vorota): width
  **80 m**, chart depths **4.3–5.7 m**; the current port-captain summary gives actual depth
  **4.9 m** and allowed vessel draft **3.5 m**. This is not the Bolshoy Korabelnyy fairway
  (depths 17.8–25.5 m, allowed draft up to 12.4 m). Official references checked:
  Mintrans Order 191 of 24.06.2025 Appendix 5
  <https://www.consultant.ru/document/cons_doc_LAW_520255/27104695b12a280bcda00848809e1487e170e32e/>,
  <https://www.mintrans.gov.ru/file/396840>, port-captain orders
  <https://www.pasp.ru/rasporyazheniya_kapitana_porta3>, contrast
  <https://portnews.ru/news/379418/>.
  On RU5NTL01, `p50(z_p1) ≈ 1.09 m`, `p95(z_p1) ≈ 10.78 m`, so `z_deep ≈ 6.42 m`. FAIRWY 1698
  has median depth 5.0 m (p10 3.96, p90 5.55, max 9.53; only 4.3% of its cells are >= `z_deep`),
  despite 147 ridge pixels and raw-profile support 0.88. With `DEEP_FRAC = 0.55` it overlaps only
  **6/441 cells (recall 0.014)** and has no 1698 axis. The diagnostic copy with `DEEP_FRAC = 0`
  (`S236/candidate_rA/axis_prototype_deep0.py`) recovers **405/441 cells (recall 0.92, min axis
  distance 1.4 m)**.
- **Simply removing `DEEP_FRAC` is not acceptable.** `DEEP_FRAC = 0` changes all 11 tune charts:
  pooled predicted cells **62,620 -> 94,877**, precision **0.24 -> 0.17**, no-label DRGARE
  **2,005 -> 2,457**, RU5NTL01 recall 0.08 -> 0.84 (axes 13 -> 22), US5BALAD 1 -> 12 axes
  (precision 0.68 -> 0.42), AU439145 precision 0.29 -> 0.20, and the open `basin_dx10` control
  gains a false axis over 816 cells. Logs/JSON and failure diagnostics: `S236/orch_deep0_tune.log`,
  `S236/orch/axis_eval_deep0_tune.json`, `S236/diag_deep0_failures.py`/`.txt`,
  `S236/diag_deep0_plot.py`, `S236/plots/236_deep0_failures_us5balad_ru5ntl01.png`.
- **The new failure is not uniform: some shallow axes are real, some are TIN interpolation gaps.**
  Follow-up scripts `S236/diag_source_support.py`, `S236/diag_profile_probe.py`,
  `S236/diag_profiles_plot.py` compared each deep0 axis with raw chart soundings and source
  isobaths, and plotted transverse TIN profiles with chart soundings and isobath crossings:
  - **RU5NTL01 axis 9 (median centre depth 1.57 m; length 1,284 m; median width 77 m): real small
    waterway.** 49 of 60 sampled axis points have a chart sounding within 60 m; median nearest
    sounding is 28 m; three profile sections contain soundings 0.6–4.1 m along the channel. No
    5/10 m source isobath crosses within ±330 m because the channel is shallower than 5 m; the
    −3 m flanks are dry quay walls. Profiles: `S236/plots/236_profiles_ru5ntl01_axis9_1p6m.png`.
  - **RU5NTL01 axis 1 (median centre depth 1.59 m; length 713 m; median width 248 m): TIN
    artifact.** 0 chart soundings within 60 m at all 60 sampled axis points; median nearest
    sounding 434 m; median nearest source isobath 428 m; each of three profile sections has zero
    soundings within the ±45 m corridor (nearest 197/426/590 m) and zero isobath crossings within
    ±450 m. TIN draws a smooth trough (centre 3.3 -> 1.7 -> −0.1 m across the three sections)
    between dry −3 m walls with no chart observations inside. Profile:
    `S236/plots/236_profiles_ru5ntl01_axis1_1p6m.png`.
  - **US5BALAD axes 3 (5.4 m) and 5 (5.5 m): source-constrained gentle depressions, not empty
    interpolation gaps.** Source isobaths 5.4 m and 3.6 m cross the profile sections and chart
    soundings 3.3–6.0 m / 4.5–6.0 m lie near them. The profiles show real broad shallow lows
    around the shoal/shelf with relief about 1.0–1.8 m and centre-over-flank margin only
    0.2–0.9 m. Whether such weak relief counts as a channel is a threshold/significance question,
    not the same defect as axis 1. Profiles:
    `S236/plots/236_profiles_us5balad_axis3_5p4m.png`,
    `S236/plots/236_profiles_us5balad_axis5_5p5m.png`.

The final #236 candidate (`F20/axis_prototype.py`, snapshot
`S236/candidate_rA/axis_prototype_final.py`, sha256 `a44dbe90...`) is unchanged and not promoted;
`DEEP_FRAC = 0` is a diagnostic only. v12 remains the research prototype.

## Question

How should a channel axis and corridor be accepted from chart depths and isobaths (soundings,
TIN P1 depth, source depth contours) so that genuine shallow channels — including FAIRWY 1698 and
small non-fairway waterways — are retained without a global chart-depth quantile cut, while TIN
interpolation artifacts such as RU5NTL01 axis 1 are rejected? What per-section evidence,
source-spacing/uncertainty condition or contour/sounding representation separates
observation-supported channels from triangulation-dependent shapes, and what does that cost or
gain against the 11 allowed tune charts and the synthetic controls?

The researcher owns the method choice. Possible routes (not prescribed): evaluate each candidate
axis section against raw chart soundings and source isobath crossings; fit/form a local
centre-vs-bank test on source observations only; require the candidate width to exceed local
source spacing / isobath bracket width and the depth contrast to exceed local interpolation
uncertainty; use source-isobath geometry (bounding/parallel contours, bends) plus sounding chains
along the axis; treat unconstrained centre/flanks as unknown and reject rather than emit; do not
let dry/negative wall cells alone supply the apparent channel banks. A triangulation-invariance
check is useful as a diagnostic, but any runtime implementation must stay within the chart/TIN
constraints.

## Useful answer

- A replacement for the `DEEP_FRAC = 0.55` gate (or a measured demonstration that a different
  representation is required), with a written rule before the candidate and before/after results
  on all 11 allowed tune charts plus open and closed synthetic controls. Report predicted cells,
  precision/recall/IoU, corrected corridor split, no-label DRGARE, axis count and per-axis/profile
  source-support measurements.
- Explicit case decisions with measurements:
  - FAIRWY 1698 (`Korabel'nyy Channel`) recovered on its 80 m, 4.3–5.7 m channel without a global
    shallow-depth skip.
  - Real shallow RU5NTL01 axis 9 (1.6 m, chart soundings along the channel) retained if its
    support criterion passes; artifact RU5NTL01 axis 1 (no soundings/isobaths in the wedge)
    rejected.
  - US5BALAD shallow contour-following axes (5.4–5.5 m) retained or rejected by the stated
    source-evidence/significance rule, with the weak margin (0.2–0.9 m) reported rather than
    hidden by a global cut.
  - `basin_dx10` false axis eliminated without `DEEP_FRAC`; open/closed synthetic channel
    controls remain passing; #236 critic limits (flat-bottom pit / pit chain, NaN strip, fixed
    offsets) still reported and not worsened.
- A clear statement of where chart data do not constrain a channel (source spacing, missing
  soundings, sub-isobath depths) and what decision the rule takes there; whether the result is a
  better research candidate for later #161-style promotion, with no product/default change from
  this ticket alone.

## Constraints

- All #236 constraints apply: channels use depths and isobaths only; never use DRGARE/FAIRWY
  geometry, maintained-depth/exact-depth records, DEPARE, WALL, LAND, `d_wall`/`d_land` or control
  masks as detector input, candidate or feature. DRGARE/FAIRWY remain evaluation/control truth
  only; the do-not-label split is not a channel target.
- Keep chart/TIN vertices and depths exact; clean room and public charts/standards only; no
  resampling or smoothing of real chart geometry (AGENTS.md).
- Follow the research loop: written rule before each candidate, open/closed separation,
  independent critic; preserve the F17 closed rule unless a dated decision revises it. v12 and the
  product default (`tension`), `tools/run_battery.py` and `src/` remain unchanged; no promotion
  from this ticket alone.
- Allowed tune/dev charts stay spent as a blind reserve; `heldout/` and the spent reserve remain
  blocked unless a journal row precedes access.
