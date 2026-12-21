# CRITIC_REPORT_rG — #237 session 237-3, critic round rG

Candidate: `axis_prototype.py`, sha256 `7d3f77252ee3fa44bc7f5e7eddf66508bb8b1a2bc2d938804499a4d9e58d3fc0` (verified).
Scratch: `/home/localadm/projects/leadline/tmp/landform-experiment/F26_critic`. All probes are new files
(`probe_critic.py`, `invar_critic.py`, `ablate_critic.sh`, `critic/proto_dbg.py`, outputs in `critic/`,
charts in `probes/`); `axis_prototype.py` unmodified.

## Headline reproduction (replay, `critic/axis_eval_c_*.json`)

| item | RESULTS.md claim | my replay | match |
|---|---|---|---|
| pooled tune cells/inter | 86,183 / 13,163 | 86,183 / 13,163 (sum n_pred_channel=86,183; int 13,163) | yes |
| pooled P / R / IoU | .1527/.2847/.1104 | P=0.1527 R=0.2847 (int/46,228) | yes |
| corrected P/R | .1504/.3643 | log: corr 12,965/35,590 = .3643 | yes |
| no-label DRGARE | 1,681/9,953 | 1,681 | yes (boundary, zero margin) |
| FAIRWY 1698 recall | 0.90 | 399/441 = 0.9048 | yes |
| axis9_real_1p6m / artifact1 | 0.92 / 0.00 | 0.92 / 0.00 (`critic/cases.out`) | yes |
| US5BALAD | 4 axes / 5,918 cells, per-axis margins as listed | identical (`critic/cases.out`) | yes |
| open controls (regenerated) | straight cov .99 IoU .92; rot30 1.00/.85; bend .95/.83; branch 1.00+.97/.80; wide .98/.89; basin/flat 0/0 | identical | yes |
| limits1–6 | as claimed (all targets) | identical incl. limits6 8 negatives 0/0, branch cov .99/.97 + .95/1.00 IoU .79/.80 | yes |
| nan_check | 0/987, 0/966, 0/68 | 0, 0, 0 | yes |
| tune runtime | 66.1 s isolated | 64.1 s sum, ≤300 s | yes |
| contract | 0 validation errors all 11 charts | 0 | yes |

## Inconsistency: provided `rG1_*` logs vs candidate on current data

Replay commands: `python3 axis_eval.py --classifier axis_prototype.py --mode controls --controls axis_controls_open`
(my outputs: `critic/axis_controls_open.out`, `critic/limit_controls.out`) vs `rG1_open.log`, `rG1_limits.log`.

- `rG1_open.log` shows `rot30_dx10` and `straight_dx10` with **0 axes / IoU 0.00** and `rG1_limits.log` shows
  `nan_strip_dx10` 0 axes; the current candidate on the current (regenerated) scenes emits 1 axis each
  (cov 1.00/0.99/0.99). `rG1_tune.log` and `rG1_cases.log` match the current candidate exactly.
- `rG1_open.log`'s surviving numbers (bend 2,973 cells, branch 3,253, wide 898; shallow_real 823/823-cells,
  IoU .66) equal the **pre-regeneration** rF-era values recorded in RESULTS.md line ~1013–1038 (bend 1/2,973
  IoU .84 etc.). Conclusion: `rG1_open/limits.log` were produced against the old closed-at-both-ends control
  geometry, where the candidate's new end-openness gates correctly emit 0. They are stale artifacts, not
  evidence against the candidate, and an auditor using them alone would wrongly fail targets 2–3.
  Not a candidate defect; an evidence-chain hygiene problem for the orchestrator.

## Gate semantics audit (post-rC gates vs `AXIS_RULE_237_rF.md`)

Read sites: `_axis_end_closed` (418–462), planform/lens (877–922, 1234–1266), closed-depression aspect
(1275–1288), pit-chain continuity (1141–1187).

### F1 (major) — closed-depression rejection is contingent on enclosing isobaths; isobath-less flat pits are emitted

The lens and aspect gates fire only under `br_any and br_all_closed` (every bracketing isobath loop closed).
On a chart whose contour interval exceeds pit relief (no loop encloses the pit), all closed-depression gates
are skipped even though the TIN end probe judges both ends wall-closed. Probes (write grid + chart, call
`detect` directly; scripts in `probe_critic.py` / inline; charts in `probes/`):

- `A_openpit_noisobath`: 500x126 m flat rectangular pit (floor 10, bank 6, aspect ~3.5), floor soundings,
  two straight open level-8 contours across the scene, no enclosure → **1 axis, 420 m, 595 cells**.
