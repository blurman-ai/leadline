# LEDGER — #221 continuous landform-region sweep on the #220 synthetic testbed

Scope: Python research prototype under `backlog/glm/221/` only; no edits to `src/*`, `tools/*`,
or `#220` files (`backlog/glm/220/`, `tests/fixtures/synthetic/regions/`). No truth object or
truth path is passed to any candidate; the runner asserts this by signature and by a guarded
feature wrapper. All scenes and gates stay inside the product depth band (<= 50 m; #082).

Frozen inputs: the 8 committed #220 scenes/truth/charts (`SCENE_MAP.md` maps #221 semantic IDs to
#220 fixture names). Chart-only candidate inputs are the `regions_bench` TSV features plus
chart-geometry fields computed in `features.py` (multi-scale TPI/BPI, curvature, structure
tensor, contour/sounding/wall fields, unary scores) — never truth memberships.

## Working steps

1. Read `AGENTS.md`, `#221` ticket, `#219` digest/LEDGER, `#220` RESULTS/LEDGER/code; record
   pre-run predictions in this ledger.
2. Implement common chart-only feature layer, families A–E + `baseline_218` + `controls` under
   `backlog/glm/221/candidates/`; add `SCENE_MAP.md` and `metrics.py`.
3. Implement deterministic `run_sweep.py` (one command) producing `RESULTS.json` (byte-identical
   on repeat), `RESULTS.md`, timing file, and gate PNGs in `gates/221/`.
4. Run negative-control calibration and the full grid; verify determinism; write post-run
   comparison and open questions here.
5. `bash scripts/check.sh`, commit stages, `git push origin HEAD:master` (no `--force`).

## Pre-run predictions (written before the first sweep run)

Common unary assumption: the chart-only unary layer of #219 §2 (multi-scale TPI/BPI, signed
curvature, strip width/steepness/chord deviation, sounding plane residual/density, wall/land
distance) will give a usable shelf/slope background and a strong wall band, but weak, noisy or
ambiguous localized unaries (channel/pit/bank/bay) at sparse contours/soundings; pit vs bay and
channel vs pit will be confused by scale, and shelf vs slope has no chart-only absolute scale
(especially `bay_wall_channel`, whose background is shallow-coastal but steep).

### Family A — morphometric unary + symmetric screened Poisson

- Expect identity/coherence/false-ring gates to pass on `flat_shelf_sparse` and possibly
  `linear_slope_wavy` / `curved_basin` at large `l_lambda` (1–2 `w_chart`), because the background
  unary is smooth and symmetric diffusion removes speckle; small `l_lambda` may leave contour
  stripes and false rings around isolated soundings.
- Expect failure on localized truth classes (channel/pit/bank/bay) via identity (IoU_0.5 < 0.70)
  and leakage: symmetric smoothing widens channel into slope (`leakArea`, `pen95/w_chart`), and
  cannot separate nested bank-in-channel (no direction in `L`); nested `childRecall` low,
  `Xt` high. Wall class may pass narrow identity only if the scale-tied wall band matches, but
  smoothing widens it (`w_eff`).
- Expected artifacts: broad transition width at `l=2*w_chart`, channel-merged-with-slope leak,
  false rings around isolated soundings at small smoothing, nested bank washed out.
- Simplex variant expected slightly better partition on single-region scenes, worse nested
  coexistence (partition of unity cannot keep channel=1 and bank=1 at the bank core).

### Family B — directed random-walker / label propagation with `K`

- `K_sym` (all ones, normalized context) reduces mathematically to A on the same unary; expect
  near-identical numbers (control that directed `K` is the only difference).
- `K_dirA` (`K_bank->channel=1.0`, `K_channel->bank=0.25`): expect bank membership to expand into
  the channel context and child bank recall to improve relative to `K_sym`; expect a **parent
  channel recall drop** at the bank core because truth channel=1 and bank=1 coexist there, so
  restricting `K_channel->bank` removes channel membership where bank owns context. Prediction:
  child improvement arrives together with parentRecall loss > 0.05 → the asymmetry gate as
  written likely fails; mechanism recorded either way.
- `K_dirB` reversed: expect the mirror trade-off (parent recall up, child recall down).
- Expect same leakage/identity failures on non-nested localized classes as A; fixed-point
  damping may shrink/oscillate on strongly asymmetric `K`. Wall/coast barrier must be zero
  conductance or fields leak across the quay (`bay_wall_channel`).
