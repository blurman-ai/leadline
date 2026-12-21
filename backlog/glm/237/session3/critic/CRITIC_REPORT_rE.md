# CRITIC_REPORT_rE — independent review of `axis_prototype.py` (sha256 9e4f2dc3…), ticket #237 session 237-3

Critic: independent (did not see executor reasoning). Date 2026-12-21. All measurements replayed
in this scratch; probes in `critic_probes/`, runs in `critic_runs/`.
Replay commands: `python3 axis_eval.py --classifier axis_prototype.py --mode tune` /
`--mode controls --controls {axis_controls_open,limit_controls,limit_controls2,limit_controls3,limit_controls4}`,
`python3 case_eval.py`, `python3 nan_check.py --controls limit_controls2`,
`python3 critic_probe_gen.py axis_prototype.py axis_v_lens_off.py axis_v_chain_off.py`,
`python3 critic_lens_census.py`.

## Verdict

**ACCEPT_PARTIAL.**

The rE record's numbers are honest: every headline measurement I could replay reproduces
exactly (tune pooled/corrected/no-label, all five open control sets, named cases, NaN checks,
the ±10% threshold invariance, and the lens_off ablation values). No forbidden input or label
use found. But the contour-loop planform gate added in rE is semantically one-sided — it rejects
only *lens/spindle-shaped* enclosed hollows — and my synthetic probes show parallel-sided closed
depressions (rectangular/capsule dredged-style pits, no outlet) are still emitted as channel axes,
and rE's refined continuity rule (`margin<=0`) introduces a **new** false channel (regression vs
rC/rD) on a pit chain whose TIN saddle stays 0.3 m below bank level. The class boundary the rD
closed battery FAILED ("elongated closed depression") is therefore not fully closed — only its
rounded-ellipse variant is. This matters for the hidden battery N2/N3 classes if any variant is
flat-sided, and it contradicts target 6's "fix must follow from the class meaning" for these shapes.

## Findings

### F1 — Reproduced headline numbers (no discrepancies)
- `critic_runs/tune.log`: POOLED nCh=85,848, inter=13,163, P=0.1533 R=0.2847 IoU=0.1107;
  CORRECTED 35,590/12,965, P=0.1510 R=0.3643 IoU=0.1195; **no-label DRGARE 1,681/9,953**
  (target 4 boundary met); AU439145 2281 recall 0.245 (3,855/15,497) — matches RESULTS and
  orchestrator `rE2_tune.log` line-for-line (per-chart comparison script: zero diffs).
- Open/limits 1–4 (`critic_runs/base_*.log`): every scene matches the RESULTS table
  (e.g. `o4_enclosed_low_gap_dx17` 2 axes/693 cells/IoU 0.66 — the rE continuity fix value;
  `shallow_real_dx10` 823 cells IoU 0.66; all `o3_closed_*`/`o3_flat_long` 0 axes/0 cells;
  basin/flat 0). Contract clean; NaN logs pending at report time but `rE2_*` logs show 0.
- `case_eval` (`critic_runs/mycases.log`): FAIRWY 1698 recall **0.90**, `ru5ntl01_axis9_real_1p6m`
  coverage **0.92**, `ru5ntl01_axis1_artifact` **0.00**, axis18 coverage 0.91, 1697 recall 0.42 —
  met as claimed. NaN checks (`mynan1/mynan2.log`): 0 cells on NaN of 987 (limits1) and
  0/655, 0/966 (limits2) — as claimed.
  US5BALAD per-axis margins as claimed (axis0 5.25 … axis11 −0.03).

### F2 — Leakage / forbidden inputs: clean, one caveat
- `detect` reads only `feat['z_p1']`, `scene['dx'|'x0'|'y0'|'chart']` (grep over file: no other
  feat/scene access, no `scene['name']` use, no chart/scene/rcid literals, no per-chart branch).
- `_load_sources` (axis_prototype.py:644–683) stops at the first record type other than
  META/CONTOUR/SOUNDING — DEPARE/WALL/LAND cannot reach the classifier even if present.
- No global chart-depth **quantile acceptance gate on absolute depth**: the only chart-wide
  statistic is `z_rng = p95(z)−p5(z)` of the TIN grid (line 166), used to (a) normalize the ridge
  response and (b) form `tol_z = 0.02·z_rng` inside the significance threshold
  `T = max(tol_z, 0.5 + 0.01·cz)` (line 951). Caveat: `T` gates supported vs weak, and weak
  sections emit no cells, so a chart-wide distribution statistic does enter the acceptance chain —
  as a *relative margin* floor, not an absolute-depth gate. Pre-rC, not in scope of this round's
  changes, and dominated by the CATZOC term on the test charts; but the RESULTS claim
  "`z_rng` … never an acceptance gate" (l. 695–696) is imprecise — it is a component of the
  supported/weak threshold.
- `REQUIRE_SOUNDING = True` (line 79) is dead (no other reference) — consistent with the record.