- `A8_rectpit_noiso`: 1200x150 m flat pit, aspect ~8 (inside class N2 range 1–10) → **2 axes, 1,980 cells**
  (the same pit emitted twice at ~1,102 m each).
- `A26_caps_noiso`: 400x150 m pit → **2 axes, 486 cells**.
- `A_fewsnd`: same big pit with only 2 floor soundings → still 1 axis / 565 cells.
- Controls for mechanism: `A2_openpit_isobath` (same pit + one enclosing 8 m loop) → 0/0;
  `A_nosnd` (no floor soundings) → 0/0 (sections `insufficient`); smooth domed elongated depression,
  no isobaths (`N3_noiso`) → 0/0 (longitudinal hump gate catches dome).

So class N2 ("closed flat-bottom pit, aspect 1–10, with or without floor soundings") is rejected only when
the chart happens to draw a closed loop around the pit; a flat pit defined by soundings alone, or by TIN
walls alone, is emitted as one or two channels. This is the "property that happens to hold on a control"
pattern target 6 (rC) prohibits: the open negatives (o5/o6) all have enclosing contours
(`limit_controls5/o5_rect_pit_a9_dx10.chart` has 6/7/8 m loops). The ablations confirm the dependency: with
the aspect or end-wall gate disabled, all eight contour-enclosed open negatives emit an axis; disabling
compact, lens, flat-saddle, hump or plateau flips nothing — the closed-depression rejection lives entirely
in `br_all_closed ∧ both-ends-wall-closed ∧ aspect≤14`. `limit_controls6` (the rG negative battery)
adds coarse-grid big pits and rim-35/40 chains, all with contours. The end-openness machinery
(`_axis_end_closed` correctly reports wall-closed for these pits) is never consulted because the gate
conjunction demands closed brackets. Note: the executor documents the opposite failure mode (false deletion)
as the reason for requiring brackets; the deletion risk is mitigated independently by the centre-rise
condition (see F3 — my equal-water probes are kept).

### F2 — dead constant / doc mismatch

`REQUIRE_SOUNDING = True` ("sounding-chain gate", line 80) is never read anywhere in the module
(`grep -n REQUIRE_SOUNDING axis_prototype.py` → line 80 only). RESULTS rC-era method sections describe a
sounding-chain gate; the actual per-section constraint is `con = ncen>0 or lev is not None`. No behavioral
impact, but the record overstates what the code enforces.

### F3 — end-openness semantics: verified good on equal/deeper water, NaN band, boundary

Synthetic probes (all EMITTED, i.e., no false deletion):
- equal-depth pools at both ends, channel fully inside the scene, enclosing closed stadium isobath
  (`C1_equalpool_closed`, floor 10.5, bank 8, pools r=230, closed 10 m loop) → 1 axis, 3,088 cells, kept.
  The rG v2 centre-rise condition works: closure needs `cz <= bank_ref + T` at the first lost-margin probe
  and a supported end has `margin > T`, so equal-floor openings stay open.
- deeper pool at one end (`C2_deeperpool_closed`, 12 m) → kept.
- open background contours only (`C3_equalpool_openbg`) → kept.
- NaN band at an open end: probe returns open on `margin is None` (lines 452–458); reproduced by
  `o2_nanoblique_dx12` (2 axes cov 1.00 IoU .78, 0 cells on NaN) and all 12 limits4 NaN scenes (min cov 0.94
  in my replay).
- branch arms closing inside the scene: `o6_branch_arm_inside*` keep both truth axes (my replay:
  cov .99/.97 and .95/1.00, IoU .79/.80) ✓.
- coarse grid: `straight_dx20_wide` kept (IoU .89); limits4 dx 17 scenes kept ✓.

Caveat: the boundary test `<= 1.5*dx` and probe steps `0.25w` mean a channel whose last *supported* section
sits just before a wide shoal that rises to bank level within 4w is "wall-closed" at that end; it survives
only if the other end is open. I could not construct a class-valid channel that both ends wall-close AND
has closed brackets (equal/deeper openings stay open), so no false-deletion counterexample for F3 — but
`o7_ch_into_basin*` (near-class positives, not in the rG target list) show degraded margins in my replay:
`o7_ch_into_basin_dx14` IoU 0.46, `o7_ch_into_basin2_dx16` IoU 0.53, `o7_ch_into_basin3_dx12` coverage
0.76 with mean centre distance 57.6 m. Retention holds, but if the closed battery's P1/P2 variants include
basin-terminating channels (class-valid: open into deeper or equal water), recall will be marginal.

### F4 — pit-chain continuity (GAP_SIG_FRAC): 30 %-relief rims without isobaths are rejected on my probes, but via hump/chain incidentally