- Artifacts: channel flooding bank or bank flooding channel depending on direction; false rings
  on flat shelf inherited from unary; smooth wide transitions.

### Family C — convex phase-field / Potts (simplex + one-sided TV + `K`)

- Simplex partition of unity cannot represent the nested truth (channel=1 and bank=1 at bank
  core); expect `nested_bank_in_channel` identity / `childRecall` / parent recall to fail
  structurally regardless of parameters, with the child or parent losing at the core.
- Expect cleanest transition width and component counts on single-region scenes
  (`flat_shelf_sparse`, `linear_slope_wavy`) where perimeter energy regularizes; small compact
  features (pit/bank) risk perimeter collapse at low `lambda_d` or large `eps`, and phase
  collapse/flat field when data weight is small relative to TV.
- Expect `eps=2*h_med` too wide (`w_eff/w_ref` failure on narrow features) and `eps=0.5*h_med`
  near mesh-edge cliff (`w_eff/h_med` borderline, J95); directed one-sided TV changes boundary
  bias but cannot add coexistence; expect asymmetry gate failure for the two-level/partition
  reason (channel truth inside bank).
- Artifacts: phase collapse / erased small bank/pit, overly sharp or facet-scale interface,
  channel merged with slope at small lambda_d.

### Family D — Morse–Smale / persistence / watershed soft memberships

- Expect clean component counts (low speckle, `C_0.5` close to truth) thanks to union-find
  extrema and persistence weighting, and good stability to facet noise after 1–2 smoothing
  rings; but sparse contours produce spurious critical points, and one global persistence scale
  is not tied to chart strip width.
- Expect identity failure on localized classes and on `nested_bank_in_channel`: the small nested
  bank has low depth persistence relative to the channel and is likely **persistence-erased**
  (`childRecall` low); pit may be kept by superlevel persistence but bank/pit separation relies
  on unary class assignment at extrema; geodesic softmax gives very wide or fragmented fields
  depending on `sigma`; walls block geodesics but basins may still touch barriers.
- Expected artifacts: persistence-erased nested bank, spurious critical points/noise islands,
  gap bridges (geodesic membership merging across sounding gaps), wide transitions at large
  `sigma`. Directed `K` is not in D's pre-declared grid; persistence containment is reported
  separately from the diffusion families.

### Family E — anisotropic CED + channel-aligned flow accumulation

- Expect CED to keep shelf/slope smooth and contour-aligned, especially strong anisotropy
  (`alpha=0.05`), but expect **channel merged with adjacent slope**, smearing of the nested bank
  across the channel, and gap closure (`leakArea`, `contourLeakRate`, `w_eff` failures).
- Flow accumulation on chart P1 faces: flat/slope faces have near-zero gradient; deterministic
  tie/priority routing is expected to create false channels from contour slivers and boundary
  outlets (`flat_shelf` / `trapezoid_channel`), and accumulation sinks highlight pits/basins
  rather than only channels. `alpha=0.5` approaches isotropic diffusion (A-like).
- Directed `K` on nested scene expected to show the same coexistence trade-off as B; wall
  barrier must zero flux/conductance or the bay/quay leaks.
- Expected artifacts: channel merged with slope, false thalweg/channel from flow routing, closed
  gaps/gap bridges, nested bank smeared.

### Negative controls (must behave as in #219 §1.2)

- Binary truth indicator: IoU=1 but must fail transition/width (`J95`, `Jmax`, `w_eff`).
- Random field: must fail identity (`softIoU < 0.35`) and fragmented components.
- Constant field 0.5: must fail identity (Brier/soft agreement on localized classes),
  components/leak.
- `#218` hand-ramp baseline: expected to fail coherence/islands/leak on flat-shelf, channel and
  nested scenes, and bank/pit/wall classes are structurally absent; record if it unexpectedly
  passes a gate before trusting that metric.
- Pure harmonic/screened smoothing without regime coupling: continuity-like but no directed
  nesting; not expected to pass localized identity/nested gates.

### #219 E1–E6 predictions to check after the run

- E1 (single global scale/threshold insufficient): expect confirmed on localized classes and
  shelf/slope background in `bay_wall_channel`.