### F3 — Planform (lens) gate is one-sided: parallel-sided closed depressions are emitted (false channels)
Probes: `critic_probe_gen.py`, sanitized charts written per scene, `detect` called directly
(dx=10, 161×161 grid, bank 5 m, floor 14–16 m, floor soundings along axis, closed isobaths at
4 levels).
- **P1_rect_pit** — closed rectangular flat-bottom pit, 160×30 m core, no outlet. All bracket
  loops closed, `lens_ratio = 1.000`, p2a 23–128. Result: **1 axis emitted, 54 cells, 247 m long,
  19 supported sections, median width 36.6 m**, running along the pit axis
  (ends (922,784)→(678,786)). The gate rejects only ratios <0.75; a non-tapering loop is
  invisible to it, and the inner elongated loops evade the compact gate.
- **P6_capsule_pit** — closed *capsule* pit (parallel sides, semicircular ends, 160×20 core):
  **1 axis, 46 cells, 203 m**, all loops lens 1.0. Geometrically these are the same planform the
  rE rationale assigns to channels ("stadium/capsule-shaped … keep nearly full width"), so the
  gate's stated class reason is contradicted: capsule is not sufficient evidence of a channel.
- Note: rC and rD1 versions emit the same false axes (`prior_rC_rD1` run) — the hole is
  pre-existing, not introduced by rE; but rE's gate was introduced *specifically* to close the
  "elongated closed depression" class and only closes its lens-shaped member. Any hidden N2/N3
  variant with flat or capsule walls passes.
- `wall_gap_dx10` (open, truth: reject) already shows this: its four closed loops all have
  lens 1.0 (`critic_lens_census.py`) and it is kept at 0 axes only by earlier gates.

### F4 — Continuity refinement (`margin<=0`) is a new false-positive regression vs rC/rD
- **P5_rect_pitchain_weak_saddle** — two separate closed rectangular pits (160×30 each, own
  contour loops) with a bank-level isthmus between them whose TIN centre is 5.3 m (bank 5.0 m):
  every gap section has margin +0.3 > 0 → "not a bank return" → **one false 448 m axis, 104
  cells, 35 supported sections spanning both pits** (axis_prototype). rC and rD1 both emit
  **0 axes** on the same scene (their weaker condition counted the weak saddle) — this is a
  behavior regression introduced by the rE change.
- **P5b_rect_pitchain_bank_saddle** — identical scene, saddle 5.00 m (margin 0.0): rejected
  (0 axes). The class decision flips on a 0.3 m TIN difference — inside the CATZOC A1 floor
  (0.5 m) the rule itself uses for significance elsewhere. "A weak positive-centre section is a
  continuous trough inside one channel" (RESULTS l. 734–736) is an unjustified inference:
  a saddle that never rises above the bank *is* how a TIN renders a nearly-filled strait.
- Mitigating check: the rE fix is real for its target — `o4_enclosed_low_gap_dx17` reproduces
  exactly (base: 2 axes/693 cells/cov 1.00/IoU 0.66; rD1 emitted-width behavior in
  `prior_rC_rD1` was 1 axis/273 cells). The gate trades that single-scene fix for the P5 hole.

### F5 — Tapering / stubby enclosed **real** channels are deleted by planform-family gates
- **P2_spindle_channel** — enclosed lens-shaped waterway 180×22 m with soundings along its axis
  every 10 m and closed brackets (loop lens 0.41–0.54, p2a 42–58 non-compact). Final: 0 axes
  (hump gate fires first; with hump disabled, `G_planform` fires — verified via `axis_dbg2`).
  rC/rD1 also 0. The question asks to keep channels "determined by real chart depths and
  isobaths"; here soundings + isobaths fully determine the axis and only planform says
  depression — the rule's own class claim ("every loop tapers broadly ⇒ depression") cannot
  separate a tapering enclosed waterway from a depression, yet the gate deletes it.
- **P3_stub_capsule** — enclosed turning-basin shape ~100×56 m (aspect 1.8, full support):
  0 axes via the compact gate (all loops p2a 13.5–14.7 < 28; `G_compact` prints in `axis_dbg`).
  The RESULTS admit <1.6 aspect as a limit; measurement shows the compact gate actually bites up
  to aspect ≈2.2 for well-supported basins (ellipse aspect r is compact for r < ~6.7 under
  P²/A<28). Real round docks/basins closed in-scene are in this dead zone.
- No over-deletion found for supported channels with mid shoals: **P4/P4b** (capsule channel
  with 6 m shoal patch; open trench with shoal) both keep their axis in rE (1 axis each).

### F6 — Target 10 margins and invariance: ±10% true; ±25% breaks (negative side)
- Independent ±10% sweep (`critic_runs/v_lens_m10/p10`, `v_end_m10/p10`, `v_hump_m10/p10` on all
  five open sets): outputs identical to base on every completed scene (scan in
  `critic_runs` diff harness). Claimed ±10% invariance reproduces.