Probes `B4_rim30_n4/n5` (4–5 flat pits, rims 30 % of relief above floor, only open background contours):
0 axes; reject reasons include `chain` (continuity) and `hump`. The 3-pit variant was caught by `hump`/
`plateau`/`short`, not by the chain semantics — the rejection is geometry-fragile (my 3-pit case fails to
form a chain-spanning supported path). RESULTS' own limitation note (closed rims below bank, no compact/
lens loops) is honest. I did not find a positive counterexample (emission) for the chain class on isobath-
less grids; F1 remains the representation-contingent hole. Ablation adds: the open-chain negatives
`o6_pitchain3_rim35`, `o6_pitchain3_wide`, `o6_pitchain5_rim40` flip to 1 axis when the **aspect** gate or
the **end-wall** probe is disabled, i.e. their rejection is carried by the closed-depression conjunction,
not by chain continuity; and disabling `GAP_SIG_FRAC` entirely flips no scene (F7).

### F5 — global scale factor in the significance floor

`tol_z = 0.02 * z_rng` with `z_rng = p95(z)-p5(z)` over the whole scene enters T everywhere
(supported/weak, wall test, continuity). It is not an absolute-depth gate (comparisons are relative
margins) so the hard constraint's letter is respected, but on a chart with a wide depth range a real
2 m-relief channel must exceed `0.02*z_rng` to be `supported`. Measured (`tolz005` ablation): no open-control
verdict changes, but pooled tune moves to cells 79,757 (−7.5 %), recall **0.2765 — below the stated 0.28
regression bar**, precision 0.1603, no-label DRGARE 1,633; FAIRWY 1698 stays 0.90. So the coefficient is a
live acceptance knob on real charts. RESULTS states `z_rng` is "local TIN depth scale only, never an
acceptance gate" and lists the bank-rise T as "physical / not tunable"; that understates its role — T gates
acceptance at every section and the target-10 table has no sensitivity row for `Z_MARGIN_FRAC`.

## Leakage scan (clean)

- Imports: heapq/math/collections/numpy only (AST scan). No file access except `scene['chart']`
  (`_load_sources` stops parsing at the first non-META/CONTOUR/SOUNDING keyword).
- No DRGARE/FAIRWY/DEPARE/WALL/LAND/mask reads; no scene/chart/rcid literals; no per-chart overrides
  (grep over all names used in manifests: none).
- Harness: `axis_eval.py` drops `d_wall`/`d_land` before calling `detect` (line 465) and truth masks are
  only read in scoring paths.

## Circular evidence / invariance (`invar_critic.py`, 59 scenes incl. `limit_controls7`)

- Base: 56 claimed-set scenes reproduce the record's base exactly: 48,688 cells / 38 axes.
- My replay of target 10: all 8 constants (`COMPACT_RATIO, LENS_END_FRAC, LENS_SHAPE_MIN,
  CLOSED_PIT_ASPECT_MAX, CLOSED_END_REACH_W, CLOSED_END_STEP_W, GAP_SIG_FRAC, HUMP_FRAC`) at ±10%, plus
  aspect/lens/compact at ±25%, give **bit-identical outputs on every scene** (full cells+points+widths hash).
  The claim is true, and holds under a strictly stronger perturbation than required. No open-control result
  is decided within 10 % of any threshold, confirmed independently.
- Reported margins (target 10 table, e.g. `o5_rect_pit_a9` aspect 8.53 vs 14, lens 0.603 vs 0.75) are
  directionally consistent with the invariance outcome (no scene flips at ±10 %/±25 %).

## Ablations (`ablate_critic.sh` + `summ_abl.py`, 59 control scenes + 11 tune charts each)

One gate disabled at a time (constant set so its predicate can never fire), all seven open sets + full tune:

| ablation | control-scene verdict flips | pooled tune (cells/int/noDr/1698) |
|---|---|---|
| aspect (`CLOSED_PIT_ASPECT_MAX=0`) | **8**: o5_rect_pit_a5/a9, o5_capsule_a7, o6_bigpit_rect/capsule, o6_pitchain3_rim35, o6_pitchain3_wide, o6_pitchain5_rim40 each emit 1 axis | unchanged 86,183/13,163/1,681/0.90 |
| end-wall (`CLOSED_END_REACH_W=0`) | **13**: all 8 limit6 negatives + 3 o5 pits + o3_closed_smooth_a6 + o3_flat_long_snd emit axes | unchanged |
| compact (`COMPACT_RATIO=0`) | 0 | unchanged |
| lens (`LENS_SHAPE_MIN=0`) | 0 | unchanged |
| flat-saddle (`GAP_SIG_FRAC=0`) | 0 | unchanged |
| hump (`HUMP_FRAC→∞`) | 0 | unchanged |
| plateau (`PLATEAU_FRAC≥10`) | 0 | unchanged |
| T-floor (`Z_MARGIN_FRAC 0.02→0.05`) | 0 control flips | cells 86,183→**79,757**, R 0.2847→**0.2765** (below the 0.28 bar), P 0.1527→0.1603, noDr 1,633, 1698 0.90 |

