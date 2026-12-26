# STATUS

A maintained snapshot of where we are. Source of truth for what is done — `git` + `TIMELOG.md`,
for scope — [docs/ROADMAP.md](docs/ROADMAP.md). Refreshed via `/status-review` and drift-checked by
`scripts/doc_staleness.sh`.

_Updated: 2026-12-25._

## Now

**Phase: Product v1 push plus the author-reopened landform-object track.**
Stages 1–4 closed on 2026-12-14 (#172), and C++ source-evidence channel axes (`<out>.iso.channels`) shipped
into `leadline densify` on 2026-12-21 (#238). Product-v1 execution remains active: whole-chart performance
(#247), Stage-6 article/package assets (#244), and the single-server web workspace (#245, #246). Separately,
the author's 2026-12-23 steer reopens landform work: define and use banks, pits/deeps and geometry-expected
thalwegs, especially in bays closed off from isobaths, and show them in the classifier/model layer
(#119, #251, then #118, #252, #253). This is an explicit reopening of part of the parked Stage-4 line, not
a contradiction of the product-v1 push.

**Product default (frozen per #161).** `leadline densify` builds `tension` (#170 hold-out gate, #172 flip,
2026-12-14), emits `ISO2` per-segment confidence with spline-overshoot penalty (#171, #208), and writes
source-evidence channel axes to `<out>.iso.channels` (#238, `bf320a0`). Surface guidance along channel axes
(`--tension-thalweg`) measured negative on hold-out shape (`0.9207 → 0.9247`) and stays off; `.iso` output is
byte-identical to pre-#238 `master`.

**Channel bed (2026-12-25, #258).** On top of that, `tension` now lays a bed along the middle of each channel of #255; `--tension-no-channel-beds` gives the old surface.

**Browser (2026-12-25, #268, branch `t/268-web-product-surface`, in review).** The web client and the gateway start with `tension`, the product surface; before, they showed `canonical` and no channel bed.

**Confidence (2026-12-25, #257, branch `t/257-confidence-layer`, in review).** Evidence class and possible miss in metres per vertex, face and isobath in every export; confidence map in the web client.

**Running.** `backlog/wip/`: `#257`, `#268`. Ready work is listed in
[backlog/QUEUE.md](backlog/QUEUE.md): product tickets `#247`, `#244`, `#245`, `#246`; landform tickets
`#119`, `#251`, `#255` and `#258` are done; `#118` is startable, `#252` and `#253` wait for it. Next: `#257` (confidence layer) and `#259` (demo).

**Positioning (unchanged).** A chart-preserving advisory reconstruction with per-cell confidence, never
authoritative navigational depth (BRIEF §0.5). Geometry-expected thalwegs are hypotheses with provenance,
not measured deepest-water lines.

The deltas below are dated history; where they disagree with this section, this section wins.

## Recent delta (2026-12-23) — expected-thalweg literature digested; landform tickets reactivated

- Author confirmed the target is a **geometry-expected thalweg/channel axis**: a skeleton-like channel line
  inferred from terrain/water-body shape up to the confirmed-depth domain, valid even where a bay has no
  soundings and no directly entering isobath. It is distinct from observed/source-supported axes and from
  fairway centrelines.
- Created `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md`: contour skeletons, CAT/BPSplit water-polygon
  centrelines, embayment detection and dense-DEM thalweg extraction are now separated with confidence flags.
  Key verified addition: BPSplit/base-point skeletons, Prasad CAT rectification, dense-junction strokes,
  Swirad/Rees embayment-edge code and ICEDAP epsilon-convex embayment hierarchy. Acquisition gaps are
  explicitly recorded (Thibault & Gold 2000 full text, Zhang 2022, Wang 2026).
- Reactivated and rewrote `#119` (embayment/corridor geometry) and `#118` (geometry-expected thalweg axes);
  added `#251` (bank/pit object detection), `#252` (surface use without invented extrema) and `#253`
  (classifier/model-layer rendering). `backlog/QUEUE.md` now records the two active tracks.

## Recent delta (2026-12-21) — C++ channel axes shipped (#238); backlog & roadmap pivoted to Product v1

- **#238 shipped and closed (`bf320a0`, `ab7295b`):** C++ port of the #237 `rI3` source-evidence channel-axis
  detector (`src/geomorph/channel_axes.{h,cpp}`, `channel_axes_chart.{h,cpp}`; internal TIN P1 analysis grid
  under the 2026-12-21 `AGENTS.md` rule-2 exception). Matches the Python reference on all 11 tune charts;
  runs tiled (320-cell core, 96-cell halo) in `0.8–1.8 s` per coarse hold-out chart. `leadline densify`
  (`tension`) now writes `<out>.iso.channels` alongside byte-identical `<out>.iso`. Unit tests in
  `tests/channel_axes_test.cpp`; visual renders in `gates/238_channel_axes_{gr4app12,us3ec08m}.png`.
  Feeding the axes into `--tension-thalweg` soft guidance regressed #167 hold-out shape geomean
  (`0.9207 → 0.9247`, `US3EC08M +2.9 %`, `JP44MONC +1.5 %`), so surface guidance is not promoted.
- **#237 closed (sessions 1–3, `5453b8d`..`170d379`):** replaced `DEEP_FRAC` with per-section source depth /
  isobath-bracket evidence at the CATZOC A1 bar plus closed-depression rejection; candidate `rI3` achieved
  `0/12` false axes on `final_blind4` and became the specification ported in #238.
- **Product v1 triage (`backlog/QUEUE.md`, `docs/ROADMAP.md`, `docs/PRODUCT_ROADMAP.md`):** closed 12
  finished/merged/duplicate tickets (`#238`, `#192`, `#219–#221`, `#227`, `#233`, `#034/#035/#037–#039`),
  parked 13 open-ended Stage-4 R&D tickets in `backlog/future/` (`#126`, `#134`, `#218`, `#224`, `#226`,
  `#228–#232`, `#234`, `#235`, `#240`), and prepared 9 ≤1-day product execution tickets (`#239`, `#241`,
  `#173`, `#242`, `#243`, `#174`, `#244`, `#245`, `#246`).

## Recent delta (2026-12-19, #226 session 2) — classifier v12 (rA14) adopted; channel work

Multi-role research (orchestrator + bb child executor/critic roles; record `DECISIONS.md` 2026-12-19,
`S226/LEDGER.md`, harness rows `F17_*` in `battery.tsv`). No `src/` or product-default change.

- **Classifier v12 = `tmp/landform-experiment/F17/rA14/prototype.py`** (sha256 `ac56c08a...`; copy
  `S226/production_v12_rA14.prototype.py`; `tools/run_battery.py` default), promoted after the written
  F17 rule PASSED, manual source inspection, and a one-time blind reserve with no new FAIL. v11
  `F16/rA/prototype.py` remains rollback; v1.0/v1.1 records are not baselines.
- **Closed rule evidence (v11 -> rA14, harness `battery.tsv`):** train bay/twin channel IoU 0.56/0.60 ->
  0.83/0.74, compound/forked 0.86/0.79 preserved; fresh_bay median/min 0.55/0.50 -> 0.83/0.75; fresh twin
  f1/f2 0.59/0.53 -> 0.71/0.74; channel reserve median/min 0.57/0.48 -> 0.74/0.59; no-channel negatives
  1677 -> 0 cells; fresh closed pit 12/16, bank 6/8, bank fp 20; train pit 7/8, bank 4/4; real battery:
  balad/au5 channel PASS, jp54nc8j EMPTY, gr5 FAIL -> INSUFFICIENT (known one-sided plateau case; residual
  43 cells unproven), pit PASS 5, bank PASS 4, no new pit/bank FAIL. Battery mutation set 11/11; rA14
  changes are the weak-section corroboration gate (`diam >= 2*s_snd`, aspect, corridor form),
  `ich_pit` closure parity (`outer_ring_closure`, `axis_end` restricted to PCA aspect >= 8), while
  `pit_ver` keeps `axis_end=False` (rA10 outcomes).
- **Final blind reserve** (`AU5HIN01`, `JP34NC8G`, `NO5D1311`; journal row before access, now spent):
  v11 and rA14 outputs identical (AU5HIN01 channel/pit EMPTY, bank PASS; JP34NC8G channel EMPTY,
  pit PASS, bank PASS*; NO5D1311 all EMPTY); no new FAIL/ERROR. It is a no-regression check, not channel
  recall (reserve channels EMPTY). `tmp/landform-experiment/heldout/real_reserve/` spent.
- **Independent critic rA14** (`F17/critic_rA14/CRITIC_REPORT.md`, verdict REJECT, no leakage): profile
  witness dies at coarse dx for narrow/low-relief channels; context and pit closure entangled (gate off:
  374 pit FP on bay_wall, twin pit IoU drops; au5 pit 748 from bridge context); `pit_ver` accepts
  edge-cut trench/apron terrace in unit controls; aspect-8 end probe orientation/dx dependent;
  `score_real.py` bank/wall/channel-form tests circular. Findings adjudicated in `S226/LEDGER.md`:
  gr5 mask judged one-sided plateau previously; au5 pit PASS is independent battery-validated; the rest
  are open limits (#234).
- **Fairway/DRGARE study (#233)** (`tmp/fairway-study/REPORT.md`, child role): 24 allowed local charts,
  32 FAIRWY / 58 DRGARE areas, 68 NAVLNE + 94 RECTRC lines; soundings suppressed inside DRGARE/FAIRWY;
  DRGARE `DRVAL1` vs flank soundings median +1.32..+2.25 m (46-50/58 positive), vs flank DEPARE
  +2.60..+4.22 m; FAIRWY with nested DRGARE 7/8 positive; bare FAIRWY/lines no contrast on the original
  21 cells. Three St Petersburg cells added 2026-12-19 (`8T62BD06`, `RU5NTL01`, `8T62B201`, journaled):
  `RU5NTL01` carries 2 FAIRWY, and `Korabel'nyy Channel` gives +1.8..+3.1 m centre-vs-flank; the three
  cells carry no DRGARE. Author 2026-12-20: where the depth step coincides with FAIRWY/DRGARE,
  retune the classifier on those data (#233); objects without a depth step are not channel labels.
- **Methodology / infrastructure:** `docs/RESEARCH_LOOP.md` and brief #226 now require open-control
  diagnosis before the next prompt, critic report before the next executor, one evolving executor per
  direction, external wall-clock stop, and a bb child runbook (`acp-opencode-2`). `scripts/research/run_executor_opencode.sh`
  plus battery v1.2.1, channel reserve/negative tests, truth scorer and `score_run.py` are in the tree.

**Open defects (priority; details #234):**

1. Coarse-dx/narrow/low-relief profile witness: at dx 30-40 m a 60-100 m corridor with 10 m relief gives
   margin ~0; 1.5 m relief cannot clear 1.0 m floors; `T_strong = 0.11 z_rng` is 7-8 m on deep charts.
   Transfer claim is bounded to measured dx/width/relief until fixed; needs a closed control not counting
   INSUFFICIENT as recall.
2. Context/gate entanglement: `ch_ctx = post-repair` creates pit FPs (bay_wall 374 with gate off; twin
   pit IoU 0.5371 -> 0.4371) that `outer_ring_closure` removes; au5 748 pit cells arise from bridge context.
   Decoupling ablation and stage-attributed real-chart channel recall are missing.
3. Pit edge cases: `pit_ver` `axis_end=False` accepts edge-cut trench and apron-terrace at unit level
   (bbox aspect filter is defense); `CH_PIT_AXIS_END_ASPECT=8.0` orientation/dx dependence; `None` ring
   asymmetry.
4. Real-chart screen: bank DEPARE-membership 1.00 by construction, wall 2.5h-vs-3h by construction,
   channel-form reuses 1.45/0.50 constants; need independent checks before screen PASS is evidence.
5. Threshold leave-one-chart-out sensitivity of `CH_MARGIN_FRAC`, profile fractions, gap/near constants.
6. Existing #226 limits remain: bank FPs 20 on fresh, unclosed truth objects unscored, hidden real-chart
   channel recall has no truth/reference. #233 (2026-12-20) split 90 area features across 24 allowed
   cells into 39 tune (36 DRGARE + 3 FAIRWY) and 51 do-not-label; basin AU5CPT01 139 reclassified
   do-not-label (corrected tune 38 globally; all 11 exported charts measured). rA6
   (`F18/rA/prototype.py`, sha256 `ec6764e7...`) is promoted as working research prototype **v14**
   (v13/v12 rollback): open regression and closed F17 rule pass; 11-chart CORRECTED tune recall
   0.97 / precision 0.50 / IoU 0.49 (original 11-chart 0.75/0.50/0.43; 10-chart 0.43/0.95/0.42;
   9-chart rows unchanged), no-label DRGARE 827 baseline. New rA6 results: exact clipped wall
   distance + cropped EDT cut AU439145 classify 640 s -> 17 s (full-grid equivalence, maxDiff 0;
   raw TSV d_wall mismatches 3.2e2-5.4e3 m and is rejected on 16 charts); `not dep_ch.any()` coupling
   removed via trace/generic regimes + size caps; AU439145 2281 recovered via sounding route with
   vector aspect>=15 alternate shape gate and removal of gap>0.2*spread clause (nSt46 frac .65
   gap/z .083 spread/z .701; recall 1.00); NO3B1208 0.93/.37; ru5ntl 1698 .56/.23; jp54monc 220
   490/490. Limits: 0.30 size cap window-bound (us5balae false blob admitted at +6% window, no3b
   positive lost at -13% area); gap clause removal load-bearing for 2281 and admits synthetic
   bimodal noisy corridor; aspect>=15 not a wide-shape guard (us5balae no-label 84/88/91/92
   aspects 29-50 pass shape, reject few_stations/frac); `_precomputed_dw_ok` samples 24+24 wet
   cells only (dry garbage latent, masks wet-gated); record adoption no interior check; P-ch3
   union-after-repair; ring=2dx; flank .85 single-chart margin; absolute df_ch>=1 m; sounding offset
   n=1/3.75 window; no new blind reserve; 11-chart manifest-scoped. Next checks in #233.

## Recent delta (2026-12-20, #226 session 3) — #233 full 11-chart tune, fast wall path; rA6 promoted research prototype v14

Multi-role research (orchestrator + bb executor `thr_7h8k9u4v62` + critics
`thr_bm7sdh4eys`/`thr_nvqds5a69v`/`thr_4fv4qz645i`/`thr_cmvitw5aeh`/`thr_hm7znc9g5b`;
record `DECISIONS.md` 2026-12-20,
`S226/session3/LEDGER.md`, harness row `S233_rA6`). No `src/` or product-default change;
rA6 replaces v13 as research prototype **v14** and `tools/run_battery.py` default; v13/v12 remain rollback.

- **Tune split written before candidates** (`S226/session3/tune_split.json`): re-measured 90
  FAIRWY/DRGARE areas across the 24 allowed cells (recheck matches the 2026-12-19 study to 0.000 m):
  39 tune (36 DRGARE + 3 FAIRWY), 51 do-not-label. **Split correction before rA3:** AU5CPT01 DRGARE
  139 is a 1.06-1.08 km^2 wide irregular dredged area/basin (raster PCA axial ratio 1.83,
  `corridor_ok` False, width profile 2.06/0.55), not a P-ch1 corridor; moved to do-not-label under
  the ticket's berth/basin exclusion (corrected tune 38 globally; 33 features / 8,441 cells on the
  9 exported charts; original split still reported). NO3B1208 was exported after the 9-chart
  measurement (FAIRWY 345, 11,443 cells at dx 60); AU439145 export did not finish (>40 min on 240k
  contour segments).
- **Baseline v12 on the 9 exported tune charts:** original-split pooled recall 0.21, precision
  0.38, IoU 0.15; `us5balad` 1.00/0.46, `ru5ntl01` 0.11/0.07 (`Korabel'nyy` 1698 recall 0.00),
  six charts zero.
- **rA1 (rejected, critic REJECT):** exact-depth DEPARE acceptance with zero-spread degeneracy and
  a dense-sounding envelope; open `score_real.py` `jp54` 95,981 cells, `gr5` 20,485 FAIL; closed F17
  real floor FAIL; truth masks equal chart DEPARE rasters (IoU 0.96-1.00) so recall 1.00 was copying.
- **rA2 (partial, critic ACCEPT_PARTIAL):** envelope removed; exact-depth DEPARE acceptance requires
  elongation >=2, non-degenerate ring spread (>1% `z_rng`), scale-relative flank step (>2% `z_rng` and
  >25% spread), 8-sector both-flank opposing test and skeleton proximity <=2.8*max(s_snd,2dx);
  local sparse-chart corridor (`wet & df_ch>0 & p1_chord_dev<1 & parallel_deg>45`, connected,
  `corridor_ok` and `flank_score>=0.5`) on `real_enc` when no exact DEPARE accepted. Tune original
  recall 0.40/precision 0.53/IoU 0.35; `ru5ntl01` 1698 0.56/0.23; `jp54monc` 0.
- **rA3/rA4 intermediate** (`tmp/landform-experiment/F18/rA/prototype.py` =
  `prototype_233_rA4_final.py`, sha256 `569c5357...`): rA3 adds a sounding-station both-flank route
  for corridor-shaped exact-DEPARE polygons (chart soundings at perpendicular flank stations offset
  3.75*half-width, IDW k=4 within max(2*half-width,dx); non-degenerate spread >1% `z_rng`, frac
  deeper than BOTH flanks >=0.5, median gap >1% `z_rng` and >20% spread); rA4 filters non-finite
  sounding coordinates/depths (NaN silent-accept closed, standing `ctrl_nan_flank_flat_field` PASS),
  fixes docstring/dead `s_snd`, and adds offset/R/dx sensitivity (no retuning). Result: original
  split pooled recall 0.43, precision 0.55, IoU 0.32, no-label DRGARE 200; **CORRECTED corridor
  split recall 0.97, precision 0.55, IoU 0.54**, median feature recall 1.00, every tune chart nonzero,
  `jp54monc` 220 490/490, `us5balad` 1.00, `ru5ntl01` 1698 0.56/0.23, no-label DRGARE 200 (139 zero).
  Route census of corrected overlap 8,209 cells: gated-copy 3,984 / baseline-path 3,918 / discovered
  307. Controls: flat TIN/flat sounding/one-flank-deeper/NaN fakes 0; synthetic 38/44 byte-identical;
  `diag_f17` controls 40 PASS; `score_real.py` diff vs rA14 only `au5` channel 1,240 -> 1,291 tune
  cells (PASS), `jp54` EMPTY-OK 0, `gr5` 43 INSUFFICIENT, `gr5v6` 78 PASS, `balad` 8,496 PASS;
  mutation set 11/11; closed F17 rule `S233_rA4` PASS, battery rows identical to `F17_rA14`.
- **Critic rA3** (`F18/critic_r3/CRITIC_REPORT_rA3.md`): ACCEPT_PARTIAL, reproduces all rA3 claims
  exactly, no leakage, only accept change rA2->rA3 is JP54MONC 220 0->490; **do not replace v12**.
  Limits: exact-DEPARE adoption is record-vs-flank corroboration with no interior TIN anomaly check
  (fabricated record on silent terrain accepted); corrected PASS is 9-chart manifest-scoped — with
  NO3B1208, rA4 is 388 cells / 379 overlap (precision 0.977, recall 0.033, same as v12/rA2) and
  corrected pooled recall collapses to ~0.43; sounding route n=1 positive, offset accept window
  3.0-4.5 half-widths with 3.75 mid-window, R<1.0*hw rejects, dx=60 rejects (half-width quantizes
  to 120 m); split correction partly definitional (`corridor_ok` gates label eligibility and route);
  P-ch3 union-after-repair still not fixed; ring=2dx; `real_enc` threshold near jp54 exports.
- **rA5 (promoted v13):** `F18/rA/prototype.py` = `prototype_233_rA5_final.py`, sha256
  `6986f20c...`. Adds generic local-corridor route for coarse sparse charts (`s_snd >= 10*dx`,
  components of `wet & df_ch>=1`, size >=1% grid, `corridor_ok`, `flank_score>=0.85`) and replaces
  raster half-width with chart DEPARE vector polygon half-width in the sounding flank route
  (`_vector_half_width`; JP54MONC 220 accepted at dx 20/40/60, no-label JP44 rejects all dx,
  fake controls incl NaN PASS). 10-chart CORRECTED tune recall 0.95, precision 0.43, IoU 0.42
  (original 10-chart 0.62/0.43/0.34; 9-chart original/corrected tables unchanged); NO3B1208
  FAIRWY 345 recovered 10,699/11,443 (recall 0.935, precision 0.370; envelope 28,923 cells);
  no-label DRGARE 200 (139 zero). Open regression exact vs rA14 (only au5 1,240 -> 1,291 tune
  cells); synth 38/44 byte-identical; controls 40 PASS; mutation 11/11; closed F17 `S233_rA5` PASS,
  rows equal `F17_rA14`. Critic rA5 ACCEPT_PARTIAL reproduces all claims; recommends replacing v12
  as working research prototype; preconditions recorded: coupling dependency + counterfactual
  (us5balae 28,795-cell blob flank 0.880 blocked only by `not dep_ch.any()`, adding it would drop
  10-chart corrected precision to ~0.27-0.29; au5has01 9,669-cell blob 0.928 blocked only by
  `s_snd>=10dx`), flank 0.85 single-chart margin (+0.06/-0.03), untrimmed envelope/P-ch3, new
  absolute `df_ch>=1.0 m`, generic dx untested beyond 60, sounding route n=1 and 3.75*vec near
  upper edge; manifest/tune_eval path resolution fixed to scratch-relative; discovery census
  restated gated-copy 3,984 / baseline-path 3,918 / TIN-ring 307 / generic 10,699 at precision
  0.37. **Decision:** rA5 promoted to working research prototype **v13** (copy
  `S226/production_v13_rA5.prototype.py`; `tools/run_battery.py` default updated); v12
  (`F17/rA14/prototype.py`, sha `ac56c08a...`) remains rollback; product default `tension` and
  `src/` unchanged. No transfer claim beyond the 10-chart tune manifest and closed F17 rule.
  Next checks: trim/repair the generic envelope (P-ch3), remove chart-family couplings, test
  generic route dx/held-out sparse charts, interior/depth-attribute validation for fabricated
  records, and full 11-chart split (completed in rA6).
- **rA6 (promoted v14):** `F18/rA/prototype.py` = `prototype_233_rA6_final.py`, sha256
  `ec6764e7...`. Adds exact clipped fast wall distance (`_fast_dist_to_segments(R=6*h)`,
  validates precomputed d_wall on 24+24 wet-cell samples, cropped exact EDT): AU439145 classify
  640 s -> 17 s, full-grid equivalence on 6 charts (maxDiff 0), raw TSV d_wall rejected on 16
  charts; removes `not dep_ch.any()` coupling with trace (`s_snd<10dx`) / generic (`s_snd>=10dx`)
  regimes + size bounds and flank .5/.85 gates (kept only ru5ntl01 485, no3b1208 28,923; open
  kept 0); recovers AU439145 2281 (15,497/15,497) via sounding route with vector aspect>=15
  alternate shape gate and removal of global gap>0.2*spread clause; no-label DRGARE 827 baseline
  (627 AU439145 + 200 au5has01; 139 zero; 2088/2285/2610 exact route acc0). 11-chart CORRECTED
  tune recall 0.97 / precision 0.50 / IoU 0.49 (original 11 0.75/0.50/0.43; 10-chart and 9-chart
  rows unchanged); open synth/controls/score_real exact vs rA14 except au5 1,291; mutation 11/11;
  closed F17 `S233_rA6` PASS rows equal `F17_rA14`. Critic rA6 ACCEPT_PARTIAL reproduces all
  numbers from a copy, verifies wall equivalence full-grid, recommends replacing v13. Preconditions
  recorded in `F18/rA/RESULTS.md`: 0.30 size cap window-bound (us5balae false blob admitted at +6%
  window, no3b positive lost at -13% area); gap>0.2*spread removal load-bearing for 2281 and admits
  synthetic bimodal noisy corridor; aspect>=15 not a wide-shape guard (us5balae no-label
  84/88/91/92 aspects 29-50 pass shape, reject few_stations/frac); `_precomputed_dw_ok` wet-only
  sample wording corrected (24+24, dry garbage latent); au5has01 blob rejected by regime not cap;
  fresh mutation/closed/orch artifacts stored. **Decision:** rA6 promoted to working research
  prototype **v14** (copy `S226/production_v14_rA6.prototype.py`; `tools/run_battery.py` default
  path resolves `F18/rA/prototype.py`); v13/v12 remain rollback; product default `tension` and
  `src/` unchanged. No adoption/default claim beyond the 11-chart manifest and closed F17 rule.
  Next checks: terrain separator replacing window-bound 0.30 cap; trim/repair envelopes (P-ch3);
  restore spread-ratio guard keeping 2281 without synthetic noisy-flank admits; interior/depth-
  attribute validation; dx transfer on sparse charts; new blind reserve before any default claim.

## Recent delta (2026-12-18, #226 session 1) — battery v1.2, closed recall scorer, classifier v11

Multi-role mode (orchestrator + 3 sandboxed executors, one prompt). Record in
[DECISIONS.md](DECISIONS.md) 2026-12-18 (#226 entries); raw numbers in
`tmp/landform-experiment/battery.tsv` (harness-written) and `S226/LEDGER.md`.

- **Battery v1.2.** v1.1 closure and cross-axis tests detrended with a 2-cell high-pass (unit
  error: radius in cells divided by dx in metres). Fixed to sigma = 2 × object radius; mutation set
  11/11 plus a new flat-top-bank truth case (v1.1 fails it). The jp54nc8h bank FAIL was this
  error (0.54 → 0.85); jp54nc8j bank stays weak (see open defects).
- **Recall is now measured.** The morphology battery cannot see a deleted class (EMPTY passes).
  `tools/score_region_truth.py` scores per truth object on synthetic scenes, typing each object
  `closed`/`unclosed` from the truth grid; closed objects all have TIN relief/noise ≥ 4.6, so a
  miss there is a detector defect. Closed fresh instances (6 big-scene + 3 bay_wall jitters) live
  in `tmp/landform-experiment/heldout/fresh/` (orchestrator only).
- **Sandbox was leaking** the unseen charts (`~/flash-prompt-test/heldout/real`, `data/enc`, git
  history of masked files). `scripts/research/run_executor.sh` now whitelists (tmpfs over `$HOME`,
  `/tmp`, `data/`, `tmp/`, `.git`, `gates/`, `backlog/glm/`); the check goes red if data is bound.
- **Classifier v11 = `tmp/landform-experiment/F16/rA/prototype.py`** (sha256 `8f4c8bd2…`; copy in
  `S226/production_v11_f16_rA.prototype.py`; `tools/run_battery.py` default). Against v9, scored by
  the closed harness: real charts PASS 10 → 10 (jp54nc8h pit EMPTY → PASS, but jp54nc8h bank
  PASS → EMPTY), no new FAIL; fresh
  closed recall pit 7/16 → 12/16, bank 3/8 → 6/8; bank false-positive components 21 → 20; channel
  unchanged. Unseen charts gr5qqk01/jp44monc/no5d1211 (run once, now spent): no FAIL, +1 pit PASS
  on no5d1211. Review of the adoption is self-review (no independent critic run).
- **Series result:** rB raised recall too (16/24) but turned jp54nc8j bank into FAIL and runs its
  detector only when DEPARE coverage < 25 % (synthetic path); rC changed nothing. 1 of 3 runs met
  the rule, so "the prompt reliably moves recall" is not established.

**Open defects (priority order for session 2):**

0. Closure definition: battery v1.2 pools the ring (jp54nc8h bank 0.85 PASS), v11 counts 8 ring
   sectors (5/8 → deleted). Decide which reading of P-ba1 "deeper on all azimuths" the battery
   uses, validate it on truth masks and the mutation set, then rescore v9/v11.
1. Bank false positives: 20 components on 6 fresh scenes (target ≤ 1 per scene). Untouched by all
   three runs.
2. jp54nc8j bank: the remaining 157-cell component closes (0.80) but fails boundary contrast
   (0.54); in v9/v11 the class passes only via the cross-axis rescue (PASS*), which the battery
   computes on the largest component and applies to the whole class — a battery defect to fix
   (per-component rescue) before the next verdict.
3. bay_wall channel IoU 0.55 on fresh instances, unchanged in v11. rA measured the mask fails the
   both-flank test (0.55 vs ≥ 0.86 elsewhere): per-section trimming is the next test. rB's
   shoreface guard (fresh 0.66) is synthetic-path only and its 0.15 band sits at a measured edge.
4. Regime switch `real_enc = DEPARE coverage ≥ 0.25`: v9/v11 run different code on synthetic and
   real charts, so synthetic recall gains do not imply real-chart gains. Any new detector must run
   on both paths or the claim is scoped to synthetic.
5. In v11 the in-channel pit path's azimuthal closure is non-selective (disabling it changes no
   output); the family/prominence/aspect gates with fixed constants do the selection. Fresh
   instances share the generator family, so this transfer test is weak.
6. Unclosed truth objects (in-channel shoals deeper than channel shoulders, slope/coast objects):
   no verification test exists; an in-channel context ring was tried and failed (0.00–0.05 on
   truth). Their recall is reported, not scored.
7. Real-chart recall has no reference (no truth); a census of closed elevations/depressions in the
   TIN per chart is the missing measure.

## Recent delta (2026-12-18) — Landform region classification probe imported (F0–F14)

A 15-iteration research experiment (chart+TIN only: channel, pit, bank, wall on synthetic scenes and
real ENC charts) was moved into the project. It is a study, not a product default: no `src/` change.

- **Method in [docs/RESEARCH_LOOP.md](docs/RESEARCH_LOOP.md):** research modes (single-model
  investigation vs multi-role research with separate roles and models, with when-to-use table),
  roles, prompt formula, two batteries, isolation, circular-evidence catalogue, mutation set,
  harness-written results.
- **Class definitions in [docs/GEOMORPH_PRINCIPLES.md](docs/GEOMORPH_PRINCIPLES.md);** literature
  and the geomorphons negative result (0 shared cells with channel on GR5QQK) in
  [docs/GEOMORPHOLOGY_METHODS.md](docs/GEOMORPHOLOGY_METHODS.md) §15.
- **Decisions:** [DECISIONS.md](DECISIONS.md) 2026-12-18 entries (flank channel verification,
  closure on detrended TIN, `s_snd` scale basis, v10 not adopted, geomorphons rejected, TIN noise
  ceiling).
- **State of the classifier (superseded by the #226 section above; v1.1 numbers below):** earlier session record — wall transfers on all tested charts;
  synthetic 35/40. The battery was hardened to v1.1 by its mutation set (11/11 mutations caught,
  truth masks PASS; [DECISIONS.md](DECISIONS.md) 2026-12-18). Under v1.1 the stored production
  prototype gives: channel PASS balad/au5has01, EMPTY jp54nc8j/jp54nc8h, FAIL gr5qqk08,
  INSUFFICIENT gr5v6k02/no5e1209; pit PASS balad/jp54nc8j/no5e1209; bank PASS
  balad/jp54nc8j/gr5qqk08/au5has01, FAIL jp54nc8h. Open defects: bank on jp54nc8h fails closure;
  recall of large pit/bank regions on compound_reach and forked_inlet; bay_wall channel needs a
  wall-bounded corridor detector; closure is not universal on slopes. Blind charts are named only
  in the closed zone journal (`tmp/landform-experiment/heldout/BLIND_ACCESS.md`).
- **Artifacts:** protocol sources, F0–F15 logs, scratch prototypes and v10 in the gitignored archive
  `tmp/landform-experiment/` (mirror of `~/flash-prompt-test/`); battery in `tools/verify_morph.py`
  and `tools/run_battery.py`; scene generators in `tests/fixtures/synthetic/regions/`.

## Recent delta (2026-12-14) — Stage 4 CLOSED: #172 accepted, Stage 5 unlocked

- The author accepted `gates/stage4_headline.png` on the validator record and closed #172; the ticket is in
  `backlog/completed/172_stage4_headline_gate_and_closure.md` and `gates/MANIFEST.md` records the accepted
  row. What the acceptance rests on, all measured: structure 0 dangling / 0 isobath-on-land; smoothness by
  the #198/#199 measurer — >50° breaks 1133 → 556 (GR3), 174 → 140 (GR4), unexcused 832 → 461 and
  156 → 123; depth against held-out truth 6.92 → 5.73 m (GR3), 4.21 → 3.02 m (GR4) and 0.97 → 1.29 m
  (`trench_80`); confidence 0.93–0.998 in cells with a charted sounding vs 0.47–0.77 without.
- Open work filed from #172, none blocking Stage 5: #212 (`tension` overshoots where the chart determines
  the slope — the `trench_80` regression), #208 (confidence does not admit a spline overshoot), #209 (a
  charted contour present in the chart but not constrained in the TIN), #210 (two dead `tension` knobs),
  #211 (viewer default surface still hard-coded `canonical`).
- Three lab tools (`iso_quality`, `confidence_gate`, `thalweg_render`) did not compile after the header
  refactor of the same day; repaired, so the validators this acceptance cites can run.
- Gate images: `gates/stage4_headline.png` (sha256 `e88eb3ff…`) and `gates/stage4_headline_diag.png`
  (`4a1ea64e…`).

## Recent delta (2026-12-14) — `tension` promoted to the product default; Stage-4 headline re-rendered (#170/#172)

- **Default flipped, not the registry:** `surface::kDefaultSurfaceMethod` is now `Tension` with the #159
defaults (`src/densify.h`), so `leadline densify` and the service worker build it without a flag.
`--surface canonical|naive|strip` are unchanged and explicit. Evidence: #170 post-#196 typed corpus,
hold-out shape geomean 0.9207 CI [0.8347, 0.9876], guard geomean 0.9643, guard worst 1.0022, 0 charts
worse than +5%, `rule=MET`; the single tune-pair guard regression (+14.59% on `US3EC08M__US5BALAD`) is
recorded in the report and is not part of the authoritative hold-out rule.
- `gates/stage4_headline.png` was regenerated on the new default over the fresh typed corpus
(`data-local/crossband_typed_194`) and re-registered in `gates/MANIFEST.md` with verdict PENDING.
**Stage 4 stays IN PROGRESS and #172 stays open** until the author eyeballs the figure.
- Side finding, not changed here: `src/cli/viewer_export.cpp` still pins `Canonical` as the
viewer's product surface; that is a viewer default, outside #172's Touches, and needs its own ticket.

## Recent delta (2026-12-09) — CDT engine inventory and consolidation plan (#192 item 5)

- [docs/CDT_ENGINES.md](docs/CDT_ENGINES.md) is now the architecture reference for which batch/live CDT
  machinery serves naive, canonical, strip, tension, service, viewer/stage4, diagnostic and lab paths. It
  separates current fact from a recommended post-#194 consolidation order and is linked from the Stage-2
  section of [docs/PIPELINE.md](docs/PIPELINE.md).
- This was documentation-only: no geometry, CMake, product behavior, default, crossing repair, arrangement
  support, or the open #194 typed-wall semantic decision changed.

## Recent delta (2026-12-09) — backlog/rules hygiene (#192 item 6)

- The #168 triage moves are applied: twelve stale July tickets closed in `completed/` with verdicts,
  #092/#107 parked in `future/`, #126/#139 requeued in `new/`; `backlog/wip/` now contains only the
  active corrective human-gated tickets #191/#194 (count 2).
- #163 is closed with its measured 1.50× build-speed result accepted as the revised terminal engineering
  target; the original 3× miss and CPU-saturation arithmetic remain recorded in the ticket and DECISIONS.
- The 2026-06-22 v2-relax entry is reconciled with BRIEF: while BRIEF is unamended it is historical design
  evidence, not operative permission to move original chart vertices/edges or generally snap-round pipeline
  input. AGENTS.md and docs/ROADMAP.md now say so.
- AGENTS.md's stale planned-module inventory is replaced by the post-#163/#192 product/lab layout.

## Recent delta (2026-12-09) — product/lab library boundary (#192 item 2)

- `leadline_core` is split into `leadline_product` and `leadline_lab`. `leadline` and
  `leadline_service_worker` link only `leadline_product`; tests and lab executables link `leadline_lab`,
  which depends one-way on the product library. The 28 product-unreachable modules are recorded in
  [backlog/completed/192_architecture_audit_drift_and_dead_ends.md](backlog/completed/192_architecture_audit_drift_and_dead_ends.md);
  none was deleted because the remaining negative comparators are still live gate/test evidence.
- This is build/library ownership only: no geometry, surface behavior, or the separate #163 compile-time
  target decision changed; that target was settled separately by the hygiene entry above.

## Recent delta (2026-12-08) — public repo, wave execution, frozen surface governance (#161/#164/#165/#169)

- **The GitHub repo is public:** `github.com/blurman-ai/leadline`. The portfolio-facing root README is
  part of #166; the accepted-gate provenance trail is [gates/MANIFEST.md](gates/MANIFEST.md), with the
  regenerated PNG bundle published as release asset `leadline-gate-images-2026-12-08.tar.gz` (#164).
- **#161 merged:** one surface registry serves `naive | canonical | strip | tension` through
  `leadline densify --surface <name>`. Changing the default requires both a hold-out gate/promotion
  report and a dated DECISIONS entry — #170 met that bar on 2026-12-14, so `tension` is the default.
  `--naive` / `--strip`
  are deprecated aliases kept for one release, with byte-identical output covered by tests; `tension`
  parity with the viewer worker is tested.
- **Wave execution replaces the old queue:** #161, #164, #165, and #169 are already integrated in this
  base. The rest of #161–#187 starts only when its dependencies merge; see the launch plan, not the
  historical `EXECUTION_QUEUE` P0 ordering. #165 hardened the local viewer server/preset path and #169
  added the warning-clean Release CI gate.

## Recent delta (2026-12-07) — `tension_surface` is the leading measured candidate (#158–#160)

- **#158 reach study:** the dense-TIN tensioned biharmonic surface smooths isobaths on every probe
  chart, but positional accuracy is chart-dependent. Examples: GR4APP12 `ref 48.3 → 43.5 m` (−10.0%)
  and `p95 164.8 → 133.7 m`; GR3CFQQK regresses `ref 90.9 → 98.7 m` (+8.6%). The only meaningful
  pre-existing global knob was `tensionScale`; PCG/warm-start/DEPARE-toggle knobs were essentially inert.
- **#159 principle integration:** inside `tension_surface`, the corpus-positive quartet P1/P2/P10/P3/P8
  is now the method default (Navier/Fritsch-Carlson contour normals, Dean power-space with adaptive
  exponent, open-coast curvature modulation, contour-strike anisotropy). Bank/thalweg and fluvial hooks
  remain opt-in; P11 sounding slope/curvature capping and P12 standalone AMLE are explicitly rejected.
- **#160 viewer loop:** interactive geomorphology knobs drive the C++ recompute worker with held-out
  truth overlay; Python/JS render only. This is an investigation eye, not evidence of promotion.
- **Not the product default:** promotion waits for the #167 tune/held-out corpus split and the #170
  two-axis gate. Until then any claim that tension is "the surface" is drift.

## Recent delta (2026-12-08) — lines-first hidden-isobath construction closed as an honest negative (#156)

- Phases 0–2 merged in `f7a228c`; phase 3 was not entered because the prerequisite failed. On
  GR4APP12's bracketed hidden-100 m population, sounding fusion improves the pure morph backbone
  (`ref→line` 251.4 → 174.0 m, coverage at 250 m 43.6% → 58.3%) but remains far worse than the naive
  surface control (130.4 m, 85.2%) and does not improve forward placement (275.3 → 282.5 m).
- Uniform-density iso-eye comparison shows the look is not a win either: fused texture resembles truth
  (197 vs 191 deg/km; naive 132), but the construction fragments into 124 components versus 19 truth
  and 13 naive. Verdict and continuation are documented in
  [backlog/completed/156_lines_first_hidden_isobath_construction.md](backlog/completed/156_lines_first_hidden_isobath_construction.md):
  next research is support-gated fallback plus component-aware construction, not scheduler wiring.

## Recent delta (2026-12-04) — shape quality is the promotion objective, and the canonical default does not measurably buy it (#154)

- **The gate has two axes.** Objective: hidden-isobath reconstruction deviation (world m), isobath-eye
  stats, flat-face census. Guard: Band-5 SOUNDG RMSE as a catastrophe tripwire only, reported stratified
  to insertion-affected vs untouched samples. Rule block in `backlog/EXECUTION_QUEUE.md`; measurement
  architecture in DECISIONS 2026-12-04.
- **`crossband_bench` scores the surface every variant actually builds.** `--holdout [L]` runs the hidden
  rung hold-out through the variant (new `StripDensify::Scheduler` — the canonical scheduler on the
  thinned chart, scheduler's own TIN), `--records` writes a per-sounding table the summarizer joins into
  matched strata; `XB iso` now carries the isobath eye for reconstruction and truth; `XB flat` the
  flat-face census. One command: `backlog/glm/shape_gate/corpus_154.sh`.
- **Re-score, 15 pairs × 6 variants, 90 cells, 0 failed** (`backlog/glm/shape_gate/REPORT.md`): shape
  geomean vs naive — `sched` **0.9932** (3/6 charts better, worst `JP34NC8G` +4.5%), `coarseonly`
  0.9927, `earsonly` 0.9977, `guardoff` 1.0092, `strip` 0.9919. **`sched / coarseonly` = 1.0006**: the
  scheduler's ranking and ear heights add nothing measurable over inserting 1024 P1 points and letting
  the Lawson flips re-triangulate. The isobath eye agrees (turn improves on 6/6 charts, but `coarseonly`
  reproduces it). The 0.9945 RMSE promotion was noise, and the shape benefit it was meant to justify is
  not visible either — the default's justification is now the author's decision, not a measurement.
- **Harness findings worth keeping:** the hold-out rung must be the chart's longest drawn interior rung
  (`widestHoldoutLevel`) — the middle rung of a fjord ladder is a 550 m line drawn once and the axis dies
  (74 957 m deviation, identical for every variant); a rung whose only lower neighbour is the 0 m datum
  leaves no bracket (`US3EC08M` 5.4 m). Guard strata: 0–192 of 90–3 862 soundings sit within 150 m of an
  insertion, and the *untouched* stratum also moves — flips are non-local, so `coarseonly` is the flip
  control, not "untouched".
- **Gates:** Debug ctest 2/2 (417 unit tests, three new), Release clean, scoped `lint.sh` green,
  `archcheck --duplication` 64 pairs (baseline 64).

## Recent delta (2026-12-04) — `leadline densify` builds the canonical surface by default (#153 promoted)

- **The product default inserts points.** `leadline densify` without flags builds the canonical
  surface — the Stage-3 mesh with the #153 insertion scheduler's points on it
  (`densifyChartCanonical`, `src/densify.{h,cpp}`). `--naive` keeps the old raw P1 mesh; `--strip` stays
  opt-in. DECISIONS 2026-12-04.
- **Corpus (15 pairs × 9 variants, 135 cells, 0 failed;** `backlog/glm/insert_scheduler/REPORT.md`**):**
  `sched` SOUNDG RMSE geomean **0.9945** of naive, worst 1.0060, no cell above +2% — the #152 promotion
  rule is MET. Controls: coarse-only points 0.9976 (so ≈ 0.3% is the scheduler's own), ears only 0.9959,
  guard off 0.9910, budget 4096 0.9955, link 0.25 0.9968. The strip path at the same 1024 points is
  1.0038 with two cells above +2% (`NO5D1211` 1.0807, `US5BALAF` 1.0218) — NOT MET; ranked live
  selection beats census order on 10 of 15 pairs (`guardoff / strip` geomean 0.9872).
- **Honest size:** one chart at −5.2% (`GR3CFQQK→GR5QQK08`), most within ±0.6%, the three NO pairs
  unchanged (253–431 truth soundings on 178k nodes). The corpus is a soundings-vs-soundings probe; the
  visual gate for the promoted default is still to be cut.
- **Speed:** on `JP34NC8G` (48k nodes) the default takes 11.5 s against 3.2 s for `--naive`. The first
  build took 33 s: `checkIsobathInvariants` ray-cast every land area per segment end. `LandQuery`
  (`src/land_mask.h`) keeps a bounding box per area and the slicing's land mask is reused: 4 s.
- **Gates:** full Release build clean, `leadline_tests` **414/414** (new
  `densify_canonical_is_the_chart_plus_insertions`), scoped `lint.sh` green, `archcheck` 63 pairs
  (baseline 64). `--naive` and `--strip` `.iso` and stdout byte-identical to the previous binary; the
  default prints the insertions the corpus measured (`GR4APP12` 900 + 124, `JP34NC8G` 799 + 225).

## Recent delta (2026-12-03) — #153 canonical insertion scheduler: living candidates on the current TIN

- **#153 implemented on branch `ds/153-canonical-insertion-scheduler`** (promoted to the `densify`
  default on 2026-12-04, see the delta above). `LiveCdt` (`src/cdt.{h,cpp}`): a constrained Delaunay
  triangulation kept by
  point insertion + Lawson legalization, per-slot versions, exact `TopologyChange`.
  `InsertScheduler` (`src/interpolate/insert_scheduler.{h,cpp}`): one loop — pop best, revalidate against
  the current topology, insert one point, invalidate what the rewritten slots owned, regenerate on
  newborn/touched faces only; journal, ban list, lazy heap. Sources: `ChartEvidence` — `CoarseFace` (P1,
  resolution) and `FlatEar` (strip-profile height) in `src/interpolate/insert_generators.{h,cpp}`.
- **Metric (measured into shape, recorded in the task file):** first the isobath-error area an insertion
  removes (`|z − z_P1| × W/G × meanEdge`), P1 faces are 0 and rank by the oversize ratio
  (`meanEdge / max(link, 0.10 × W)`, link factor 1.0); ears need no size gate, the #150 guard is live
  for them; water validity is LNDARE only. No mechanism flags. Benefit 0 means "no height evidence",
  not "no change": in the corpus bench 1024 coarse-only points still move 937 of 3862 samples on
  `JP34NC8G→JP54NC8H` (Lawson flips), so every corpus run carries a coarse-only control.
- **Gates:** Release `leadline_tests` **413/413**, Debug `ctest` **2/2**, scoped `lint.sh` green
  (clang-format-18, cppcheck, lizard), `archcheck --duplication` 64 pairs (baseline 66, none in the new
  code). Falsification tests: ear collapse, stale owner, regeneration, determinism, invariants, group
  rule, `LiveCdt` legality + interior identity vs rebuild.
- **Real chart (GR4APP12, 92 890 faces, budget 1000):** 876 coarse + 124 ears, run 0.75 s, build 2.5 s,
  peak RSS 94 MB, all topology and #151 isobath invariants 0. AU439145 (559 123 faces): run 5.5 s per
  1000 insertions, build 49.5 s, RSS 422 MB. No rebuild per insertion. Release `ctest` 2/2 as well.
  With the ear guard off (`--guard 1`) the whole budget goes to ears on GR4APP12 (1000 / 0).
- **Side fix:** `resolveWallNodeDepth` was O(wall nodes × half-edges) (1.46 s on GR4APP12, ~66 s on
  AU439145) — now one vertex → half-edge index, bit-identical depths.
- **Corpus hook ready:** `crossband_bench --variant sched` (budget, guard, link, ears-only,
  coarse-only) evaluates the scheduler's own TIN; naive reproduces the #152 numbers exactly
  (`JP34NC8G 8.507`, `GR4APP12 4.341`).
- **Promoted 2026-12-04:** the scheduler is the `densify` default (delta above). Still open: a
  pre-existing `delaunayConstrained` hang when a constraint runs along the scalloped hull (own ticket),
  initial census cost on the largest chart (~45 s), a y-interval index for the land ray-cast.

## Recent delta (2026-12-03) — greedy edge-split corpus closes as measured negative

- **#152 closed.** The selected greedy edge-split operator was extracted into
  `src/interpolate/greedy_split.{h,cpp}`, given deterministic/invariant tests, wired as
  `crossband_bench --variant greedy`, and made corpus-viable by orientation-aware incremental topology
  updates. After the negative verdict the live extraction was removed again; commit `c562fbb` preserves
  it as history rather than leaving another insertion path in `src/`; post-cleanup suite is 405/405 green.
- **Binding corpus result:** all 15 Band 3/4 → Band 5 pairs ran at budget 1024. Band-5 SOUNDG RMSE
  geomean ratio greedy/naive is **1.0010**; worst cell `AU439145→AU5HAS01` is **1.0096**. Invariants
  are clean everywhere (`bracket_viol`, `orig_moved`, `inverted`, `topo_viol` all zero), but the
  promotion gate requires geomean < 1.0, so greedy is rejected as production insertion. Over-depth
  p95/max are essentially unchanged; absent-isobath deviation is unchanged to slightly worse where
  present.
- **Interpretation:** edge-kink energy is a smoothness objective, not a depth-fidelity objective.
  On GR4APP12 the energy falls `212811 → 164326` while RMSE stays `4.341 → 4.355`; budget 4096 still
  leaves RMSE `4.355`. At that point the production default remained naive P1 (superseded by the
  2026-12-04 #153 promotion). Logs:
  `backlog/glm/greedy_edge_split/corpus152/summary.tsv`.

## Recent delta (2026-12-03) — 2D edge-kink tension & `kink_audit` (`glm/elastic-kinks`)

- **9-cycle evolutionary patch study landed (`b864aea`).** Full trajectory and ablation in
  `backlog/glm/elastic_kinks/{REPORT.md,LAB_LOG.md}`. Shipped `src/validate/kink_audit.{h,cpp}` (+ 5 unit
  tests) and `tools/patch_lab.cpp` (`suite.sh`, 5 real/synthetic patches in 2.5 s).
- **Findings:** source-turning allowance (`phi_allow`) proves ~100% of edge-kink tension on `curvy` and
  ~55% on `GR4APP12` is explained by the chart's own contour turns; on steep walls (`NO5D1211`,
  `trench_80`) kinks sit on slivers where ~99% of flips hit the Rippa-92 guard. `z`-descent on top of
  Hormann C1 and integer `xy` moves are inert (`moved=0`); allowance-guarded flips drop `JP44MONC`
  unexplained kink energy **−44%** (`HOLD −0.26%`), and directed hinge insertion cuts `GR4APP12` mid-edge
  unjustified kinks **−17%** (`65 → 54`), while Band-5 truth RMSE stays flat (smoothness and fidelity
  decouple; C1 Clough-Tocher already gives `10.2°` vs P1 `25.1°` for display). Naive P1 `densify` default
  stands per `DECISIONS.md` 2026-12-02.
- **Gates:** `ctest` 2/2 (408 unit tests), `scripts/lint.sh` & `archcheck` (0 new clones) clean.

## Recent delta (2026-12-02) — 5-region Band 3/4 → Band 5 study (JP/GR/NO/AU/US)

- **15-pair cross-band validation landed (`ef783dc`).** Full report in
  `backlog/glm/enc_breakthrough/REPORT.md`. New opt-in modules: `depare_index.{h,cpp}` (point-in-DEPARE
  brackets), `sounding_field.{h,cpp}` (Wendland C2 residual field), `flatEarsShallowOnly`
  (`--strip-ears-shallow`), `hormannPrior()` dedup, and `crossband_bench` stratified error anatomy
  (`XB strata`, `XB depare_clamp`, `XB worst_site`).
- **Key findings:**
  - The −1..−3% Band-5 `SOUNDG` RMSE ceiling is a proven chart-vs-chart information floor (JP/NO cards).
  - `#150` default regressed US estuaries (`US5BALAF +77%`, `BALAE +13.3%`, `BALAD +6.3%`) and `NO5D1211`
    (`+8.4%`); `shallow+depare` eliminates all US regressions (`0.994 / 0.999 / 1.022`), flips `JP54NC8H`
    to a win (`0.992`), and hits the best-ever `GR5QQK08` (`7.385 m`).
  - `DEPARE` ceiling-only enforcement (`z <= DRVAL2`) carries −5.1..−6.6% JP/AU potential without floor
    conflicts.
- **Gates:** `ctest` 2/2 (398 unit tests, 10.6 s Release), `scripts/lint.sh` & `archcheck` (0 new clones) clean.

## Recent delta (2026-12-01 night) — real-ENC #149/#150, 80× CDT speedup, text optics

- **#149 DONE:** `tools/enc_to_chart.py` handles non-polygon `DEPARE`/`LNDARE`/`COALNE`/`SOUNDG` (all 12
  JP/GR Band 3/4 + Band 5 cells convert `collapsed=0`) + `GEOREF` header; new `tools/crossband_bench`
  scores coarse Band 3/4 cells against overlapping Band 5 `SOUNDG` RMSE, `shoal_overdepth_p95`, and absent
  intermediate isobaths.
- **#150 DONE — P0 real-ENC regression fixed + ~80× CDT speedup:**
  - `src/cdt.cpp`: generation-stamped cavity, incremental `LiveMesh`, `vTri` fan-walk `findEntry`, Morton
    insertion order — **71k-node CDT 26.8 s → 0.33 s**; `JP44MONC` strip pipeline **69 s → 3.5 s**.
  - `src/geomorph/segment_index.{h,cpp}`: STR R-tree (nearest + proper-crossing, bit-equal to linear scan).
  - `strip_refine`: sounding-safe flat-ear-only default + relax fixes `JP44MONC` (`427.9 → 125.7 m`,
    `254 → 14` loops vs Naive `15`), beats Naive on **5/6 Band-5 `SOUNDG` RMSE**, **4/6 over-depth p95**,
    and cuts absent `30 m` isobath error by **7.5–10.1%**; `--strip-spanning` keeps `trench_80` **−38%**.
  - Text-only agent optics: `strip_lab --viewpoints K [--truth-chart ...]` emits Top-K diagnostic cards.
  - Gates: `ctest` 2/2 (394 unit tests, 10.5 s Release), `scripts/lint.sh` & `archcheck` clean.

## Recent delta (2026-12-02/03) — strip-default correction and insertion cleanup

- **2026-12-02 decision controls:** `leadline densify` defaults to naive Stage-3 P1. The strip path is
  experimental opt-in (`--strip`) because the 15-pair corpus measured its previous default as worse than
  doing nothing (geomean 1.050). The lines in the older 2026-12-01 delta below that say "now the default"
  are historical, not current.
- **2026-12-03 cleanup:** Powell-Sabin and the orphaned strip residual-prior knob are removed as measured
  dead ends. Greedy edge-split is the current lab candidate, not production; see
  `backlog/glm/greedy_edge_split/REPORT.md` and DECISIONS 2026-12-03.

## Recent delta (2026-12-01) — strip densification track (#145–#148) landed

- **#146–#148 DONE and wired into production (`853f77a`, `8d78542`).** General curved-slope strip
  densification (`strip_refine.{h,cpp}`) + sounding-aware elastic relaxation (`strip_relax.{h,cpp}`) are
  now the default path of `leadline densify` (`--naive` kept for Stage-3 comparison) and exposed in `/view`
  (`surface/strip-tin`, `map/strip-mid-isobaths`). Shared helpers deduplicated in `strip_common.h` (0
  `archcheck` strip clones).
- **Real multi-rung seabed result (EMODnet `trench_80`, 7 levels, 220 m held out):** auto-C1 on interior
  strips (both outer rungs present) cuts held-out contour error from **146.23 → 94.72 m (−35.2%)**
  (`ref mean 160.41 → 102.94 m`, −35.8%), drops flat faces **472 → 20**, halves free-edge dihedral
  (`0.2418° → 0.1185°`), and relaxes `281 / 1906` vertices around `Cartographic` soundings (`violations=0`,
  `originals-exact=0`). On 2-rung `curvy` (`{5, 15}`), linear profile stays active (`46.71 → 45.58 m`,
  `mean_turn 11.45° → 3.99°`).
- **Gates:** `ctest` 2/2 (390 unit tests + `gallery_profile_parity`), `scripts/lint.sh` clean,
  `archcheck --duplication` 0 new clones.
- **Next:** cross-band real ENC validation (Band 3/4 coarse charts vs Band 5 harbour truth underneath —
  Japan & Greece), followed by strip-side correspondence on sharp bends and channel/Stage-5 integration.

## Recent delta (2026-11-30) — strip inspector + hidden-isobath benchmark

- **#145 DONE — the strip track now has one eye and one ruler.** `src/validate/strip_bench.{h,cpp}` holds
  out one charted rung, rebuilds the TIN and measures the reconstructed rung against truth **in world
  metres** (per-axis `Quantizer`), separating bracketed-strip from unbounded/border samples. The `curvy`
  synthetic scene (headland + embayment bends) reports bracketed recon n=117, mean 46.71 / p95 100.83 /
  max 102.65 m, and the oracle insertion at the worst point drops CROSS `max abs(TIN − truth)` from
  1.975 to 0.969 m (156 after edges). The two-level real fixture honestly reports `have_strip=0`
  (unbracketed n=277, mean 6410.73 m) because it has no lower neighbour.
- **Instruments:** `strip_lab` emits deterministic PLAN/SECTION rows and `tools/plot_strip_lab.py` draws
  the plan + cross + along triptych with per-panel frozen depth axes (`gates/145_strip_*.png`). The viewer's `Section L`
  now slices **every visible surface** in its own colour and gained Side/Top view buttons
  (`gates/145_viewer_section.png`, 4 surfaces sliced).
- **Gates:** ctest 2/2 (83.87 s), 377 unit tests 0 failed, scoped lint clean (format/cppcheck/lizard).
  Committed 2026-11-30.

## Recent delta (2026-07-13/18) — estimator scoreboard + a one-to-one ingest

- **The headline question was reformulated, not the surface "fixed" (#125/#131/#123/#127).** The
  whole-field mean says "naive wins", but at the per-region *worst* node geo(mls) beats naive **23/25**
  (`worst_cell`); `geo_scoreboard` (#131) makes this a standing per-category fidelity+smoothness board
  (ct-gate ceiling −1.25%). #123/#127: geo/hss regress only on the slope stratum where naive is already
  near-exact, `case1` is a conservative composite that never loses to naive by construction, and there is
  **no transferable between-contour shape** to learn (`profile_shape`: shallow strips are a shotgun cloud).
  This retroactively closed the #063 SPIKE. New instruments: `worst_cell`, `geo_scoreboard`, `case1_field`,
  `profile_shape`, `point_lab` microscope.
- **"Crossing constraints" on real ENC were ours (#129), then a one-to-one ingest (#133).** The CDT throw
  that killed US409860 for months was our own `round()` onto a grid coarser than S-57's quantum, flipping
  vertices across features they only touch (proven in exact rational arithmetic). #129: cm-grid stopgap +
  a *speaking* guard (`crossing_audit`, ingest-only, 0/602). #133: carry the source's native lon/lat
  integers, shifted to zero, exact-integer-rescaled to near-isotropy — **injective, collapsed=0 on all 602
  cells** (the ingest measures it and refuses to write a chart that violates it). `META` now per-axis
  (`scaleX scaleY`), readChart backward-compatible. US409860 builds a 45 205-vertex mesh, origBad=0.
- **Quantizer per-axis + a gate that makes an axis bug loud (#135).** `Quantizer::scale()` removed; every
  metre↔grid site declares its axis; an anisotropic fixture proven to FAIL on a deliberate axis-swap is
  the only thing that can see such a bug. Completeness proven by the compiler (delete `scale()` → build
  enumerates stragglers). Byte-identical on today's isotropic charts.
- **Insertion thread opened** (#136 elastic normals / #138 wider spline reach / #139 bridge triangles at
  the channel entrance) — the z-mechanism and where-to-insert halves of the #131 earmark. Lab-only.
- **Backlog housekeeping (2026-07-18):** 135 (DONE)/070/071/063 moved to `completed/`; 070/071 superseded
  by the ingest work, 063 subsumed by the estimator thread. Follow-ups filed: #134 (projection ~0.65%),
  #137 (rigorous per-axis diagnostics).

## Recent delta (2026-06-26/28, since the #106 TIMELOG marker)

- **#103 — working on sparse / sounding-only charts.** Reconstruct isobaths from DEPARE depth-area
  ranges when DEPCNT is absent; DEPCNT made optional in the converter; sounding-only feature support by
  sample density (Tobler/S-44); honest feature-support **census** (uncertain = fraction of ALL faces,
  slivers in a separate bucket — kills the misleading "100% uncertain"); support predicate = `levels < 2`
  (one level can't bracket); seabed **cross-section tool** along analysis transects. Gates `103_depare_*`,
  `103_section_*`, `103_sndonly_support.png`.
- **Channels from coherent components** (fix dd41b3b) — connected components + PCA elongation, not
  scattered per-face curvature. See DECISIONS 2026-06-27.
- **#106 — gallery viewer + 2-click cross-section** gate; classifier library-ized to
  `src/geomorph/feature_support`; node↔C++ profile parity in ctest. Landed in f6310bc; task closed
  (moved to `backlog/completed/`, 255ccc8).
- **#107 — coastline/quay wall to zero datum** (water breaks to 0, quay height). Landed in f6310bc; wip
  (visual gate pending).
- **#109 — repo now English-only** (comments/docs/logs/rules/memory).
- **#110 — dedup CLOSED.** archcheck `--duplication src` **19 → 0** pairs (shared `export/mesh_faces.h`,
  `interpolate/face_data.h`, `io_util.h`, `export/json_util.h`, `point.h`/`dcel`/`tin_field` helpers);
  CI now runs archcheck `--diff` on push to catch copy-paste without a PR (9516c14). Landed f6cd6e1/28b750b.
- **#086 — corner-smooth the synthetic test chart** (pointwise Chaikin on constructed, grid-snapped
  points; bracket verified ≤18 mm off isobath) fixes the marching-squares acute-angle artifact without
  smoothing real ENC input; spec now states the synthesis-vs-pipeline phase boundary (CLAUDE.md, BRIEF.md,
  #086, DECISIONS 2026-06-27). Landed d27f457 (feature) + ad8e709 (test) + 40ccdfc (docs).
- **Viewer raw-isobath layer + contour diagnostics** (fe0960b) — `map/contours-raw` layer shows
  un-generalized contours under the thinned/corner-smoothed ones; `contour_density` gained
  `reportAngles`/`reportJunctions`/`reportLevelFit` (the diagnostics that located the #086 root cause and
  proved bracket safety). Viewer launch/export/layers now documented in `docs/VIEWER.md`.
- **Clean-room: 7 stop-point citations approved** (dad618f) — public sources recorded for
  032/034/035/036/054/055/092 (PIANC 121, He et al. 2024, Mannarini et al. 2016 VISIR-I, Hugentobler 2004,
  Petrie & Kennie 1987, …); 5 stop-flags lifted, 032/036 stay documented frontier heuristics. Decision
  sheet: `backlog/citation_decisions.md`.
- **Backlog cleanup** (255ccc8) — 6 finished tasks moved to `completed/` (066, 072, 087, 099, 106,
  `_triage`), 044 parked to `future/`, `backlog/backlog_review.md` refreshed.

## Base (Stage 3) — closed

Densify isobaths between source-contours with naive (P1-linear) interpolation; terraces/kinks
intentionally visible (Stage 4 motivation). **Stage 3 gate:** before/after/truth + zoom, naive angular
vs smooth truth, no "bullseye" artifact at wall.

```
Foundation (Stage 0) — READY:
[x] 001 doc skeletons   [x] 002 cmake+harness   [x] 003 integer grid+geom
[x] 004 exact predicates (+exactness tests)     [x] 014 linters + checkers + CI

Stage 1 — CLOSED (M1 analytic ✓ + M2 real data ✓):
[x] 005 analytic seabed   [x] 006 coarse contours   [x] 007 sparse soundings
[x] 008 DEPARE 10–20 + wall   [x] 009 render hillshade+overlay
[x] 010 stage-1 gate + invariant  ← M1 ✓
[x] 011 EMODnet DTM ingest   [x] 012 NOAA ENC (S-57)   [x] 013 stage-1 gate real ← M2 ✓

Stage 2 — CLOSED (gate reviewed by author ✓):
[x] 015 constrained-edges (Anglada)  [x] 016 chart→CDT adapter  [x] 017 DCEL + wall-barrier
[x] 018 `cdt` command + .tin v2 + gate  [x] 019 invariants in CI  → gates/stage2_cdt_analytic.png ✓

Stage 3 — CLOSED (gate reviewed by author ✓):
[x] 020 P1-surface over CDT (`tin_field`) + honest wall-node depth (killed 0-spike)
[x] 021 face-marching isobaths (`contour_tin`): tie-rule, determinism, bracket-consistency
[x] 022 `densify` command + .iso + gate-triptych  → gates/stage3_naive_isobaths.png ✓

Stage 4 — IN PROGRESS (advisory surface + morphology; methods in docs/GEOMORPHOLOGY_METHODS.md):
[x] slope/aspect · confidence · C1 display surface · wall z-double · probe/export infrastructure
[x] sparse/sounding-only input: DEPARE→isobaths, sounding-density support, honest census (#103)
[x] gallery viewer + 2-click cross-section gate; feature-support library (#106)
[x] coastline/quay → zero datum (#107 step 1; typed-wall semantics continue through #192/#194)
[x] channels from coherent connected components, not per-face curvature (dd41b3b)
[x] 094 wall-aware contour extraction — isobaths snap to break-line at wall (3621a78)
[x] one-to-one S-57 ingest: native integers, collapsed=0/602, per-axis Quantizer (#129/#133/#135)
[x] estimator scoreboard: worst_cell/geo_scoreboard/case1_field/profile_shape; headline reformulated
    (#125/#131/#123/#127) — geo wins at per-region worst; no transferable between-contour shape
[x] strip-based TIN densification + sounding-aware elastic relaxation wired into `densify` & `/view`
    (#145–#148: −35.2% held-out contour error on real EMODnet `trench_80`, 390/390 tests green)
[x] canonical adaptive insertion scheduler + two-axis shape/depth promotion gate (#153/#154)
[x] tensioned biharmonic surface study, geomorphology principles, interactive knobs (#158–#160)
[x] one product-surface registry with frozen `canonical` default (#161)
[x] lines-first hidden-isobath probe closed as measured negative (#156)
[~] curvature/flow/thalweg/carve/DDT/sliver/skeleton — partially implemented as experiments/gates
[~] insertion height-source frontier: support-gated/component-aware morphology after the #156 negative
[x] product closure: #167 corpus split done · #170 surface decision PROMOTED `tension` (2026-12-14) · #171 confidence outputs done · #172 headline accepted 2026-12-14 on the validator record
[ ] validation/story: honest per-region RMSE + confidence/advisory framing, no false "geomorph beats P1"
```

## What already exists

- **Gates:** Stages 1–3 closed, with committed provenance in [gates/MANIFEST.md](gates/MANIFEST.md)
  and regenerated images in the `gate-images-2026-12-08` release asset. Stage 4 remains open; its
  historical headline artifact is explicitly diagnostic, not acceptance. Experimental gates include
  `headline_*`, `confidence_analytic.png`, `084_ddt_*`, `skeleton_083a.png`, the #103 set, the #145 strip
  triptychs, and the #158–#160 tension/viewer images. The #106 gate is the interactive gallery viewer.
- **Product pipeline:** `predicates`/`quantizer`/`grid` + sparse chart ingest (including DEPARE-only and
  sounding-only) → CDT/DCEL/wall barrier → `tin_field` P1 baseline → one registry-selected densify
  surface (`tension` default; `canonical`, `naive`, `strip` explicit) → VTK/viewer/probe/gallery export.
  A confidence model exists, but #171 still has to carry it through every depth-bearing output.
- **Experiment pipeline:** tension-surface geomorphology hooks, `MLS/TangentBlend`, DDT,
  sliver/off-center refinement, thalweg/skeleton/carve, local feature detectors, Hormann/placement
  backlog. These modules are not product default without a hold-out gate and a recorded decision.
- **Tests:** `leadline_tests` + node↔C++ profile parity in ctest. `scripts/check.sh` remains canonical
  heavy gate (lint + pre-push build/ctest). 449 registered `LL_TEST` cases; ctest suites 2/2 green
  (`leadline_tests`, `gallery_profile_parity`) — verified 2026-12-08 on this branch.
- **Quality/CI:** `.clang-format`, `.clang-tidy`, `scripts/check.sh`, `.github/workflows/ci.yml`
  (Debug matrix, Release gcc-13, static analysis, archcheck, coverage).
- **License:** `LICENSE` — MIT. Repo is English-only (#109) and public at `github.com/blurman-ai/leadline`.
- Real data fixtures: `tests/fixtures/real/{trench_80.grid, enc_us5ny1cm_sub.chart, SOURCE.md}`.
- Backlog: current execution is the #161–#187 wave plan. The #168 triage is applied;
  `backlog/wip/` contains only corrective #191/#194, and requeued/parked tickets carry their
  2026-12-09 disposition notes.

## Blockers / expectations

- **Stage 4 is closed; the open work is filed, not blocking:** #212/#208 (surface and confidence on the
  `trench_80` scene), #209 (chart ingest), #210 (dead knobs), #211 (viewer default). Stage 5 (#173) is
  unblocked.
- **Confidence is not yet productized:** the model exists, but #171 must carry per-cell confidence into
  every depth-bearing output before the advisory framing is complete (BRIEF §0.5).
- **Insertion morphology is still open:** #156 closed the first lines-first construction honestly; the
  next mechanism must gate fallback branches by independent support and handle component emergence.
- **#134 projection**: the equirectangular metric is ~0.65% wrong (anisotropic → distorts shape). Open
  design choice — needs a measured decision (per-axis geodetic scales vs a real projection) before code.
- **Backlog hygiene residue:** `wip/` is capped at corrective #191/#194 and #163 is closed at its
  measured 1.50× target. Downstream human-gated #170/#172 remain requeued in `new/`; their pending
  author/product gates are unchanged.
- `scripts/check.sh` is the canonical check; manual `ctest --test-dir build` on CMake 3.18 may show 0
  tests — run from the build directory or via the hook.

## Next step

Take the next ticket from [backlog/QUEUE.md](backlog/QUEUE.md) (surface: #228, #229, #230, #223, #224); do not
touch the running #227 and #226 threads. No production default change outside #161.