- `lens_off` ablation reproduces RESULTS exactly: `o3_closed_smooth_a6_dx10` → 1/602,
  `o3_flat_long_snd_dx12` → 1/851, no change on limits1/2/4; confirms the gate's only observed
  open function is the lens negatives and that `LENS_SHAPE_MIN` can be lowered no more than
  17.2% before they leak: **at −25% (0.5625) the open battery breaks** —
  `v_lens_m25_limit_controls3`: a6 1/602 and flat_long 1/851 emitted. (Matches the claimed
  −17.2% margin; target 10 is met on its stated ±10% terms, not at ±25%.)
- +25% (0.9375): **all five open sets identical to base** (`v_lens_p25_*`) — positives survive
  because the statistic is the max bracket-loop ratio (lowest accepted statistic 0.9436 is only
  0.6% above 0.9375: the true upper bound of the usable window is +25.8%, so +25% clears it by
  a hair, not by design).
- Lens census (`critic_lens_census.py`): non-channel loop ratios span 0.200–0.621 (max =
  pit_chain 0.6213 — claimed negative closest reproduces); channel-class loops include values
  far below threshold inside accepted scenes (straight_dx10 has a 0.539 loop, o4_rough scenes
  0.135–0.73). Acceptance of those channels relies on **one** non-lens bracket loop existing
  per axis ("all loops lens" logic), so the separation is structural (rejection requires all
  loops lens), not a clean margin per loop. The ±10% invariance holds because of that logic,
  not because positive scenes sit high.
- HUMP_FRAC ±10% identical on all open sets reproduced; ±25% (`v_hump_m25/p25`, `v_end_m25/p25`,
  all 5 sets): identical too — note HUMP_FRAC is shared between the basin hump gate and the
  pit-chain continuity gate, so an invariance sweep on it cannot separate the two gates' margins;
  and `chain_off` shows the continuity gate has no open-scene rejection evidence at all (F7).

### F7 — Overfitting assessment
- Thresholds added in rE are two dimensionless shape numbers (0.10, 0.75) plus the continuity
  condition change. 0.75 sits mid-gap (0.62–0.94) measured on the **five open sets**, but F3
  shows the gap does not extend to the whole negative class (parallel-sided pits: ratio 1.0).
- Ablation sensitivity on the 11-chart tune (my runs):
  - `chain_off` (continuity rejection disabled): POOLED identical (85,848 / 13,163 / P .1533
    R .2847; per-chart diffs none) — the rE continuity refinement has **zero effect on real
    charts and zero effect on every open control except keeping** `o4_enclosed_low_gap_dx17`
    (the scene it was tuned on). Its only other measured behavior is the P5 regression (F4).
  - `lens_off` (planform gate threshold −∞): POOLED cells 85,848 → 86,183, entirely
    au439145 +335 cells (21,285 → 21,620), int/P/R/no-label DRGARE unchanged — the new gate does
    suppress some false cells on real charts (direction is right), and its tune cost/benefit
    on the bars is small.
  - rD1-vs-rE tune delta verified (`v_rD1_tune.log`): rD1 POOLED 85,632 / int 13,163 /
    no-label 1,681, jp44monc 13,083 cells / 11 axes → rE 13,299 / 12: the record's "only tune
    delta vs rD is +216 cells on jp44monc" reproduces exactly.
- P5/P5b (F4) is the clearest tuning artifact: the continuity condition was moved to exactly the
  configuration where the single failing o4 scene flips to pass, and a 0.3 m away change flips a
  rejected class back to emitted.

## Limits of this review
- Probes are critic-built synthetic scenes (smooth analytic TIN grids, hand-written charts);
  real charts have noisier loops and open contours, so emission counts on P1/P6-type features
  may vary, but the gate logic (reject iff every bracket loop is lens<0.75 and closed) is a code
  property, confirmed also by the `wall_gap`/lens-census observation.
- The closed battery (P1–P4/N1–N4 hidden variants) is not visible here; F3/F4 predict failure
  modes for hidden variants of N2/N3/N4, and F5 for positive enclosed-taper classes.
- All ±10%/±25% variant logs, both tune ablations and the rD1-vs-rE tune comparison completed
  (scan harness over `critic_runs/v_*.log`); results as tabulated above.

## Commands to reproduce each finding
- F3: `python3 critic_probe_gen.py axis_prototype.py prior_rC_rD1/axis_prototype_rC.py` →
  P1_rect_pit / P6_capsule_pit lines (axes=1 for all versions).
- F4: same command → P5 (axes=1 final, 0 in rC/rD1), P5b (axes=0).
- F5: same command → P2, P3 (axes=0 everywhere); gate attribution via
  `python3 critic_probe_gen.py axis_dbg.py` / `axis_dbg2.py` (G_hump / G_planform / G_compact).
- F6: `bash critic_runs/variants.sh` then diff `critic_runs/base_*.log` vs
  `critic_runs/v_<tag>_*.log` (harness inline in this session);
  `python3 critic_lens_census.py` for loop ratios.
- F1: `python3 axis_eval.py --classifier axis_prototype.py --mode tune` and
  `--mode controls --controls <set>`; `python3 case_eval.py`; `python3 nan_check.py
  --controls limit_controls{,2}`.