Conclusions (target 5, overfitting):

- **F6** — the entire post-rC gate stack (compact, lens, end-openness, aspect, pit-chain disjuncts) is
  **inert on all 11 real tune charts**: disabling any of them leaves every pooled metric and the FAIRWY 1698
  recall bit-identical. Their only measured effect is holding the synthetic negative batteries at 0/0, and
  the only load-bearing members there are the end-wall test and the aspect gate (`aspect` + `endwall` carry
  13 and 8 deciding scenes; `lens`, `compact`, `flatsaddle`, `hump`, `plateau` are fully redundant on the
  open sets — each scene they are credited with is rejected by the aspect/end-wall conjunction too).
- **F7** — the `GAP_SIG_FRAC=1.0` flat-saddle disjunct (rG v2 item 3, "both margin and |relief| ≤ T") has
  **no deciding open scene**: setting it to 0 changes nothing anywhere, yet the RESULTS margin table lists
  `o5_pitpair_narrow_a_dx10` as "(deciding)" for it. My ablation shows that scene stays 0/0 without the
  disjunct (carried by another gate). Target 13's "shown on at least two different open scenes" is therefore
  not met for this element (it is met for aspect/end-wall via the 8/13-scene flips).
- **F5 measured** — `Z_MARGIN_FRAC=0.05` (2.5×, still plausible for a wide-range chart) pushes pooled recall
  below the stated regression bar, so `0.02·z_rng` is an acceptance knob, contrary to the RESULTS wording
  "never an acceptance gate". It is not an absolute-depth gate (constraint respected: all comparisons are
  relative margins), but its global-distribution input does gate acceptance on real charts, and no margin
  for it is reported in the target-10 table (the table covers it only under the "T physical / not tunable"
  row for the bank-rise test).

## Verdict

**ACCEPT_PARTIAL.** All written targets 1–14 reproduce on the current data, the contract is clean, the
invariance evidence survives a stronger test than claimed, and no leakage was found. Acceptance is partial
because (a) the class-N2 rejection is representation-contingent — my isobath-less flat pits (aspect 3–8,
within the class's stated 1–10 range) are emitted as one or two axes while the whole open negative battery
hides this behind enclosing isobaths (F1); (b) the rG-round gate stack has zero measurable effect on real
charts and its two novel elements are redundant or undeciding on the open sets (F6, F7); (c) record defects:
stale `rG1_open/limits.log` labeled as "for this candidate" (they are pre-regeneration), the dead
`REQUIRE_SOUNDING`, the disproved "deciding" claim for the flat-saddle disjunct, and the understated role of
the global `0.02·z_rng` floor (F2, F5).

Ordered required actions for the next round:
1. Class-N2/N3 rejection must not depend on the contour interval: either reject TIN-wall-closed flat-floored
   elongated depressions without closed brackets when no evidence keeps them open (probe with o3/o7-style
   positives as guards), or state the representation dependency as an explicit written limitation with the
   A/A8 counterexamples.
2. Remove the "(deciding)" claim for `GAP_SIG_FRAC` or demonstrate a scene it decides (none in the seven
   open sets).
3. Delete or wire `REQUIRE_SOUNDING`; reword the z_rng claim in the method section; add a Z_MARGIN_FRAC
   sensitivity row to the margin table.
4. Regenerate the orchestrator rG1 open/limits logs against the regenerated sets so candidate evidence and
   scorer evidence agree.

Known limits of this audit: closed battery verdicts were not visible; probes are linear-ramp synthetic
terrains, not true TIN samples of scattered soundings; o7 (three scenes) is not an official target set and
was used only as a margin indicator.

Replay commands (from the scratch dir):
`python3 axis_eval.py --classifier axis_prototype.py --mode tune --out critic` ;
`python3 axis_eval.py --mode controls --controls <set> --out critic` for the seven sets + `limit_controls7` ;
`python3 case_eval.py` ; `python3 nan_check.py --controls limit_controls2` ;
`python3 invar_critic.py` ; `bash ablate_critic.sh && python3 summ_abl.py` ; probes: `python3 probe_critic.py`
plus the inline probe blocks recorded in this report (charts under `probes/`, reject-reason tooling in
`critic/proto_dbg.py`).
