# 234 — Channel classifier v12: coarse-dx witness, context decoupling, pit edge cases and non-circular real screen

> **Parked 2026-12-21 (product push): Python v12 area-classifier defects superseded on the product path by #238 C++ axis detector; paused while shipping v1 product.**

- Stage: 4 product surface (research; landform track)
- Module: GEOMORPH / lab region classifier and tools
- Depends on: #226 (classifier v12 = F17 rA14 adopted 2026-12-19), #233 (FAIRWY/DRGARE real-chart check),
  `tmp/landform-experiment/F17/critic_rA14/CRITIC_REPORT.md`
- Filed: 2026-12-19 (open defects from the independent rA14 critic, adjudicated in `S226/LEDGER.md`)
- Complexity: hard

## Question

Classifier v12 (rA14) passed the written F17 closed rule and the final reserve (no new FAIL), but the
independent critic and orchestrator controls left concrete mechanism limits. Which of these can be fixed
without losing the v12 closed-rule gains, and what is the resulting honest transfer claim for channels?

## Measured open defects (priority)

1. **Coarse-grid / narrow / low-relief profile witness ceiling.** At dx = 30–40 m the terrain-profile
   witness returns margin ~0 for a 60–100 m corridor with 10 m relief; a 1.5 m-relief channel (margin 0.67)
   can never clear the 2 x `CH_MARGIN_FLOOR` = 1.0 m profile floors; `T_strong = 0.11 * z_rng` is ~7–8 m on
   deep charts and unreachable on many weak sections. `CH_PROFILE_SCAN_MAX=120` cells is non-binding on
   open charts but untested. Need a dx/relief-aware witness (or explicit bounded transfer statement plus
   a control battery at dx 30–40, width 100–250 m, relief 1–3 m), with a closed rule that does not count
   `INSUFFICIENT` as evidence of recall.
2. **Context / closure entanglement.** With `pit_ver` closure gate disabled, `ch_ctx = post-repair` injects
   374 pit FP cells on `bay_wall_channel` (truth pit absent) and drops `twin_estuary` pit IoU 0.5371 -> 0.4371;
   the new `outer_ring_closure` gate removes what the context change created. On au5, bridge context
   manufactures 748 in-channel pit cells that production never emitted (they pass the independent battery,
   but stage credit is entangled). Run a `ch_ctx` decoupling ablation (post-repair channel output with
   pre-repair `ch` context) and report stage-attributed channel recall on real charts (no-repair /
   sections-only / full), not only bundled totals.
3. **Pit closure edge cases and thresholds.** Unit controls accept an edge-cut through-trench and an
   apron-terrace on the `pit_ver` path (`axis_end=False`: path relies on upstream bbox-aspect shape
   filters); `CH_PIT_AXIS_END_ASPECT=8.0` end probe is orientation/grid-dependent (diagonal vs axis-parallel
   thin troughs, dx); `None`-ring handling is asymmetric (`pit_ver` keeps, `ich_pit` rejects). Add
   pipeline-level controls for these, not only gate-level tests, and a rotation/dx transfer sweep.
4. **Real-chart screen circularity.** `score_real.py` bank passes on DEPARE membership (1.00 by
   construction), wall passes a 2.5h-buffer-vs-3h test by construction, and channel-form reuses classifier
   constants 1.45/0.50. Replace or isolate these with independent checks (bank without DEPARE-membership
   scoring, wall P-wa2/P-wa3/land-adjacency, stage attribution) before citing screen PASS as evidence.
5. **Threshold sensitivity.** Leave-one-chart-out sensitivity of `CH_MARGIN_FRAC` (0.11),
   `CH_PROFILE_STRONG_FRAC`/`RESCUE_FRAC`/`PAR_FRAC`, `CH_GAP_K`, `CH_NEAR_K`; the open evidence shows
   several were adjusted until the bundle netted to zero. Report spread not just default.
6. **Fairway/DRGARE retune (#233).** `DRGARE` `DRVAL1` vs flank soundings is +1.32..+2.25 m
   median (46-50/58 features positive), `FAIRWY` with nested `DRGARE` 7/8 positive; on `RU5NTL01`
   bare `FAIRWY` also shows a centre-vs-flank step. Soundings are suppressed inside `DRGARE`/`FAIRWY`,
   so use polygon geometry/maintained depth and flank comparisons, not sounding center-vs-flank as
   the only test. Author 2026-12-20: retune the classifier on features where the depth step coincides.

## Useful answer

For each item above: a measured control and before/after result on open data; whether v12's closed-rule
pass survives; and an explicit transfer boundary (scales, reliefs, widths, chart classes, feature types).
Any candidate follows the research loop: written rule before candidate, open/closed separation, independent
critic, and a new blind reserve only if a candidate supersedes v12. Preserve the F17 closed rule unless a
dated decision revises it; no product default change from this ticket alone.

## Constraints

- v12 is the research prototype; product default stays `tension`. Do not overstate real-chart channel
  recall: reserve channels are EMPTY, so reserve is a no-regression check, not a recall reference.
- Blind reserve `AU5HIN01/JP34NC8G/NO5D1311` is spent; the 21 allowed local crossband cells were inspected
  by the fairway study. New blind candidates need new charts or new closed synthetic seeds.
- Clean room: public charts and standards only; TIN only, never resample real charts, no mutation of chart
  geometry; cite sources.