- E2 (plain harmonic fixes speckle but leaks, symmetric): expect confirmed for A/B_sym.
- E3 (directed `K` needed for nesting): structural lack of direction in symmetric operators
  expected confirmed; whether the simple 2-entry `K` satisfies the written asymmetry gate with
  coexisting truth is open (predicted no, due parentRecall drop/trade-off).
- E4 (topology gives nesting/component count but fragile): expect confirmed (good comps, small
  bank erased / weak localized identity).
- E5 (CED/flow helps contour continuity but merges/leaks): expect confirmed.
- E6 (phase-field clean interface but perimeter collapse/nesting/scale issues): expect confirmed.

## Post-run conclusion (measured; full tables in `RESULTS.md` / `RESULTS.json`)

Command: `PYTHONHASHSEED=0 python3 backlog/glm/221/run_sweep.py --out backlog/glm/221/RESULTS.md
--json backlog/glm/221/RESULTS.json`. Two full runs produced byte-identical `RESULTS.json`
(diff empty); full sweep wall ~120 s including plots, all per-scene-candidate medians <= 0.24 s,
33 gate PNGs in `gates/221/`. No winner selected.

### Family-by-family outcome vs pre-run predictions

- **Common chart-only unary layer (all families).** Multi-scale TPI/BPI, curvature, steepness,
  chord deviation, sounding residual, bank_mu, merge_deep/shallow and scale-tied wall band give
  usable shelf/slope/pit/bay/wall evidence, but channel and bank unary amplitudes are weak
  (median ~0.4-0.5, p90 ~0.95 because truth regions include wide transition skirts). In
  `bay_wall_channel` the fixed chart steepness threshold labels the background as slope, so
  `q_shelf` is ~0 there: chart-only absence of a depth-band/semantic shelf prior is visible
  (open question #1 from #219). Most identity failures below are therefore unary-limited before
  the family operator matters; trade-offs still separate the operators on the classes whose
  unary is usable.
- **A — screened Poisson.** Passes identity/coherence/false-rings/leakage/transition on
  `flat_shelf_sparse` and `linear_slope_wavy` only (2/8 identity, 3/8 leakage, 3/8 transition
  across scenes). `l_lambda` at `0.5-2 * w_chart` over-smooths compact pit/bank (pit IoU0.5 0;
  `w_chart=337 m` on `pit_in_shelf` is larger than the pit feature) and broadens channel edges
  (`w_eff/w_ref` up to 5.5, `leakArea` >0.15, `pen95/w_chart` >50). Simplex projection trims
  islands (`A_simplex` leakage 1/7) but cannot reproduce nested coexistence and reduces some
  classifications. Prediction confirmed.
- **B — directed label propagation with K.** `K_sym` reproduces A exactly (same operator on the
  same unary). `dirA`/`dirB` change nested soft IoU by <=0.02 and child thresholded recall is
  0 (or <=0.07 on bay); no directed variant satisfies the asymmetry gate (need >=0.10 child
  improvement). The structural reason is the pre-observed one: truth channel=1 and bank=1
  coexist at the bank core, so a 2-entry K plus weak channel/bank unary cannot move child recall
  by 0.10 without losing parent membership; barrier-pinned B keeps source classes off land
  (soft land leak 0.000 vs 0.077 natural). Prediction confirmed including the parent/child
  trade-off mechanism; the asymmetry gate is not met by this operator.
- **C — convex primal-dual simplex phase-field.** Best family on compact features where no
  `w_chart` smoothing is used: pit IoU0.5 up to 0.47-0.49 (A/D 0), trapezoid channel up to 0.33,
  bank_on_slope bank 0.34-0.36; coherence passes 4/8 scenes, transition 3/8 (same as A/B/E
  because unary ramp widths dominate). Simplex partition of unity structurally erases nested
  bank (child recall 0; channel recall 0.22-0.30) regardless of K; pit/bank perimeter collapse
  and low `lambda_d` cases cause Brier up to 0.31 and width failures. Barrier-pinned C still has
  soft land leak 0.120 (natural 0.133) because simplex projection assigns positive uniform
  membership to all-zero land vertices even when TV edges are blocked — a land mask or inactive
  vertex rule is required. Prediction confirmed (structurally).
- **D — persistence / Morse-Smale soft memberships.** Best component/transition behaviour
  (coherence 2/8, transition 4/8; clean components on single-region scenes), but localized
  identity fails everywhere (min IoU0.5 0; Brier up to 0.92), geometry `sigma` gives broad
  transitions or collapse (`collapse_frac` 0.2-0.84 on 6 scenes because kernels decay below 0.1
  far from extrema), false rings appear on `flat_shelf_sparse` (3 at nominal, prediction
  confirmed), and nested bank is persistence-erased (`persistence_erased_bank=1`, child recall
  0). Coarsening stability fails on most multi-class scenes (component/recall change >0.1).
  Prediction confirmed.
- **E — anisotropic CED + flow accumulation.** Best channel/bank localized numbers:
  trapezoid channel IoU0.5 up to 0.47, nested channel recall 0.40, bank recall 0.14-0.20
  (`E_dirB`), bank_on_slope bank 0.40-0.43; identity still only 2/8 scenes, leakage 2/7,
  transition 3/8. CED closes/widens regions (`w_eff/w_ref` up to 5.46, false rings 22 on
  `bay_wall_channel`, 6 on linear slope), flow accumulation on chart P1 facets is nearly flat
  (routing sinks at facet maxima), producing false channel rings rather than clean thalwegs.
  `E_dirB` improves nested child recall 0.138 -> 0.202 (+0.064) with parentRecall unchanged
  (+0.000), i.e. the direction helps but stays below the 0.10 asymmetry threshold; Xt stays 0.
  Barrier-pinned E keeps soft land leak at 0 (natural 0.040). Prediction confirmed.

### Negative controls and assertions

- Binary truth indicator: IoU0.5=1 / Brier~0 on all scenes, transition/width fails on 6/8
  scenes with internal truth boundaries (full-domain shelf/slope have no internal boundary); it
  also fails literal coherence `largestShare>=0.85` on 3 scenes because truth itself is
  multi-component there (`shelf` north+south of a channel, `wall` coast+quay) — the gate is
  mis-specified for multi-component truth classes and is reported raw, not silently relaxed.
- Random field: identity fails 8/8; max localized-class softIoU 0.296 (<0.35, assertion holds).
- Constant 0.5: identity fails 8/8; coherence/leakage fail on 6/8 localized scenes; on
  full-domain shelf/slope Brier 0.25 already fails identity.
- `#218` hand-ramp: fails trapezoid_channel (identity/coherence/leakage) and bank_in_channel
  (identity/coherence/nested recall), but **unexpectedly passes flat_shelf** all gates:
  softIoU 0.787, thresholded IoU0.5=1.0, Brier 0.045, no internal boundary so transition is N/A.
  Recorded before trusting flat-shelf identity: thresholded IoU+Brier do not catch the soft
  calibration gap (#218 shelf ramp saturates above 0.5), and bank/pit/wall are absent.
- Pure harmonic control equals A box nominal by construction (no regime coupling); it passes
  only the same two single-region scenes.

### Barrier-pinned vs natural on `bay_wall_channel` (open question #5)

Pinned barrier conductance gives soft land leak 0.000 for A/B/E (natural 0.077/0.077/0.040) and
D 0.000 in both (extrema are on water and geodesics are blocked); C is 0.120 pinned vs 0.133
natural because simplex projection itself assigns uniform positive membership on all-zero land
vertices. Thresholded wall-crossing fraction is 0 for all active non-wall classes in both
variants (fields are below 0.5 on land), so the soft land leak is the discriminating number.
Answer: barrier-pinned variants are required for source classes; blocking TV edges alone is not
enough for a simplex field — land vertices need explicit inactive/exclusion handling.

### #219 E1-E6 status after measurements

- **E1 (single global scale/threshold insufficient):** confirmed — no family passes identity on
  more than two scenes; compact pit vs chart-scale `w_chart`, shelf/slope semantic ambiguity in
  `bay_wall_channel`, and weak channel/bank unaries across scenes.
- **E2 (plain harmonic fixes speckle, leaks, symmetric):** confirmed — A/B_sym pass single-region
  scenes but leak/widen channel/bank/bay; symmetric `L` cannot distinguish nesting direction.
- **E3 (directed K required for nesting):** structurally supported (symmetric operators have no
  direction; directed K changes nested soft IoU and E child recall directionally), but the
  simple two-entry K did **not** reach the written asymmetry gate on this chart-only unary;
  the coexistence truth (`channel=1` and `bank=1` at the core) makes the parent/child margin
  small without a stronger channel inside bank unary. Open: identifiability of K on real charts
  and whether a geometry-modulated K(x) or two-level field is needed.
- **E4 (topology gives components/nesting cheaply but fragile):** confirmed — D has clean
  components/transition but persistence-erased nested bank, collapse far from extrema, false
  rings on flat shelf, and coarsening instability.
- **E5 (CED/flow continuity vs merging/leaks):** confirmed with nuance — E improves channel/bank
  IoU and never leaks across barriers, but widens/closes gaps, creates false rings, and P1 chart
  flow accumulation is mostly flat/sink-dominated on sparse facets.
- **E6 (phase-field clean interface but perimeter collapse/nesting scale):** confirmed — C is
  strongest on compact pit/channel and cleanest coherence, but simplex cannot nest and needs a
  land/vertex rule; interface width follows the unary ramp rather than `eps` alone at `h_med`.

### Open questions (no winner selected)

1. Scale transfer to real ENC charts: `w_chart` as global `A/L` is a poor single scale for
   compact features isolated inside wide-strip charts (pit_in_shelf) and for `bay_wall_channel`;
   need a local strip-width definition and per-regime scale fields.
2. Chart-only unary calibration: channel and bank amplitudes are too weak for thresholded recall
   gates; how much is fixable with chart-only curvature/TPI/merge-evidence and how much requires
   soundings/contour-context? Test on real charts before promoting any family.
3. Directed K identifiability: with coexisting truth, which `K_{r->s}` entries are observable
   from chart-only fields, and does geometry-modulated K(x) or two-level hierarchy satisfy the
   asymmetry gate without fitting one scene?
4. In-loop cost for `#216` greedy insertion: offline field quality only was measured here;
   refresh frequency and P1 interpolation onto new vertices remain untested.
5. Barrier/land handling: simplex fields need explicit land vertex exclusion; test on real
   coast/quay charts rather than the single synthetic wall scene.
6. Metric/gate calibration: literal `largestShare>=0.85` fails exact truth on multi-component
   truth classes, and flat_shelf identity (full-domain shelf, no internal boundary) can be
   passed by the rejected `#218` ramp; the dispatcher should decide whether to amend these gates
   before using them as promotion evidence.
7. Prototype fidelity: the sweep runs on the `#220` 10 m sampling grid with Python prototypes
   (no scipy; DCT/CG/BiCGSTAB/Chambolle-Pock matrix-free), not on the C++ TIN directly and with
   no direct comparison to the product `src/geomorph` implementations.

## 2026-12-16 — Point sampling on the source TIN

`regions_bench` copied the containing face's centroid depth into every sample.
`features.py` interpreted those depths as point samples when estimating local
shape. At (510 m, 500 m) in `pit_in_shelf`, face 798 supplied 12.66664 m.
The P1 depth evaluated at the sample is 13.53069 m. The centroid-depth input
reversed the curvature sign there.

Commit `3a45f92` evaluates P1 at the query point and preserves the original
face descriptors. After building `regions_bench` in Debug, run
`bash backlog/glm/220/verify_sample_depth.sh`. The check fails on the old
exporter. With candidate `C_sym_eps1_ld2` on the original #220 masks,
replacing only the depth column changed IoU at cutoff 0.5:

| Scene / class | Centroid | Point sample | Dense truth depth (with answer) |
|---|---:|---:|---:|
| pit_in_shelf / pit | 0.465 | 0.588 | 0.649 |
| bank_on_slope / bank | 0.341 | 0.429 | 0.399 |
| trapezoid_channel / channel | 0.318 | 0.314 | 0.318 |

On the original trapezoid TSV, setting only `q_channel` to the truth mask
increased IoU from 0.318 to 0.922 (with answer). The chart-only score missed
1390 of 2783 channel samples at cutoff 0.5 before the classifier regularized
the field. The weak half had a lower trough prior and a stronger pit score.

On fresh point-sampled TSVs, five chart-only probes using broad relative
depth, a softened trough term and a compact-pit penalty gave no common
improvement. The variant with the highest trapezoid score gave 0.309 there
(from 0.314) and 0.305 on `bank_in_channel` (from 0.279), with zero thresholded
channel samples on the flat-shelf and pit controls. No variant was adopted.

The full eight-scene rerun after the exporter fix completed with 33 plots.
For the nominal phase-field cell, the curved-basin bay IoU fell from 0.202
to 0.000. Its median score inside the truth bay remained about 0.392, while
the peak fell from 0.612 to 0.471 and the number of samples above 0.5 fell
from 871 to zero. The corrected bank-in-channel plot still shows a break in
the estimated channel at the nested bank and no thresholded bank component.
The sampling fix changes the measurement, so the archived #221 scores are
historical baselines for the centroid sampler.

### Basin follow-up and TIN coverage

At (600 m, 500 m) on `curved_basin`, correcting point depth raised the initial pit score
from 0.016 to 0.711 and reduced the bay score from 0.799 to 0.273. The code suppresses
bay evidence where pit evidence is high. Before regularization, simplex projection with
the corrected input still had IoU 0.420 for bay. The nominal solver reduced it to zero.
With regularization disabled, sharing the same data term and projection, IoU was 0.427.
Increasing the iteration budget from 60 to 240 and 600 left the nominal IoU at zero.

An exploratory pit test based on the ratio of short- to broad-scale depth deviations,
combined with the existing structure-tensor coherence for channel support, gave bay IoU
0.911 on `curved_basin`. It also marked 841 samples as bay on `linear_slope_stripes`
and 1021 on `pit_in_shelf`, both of which have no reference bay. Reject this combination.
We observed 8854 false bay samples on the decimated flat shelf while developing it.

An independent face-location probe found 212 queries outside the decimated flat-shelf TIN.
The exporter gave them depth zero and feature construction treated them as water.
Keeping the same scoring population, excluding unsupported depths during feature
construction removed all 8854 false bay samples inside the TIN. Other controls still failed.
The exporter now emits a missing depth outside the TIN. The #221 feature builder masks
those samples and its sweep keeps predictions empty there. Run the point-depth regression
check in `backlog/glm/220/verify_sample_depth.sh` with a rebuilt `regions_bench`.
Both sweep launchers now run the incremental build, since an old lab executable had
silently reproduced the previous centroid-depth defect after the source fix.

The revised sweep completed all eight scenes with 33 plots. The nominal phase-field
IoU on the full-resolution charts reproduced for every active class. On the
decimated curved basin, the worst class IoU change relative to the full chart fell
from 0.469 to 0.025 after masking unsupported depth. Debug ctest passed 3/3.

### Fresh-session check of the research instructions

A fresh 61 s DeepSeek session received the nested-bank question without a
diagnostic procedure. It tested the input memberships, substituted the
reference mask (with answer), and changed the screening length. Its first
experiment used the archived centroid TSV and uniform screening. A replay
using fresh covered samples and the actual barrier-aware `A_box` solver
confirmed the reference-mask peak of 0.340 at one chart strip width and
0.866 at one quarter. On chart-only input the shorter length raised bank IoU
from zero to 0.266 on the nested scene and to 0.522 on the slope, but produced
1155 false bank samples on the pit control. No setting was adopted.

### Bank follow-up: relief polarity and the background around a pit

At x = 600 m, the chart TIN depths at y = 380, 500 and 620 m were
12.376 / 9.500 / 12.376 m in `bank_in_channel` and
11.186 / 16.120 / 11.300 m in `pit_in_shelf`. The chart contains the
opposite signs of the two forms. Closed contours with shallower interior
soundings enclosed all 509 reference bank samples in the channel, plus
102 exterior samples. On the slope they enclosed 645 of 899 references,
plus 138 exterior samples. Keeping only short-length predictions inside
these contours removed false calls on the original negative controls.
The closed regions alone overfill the nested bank and miss part of the bank
on the slope. With contours generated at offset levels and original
soundings preserved, the shallow rings covered 509 of 509 nested and
458 of 899 slope bank samples.

All 1155 short-length false bank predictions on `pit_in_shelf` were
outside its closed 10 m contour. DeepSeek found that their median normalized
local shallowing score was 0.046 versus 1.775 on the correctly predicted
nested bank. Holding the exterior TIN samples, bank convexity and solver
fixed, flattening only the interior samples to the 10 m contour removed
all 1155 exterior predictions. This diagnostic changed the sampled feature
input and left the chart unchanged.

For a chart-only prototype, repeated this intervention in positively
identified deep closed rings (interior soundings at or deeper than the
ring, at least one strictly deeper). It affected the bank score only outside
such rings. Recomputing scene percentile scales reintroduced 1786 false
predictions in the offset-level pit. Holding the original scales fixed and
changing only the broad depth deviation term removed the false banks on the
original and offset-level pit (1155 and 3319 to zero) and reduced them from
3807 to 3 with 30% sounding removal. The two true-bank scenes had no supported
deep closed rings, so the intervention had no effect there. False banks on
the open slope control remain a separate mechanism. This is a synthetic
feature experiment, with no change to the classifier or the chart pipeline.

## 2026-12-16 — Bank fixture shape and open contours

The dense reference grid has one shallow crest on each bank scene. Grouping
equal-depth adjacent TIN vertices and comparing each group with its one-ring
neighbours found the same channel crest at (600, 500), 9.5 m. Two weaker
minima at (350, 500) and (850, 500) are inside the 14 m ring and outside the
reference bank. The slope TIN has one crest at (600, 480), 6.0354 m. The pit
and the wavy slope TINs have no interior shallow extrema.

We cut arcs of about 40 degrees in the enclosing contours of the two banks
and rebuilt the TIN from the resulting chart, with soundings and reference
labels fixed. Both open-contour charts retain one shallow extremum in the
reference bank. At the channel and slope crests, their closest deeper
contour intersects 319 and 320 of 360 rays within 150 m, respectively.
The observed false bank location on the pit shelf (480, 100) has zero such
rays within 150 m and 130 within 250 m. The two weaker channel minima can
each have over 300 rays on the same outer contour, so angular coverage on
one contour does not identify the principal crest by itself.

With identical short-length settings in `A_box`, the open charts changed
bank IoU from 0.266 to 0.195 in the channel and 0.522 to 0.434 on the slope.
A gate that requires a closed contour rejects both open banks in full.
These are challenge copies of the verified fixtures.

On the open slope negative control, rebuilding charts from the analytic
plane with sinusoidal relief amplitudes 0, 0.1375, 0.275 and 0.55 m yielded
0, 638, 2123 and 599 false bank samples, respectively. This reproduces the
false bank mechanism without a pit. The small ripples create a response in
the continuous bank score despite the absence of an interior shallow crest.

Across all eight original fixtures the TIN has nine interior shallow extrema
after merging equal-depth connected vertices. At 250 m, the two reference
crests each had at least two deeper connected contours intersecting 270 or
more of 360 rays. None of the other seven extrema met that measurement.
The same check recovered both reference crests after opening the contours.

As a counterexample to making two observed levels mandatory, we kept only
14 m on the nested chart and 10 m on the slope, with all soundings fixed.
The primary TIN crests survived at 9.5 m and 6.0354 m. The two weak nested
TIN extrema also survived at 13.7955 m. Relative to the only surrounding
contour, the channel crest had 4.5 m of local relief and those two extrema
had 0.2045 m each. Contour support and the depth difference are measurable
clues. This fixture-only diagnostic establishes no general cutoff.

### Experimental bank areas from crest and contour wrap

For every shallow TIN extremum, test each connected deeper isobath separately.
At a search radius of 250 m, accept a line that crosses at least 270 of 360
radial directions and encloses the crest when the endpoints are joined.
Take the union of these polygons. This is an exploratory mask. The chart
edges are unchanged, and reference labels are read only to score the result.

| Chart | Bank in channel IoU | Bank on slope IoU |
|---|---:|---:|
| Original | 0.833 | 0.622 |
| Open contours | 0.766 | 0.600 |
| One contour level | 0.833 | 0.622 |
| Thirty percent fewer soundings | 0.833 | 0.622 |
| Offset contour levels | 0.526 | 0.509 |

At 250 m the prototype emitted zero bank samples on all six original negative
scenes, their decimated copies and the offset-level pit. At 150 m the original
slope bank dropped to 0.289 and disappeared with just its 10 m contour.
At 350 m the two original scores stayed the same. Setting radius to twice
the chart mean contour spacing reproduced the original and open scores; using
one spacing repeated the truncated slope outlines. The revised extent is
still sensitive to which contour depths are present, especially at the
outer edge. These data come from synthetic scenes and variants of the same
terrain. No classifier default changed.
