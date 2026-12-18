# 139 — Bridge triangles at the channel entrance: densify the TIN where faces span the dredged cut

> **Closed 2026-12-18 as merged into #228: its surviving thesis (insert bed nodes between the chart data) is a placement law; L0/L1 measurements below stay as evidence.**

- Complexity: hard — re-estimated 2026-12-08 (#168): chart-only dredged-channel footprint/width recognition plus re-run of the L1 oracle rows; #140/#142/#143 gates are now answered, but production fusion/L2 rewiring is not built.

**Status:** new (requeued 2026-12-09; L0/L1 done, #140 blocker answered, L2 = recognize the axis) ·
**Start Date:** 2026-07-18 · **Author decision:** 2026-07-17 ("беру bridge-треугольники (данные указывают
туда)" — chosen over the ct curvature-gate after #131's ceiling analysis) · **Owner:** Opus
(research; spec + acceptance Fable per docs/RESEARCH_LOOP.md) · **Blocked by:** nothing ·
**Population:** v2 flat+channel scoreboard categories (7589 of 160801 stride-1 nodes).

> **READ §7a/§7b FIRST (measured 2026-07-18).** §1's "bridge faces" and "at the entrance" were both
> falsified by this task's own L0 instrument: `faceEscapesStrip` owns 0.00% of the flat/channel error,
> and the entrance owns 9.4% of it. §1 and §2 below are kept VERBATIM as the original hypothesis — the
> record of what was believed before it was counted. The surviving thesis (insert bed nodes, N→N+1,
> chart-derived z) and the §5 DoD are unchanged. The title is now a misnomer; the ID is not renamed
> because #131/#136 and JOURNEY reference it.

## 1. Context and goal (all numbers measured 2026-07-17/18, invocations given)

#131's scoreboard (v2 stride 1) localized the LARGEST remaining error to two categories no
depth estimator touches: **flat 1.313 m / channel 0.982 m mean|err| — together 14.7% of total
field error on 4.7% of nodes** — while a PERFECT category-gated ct moves the whole field only
−1.25%. The error is not in any z-rule; it is in the TIN topology at the **channel entrance**.

Mechanism, seen with the profile eye (`case1_profile v2 70 540 670 4` across the cut and
`case1_profile v2 605 20 200 6 --axis y` along the axis):

- The dredged bed (truth = projectDepth 12.0, horizontal) meets the coast at y≈70. The chart
  DOES carry the entrance: the 2/5/10 m isobaths crowd into y∈[68,70] at the mouth and deflect
  around the cut — the information is on the chart.
- But the TIN's nodes there are all RIM nodes (10 m and shallower) plus backshore land nodes
  (one face corner at −7.0 m, x=650): coarse generalized contours put nodes every ~30 m
  along-contour, and the cut is ~80 m wide → faces **bridge** rim→rim and rim→shore.
  On the axis cut, the first bed-depth node its faces meet is the sounding at y=120
  (`V 120.0 12.000`) — population: faces crossed by the x=605 cut; whether an off-axis bed
  node exists anywhere in y∈[70,120] is exactly what L0's enumeration must establish.
- Result: west of the rim naive reads a flat **10.000 vs truth 12.000** (route 'f'); over the
  mouth naive reads **4.81 vs truth 12.0** at x=604 — the field-worst **−7.28 @(605,70)**
  (== `worst_cell v2 5 5` cell(3,0)). Along the axis naive is 5.79→11.1 over y∈[74,110].
- ALL estimators ≥ naive here (scoreboard: flat ct 1.293, best, −1.5%): a z-rule evaluated on a
  face whose corners know nothing of the bed cannot recover the bed. `faceEscapesStrip`
  (#123) already *defends* here (bridge → fall back to naive); this task is the *offensive*
  move: give the TIN bed nodes so there is nothing to bridge.

This is the product thesis itself (BRIEF: densify isobaths BETWEEN charted contours so the TIN
reads channels) — N→N+1 insertion, z chosen from chart evidence, originals untouched.

## 2. Glossary

- **bridge face** — a triangle whose corners violate the between-[l1,l2] one-strip premise
  (`faceEscapesStrip`, [src/validate/point_probe.cpp](../../src/validate/point_probe.cpp));
  route char 'x' in `case1_profile`. At the entrance: corners on the 2/5/10 rims + land.
- **entrance strip** — v2 region where the dredged bed exists but no TIN node samples it:
  axis(y)±bedHalfWidth for y∈[coastY≈70, first bed node y≈120]. Analytic axis =
  `verifChannelAxisX(p, y)`, bed = axis±40, projectDepth 12 (`src/seabed_verif.h`).
- **insertProbe** — lab one-point insertion + local re-read
  ([src/validate/point_probe.h](../../src/validate/point_probe.h):170, #122); the canonical
  N→N+1 product move, already deterministic.
- **CAT axis / skeleton** — Voronoi/chordal medial axis of the bounding contours
  (`contourSkeleton`, [src/geomorph/skeleton.h](../../src/geomorph/skeleton.h), #083 part A,
  Thibault–Gold 2000 — cited in ALGO_WIKI); #120 = its pocket-boundary upgrade (open).
- **scoreboard** — `geo_scoreboard v2 1` per-category table (#131, completed).

## 3. What an inserted bed point may KNOW (chart-only; clean-room)

Truth is held out. The chart evidence available to choose (x,y) and z:

1. **Placement (x,y):** the medial axis of the two rim contours = #083's cited skeleton (works
   from contour shape alone), restricted to the entrance pocket (#120's subject). A cheap v2
   lab stand-in: the rim-pair midline. The spec does NOT fix which — rung L2 measures both.
2. **Depth z:** the deepest bracketing rung says only "≥10" between the 10 m rims. The bed
   LEVEL comes from the axis soundings deeper in the channel (12,12,… — chart features),
   extended along the recovered axis into the entrance. Public grounding: skeleton depth
   assignment between bounding contours (Thibault–Gold 2000, ALGO_WIKI "Thalweg by contour
   skeleton"), + dredged-area maintained-depth semantics (S-57 DRVAL1/DRVAL2 — the *kind* of
   knowledge a dredged channel carries; our fixture encodes it as equal axis soundings), +
   author canon: thalweg is BUILT on the flat, endpoint-anchored to the nearest
   isobath/sounding ([[thalweg-on-flat-no-crossing]]).
3. **Bracket legality:** between two SAME-level rims (10|10) the strip is a case-2 pocket —
   chart constraint is one-sided (≥10), so z=12 from sounding evidence is chart-consistent.
   The scoreboard's bracketViol column must stay 0 — that IS the promер for this claim.
4. Inserted z is a free DOF over the pinned originals ([[inserted-points-on-elastic]], #136):
   if a later relaxation moves it, that is legal by design. This task picks the INITIAL z from
   the evidence above; #136 owns the relaxation question — do not merge them.

## 4. Ladder (RESEARCH_LOOP; each rung gates the next)

- **L0 characterize (instrument, keepable):** `tools/bridge_audit.cpp` — enumerate bridge
  faces (`faceEscapesStrip` over all faces) + per-face: corner depths, span, whether any
  corner is a bed node, truth mean|err| owned (v2 only). Prints counts per scoreboard
  category. Numbers only (canon #100). *Промер:* its entrance-region error total re-derives
  the scoreboard's flat+channel share (≈14.7%) — two eyes, one number.
- **L1 lab intervention (v2):** batch-insert K bed points along the recovered axis through
  the entrance strip (strictly inside faces; K from along-axis node spacing ≈ contour node
  spacing ~30 m → expect K≈2–5), z per §3.2; rebuild the aniso field once after the batch
  (deterministic); re-run `geo_scoreboard v2 1` + both profile cuts on the modified scene.
- **L2 placement A/B:** rim-midline vs `contourSkeleton` axis — compare L1 metrics; verdict
  names both numbers.
- **L3 completeness:** `worst_cell v2 5 5` (field worst must move off (605,70)) and
  `case1_field v2 2` (flat bucket n=348 naive 1.4302 → re-measure; no other bucket regresses).
- **L4 real chart:** run bridge_audit on `data/enc/US409860` (has dredged channels, #133 reads
  it 1:1) — does the phenomenon EXIST there (bridge-face count along channel features)? No
  truth → counts only; decides whether production integration is worth a task.

## 5. DoD (quantifiers intact) and kill criteria

- **DoD:** on v2 stride 1 after insertion: flat AND channel mean|err| each **< 0.5 m** (from
  1.313/0.982); **every** other category row Δmean|err| ≤ +0.02; bracketViol == 0 in all
  rows/columns; consistency invariant intact (all original nodes bit-identical — insertion
  only adds); deterministic (double run byte-identical); L0 instrument + its промер committed.
- **Kill / escalate to author:** (a) if hitting the DoD requires MOVING an original node —
  stop (v2-relax is not licensed for this task); (b) if the recovered axis disagrees with the
  analytic axis by > bedHalfWidth anywhere in the strip — the placement method is wrong, stop
  and report, do not hand-tune; (c) if no chart-only z rule reaches flat < 0.9 (i.e. beats
  the flat-10 plateau by less than half the gap) — record the negative with the WHY trace and
  close honestly (a recorded negative is a step, not an exit).

## 6. Guardrails

- **Lab only** (RESEARCH_LOOP rung 2): production stage4/densify untouched; /view via a probe
  layer `surface/bridge139`, never z_geomorph.
- New points go **strictly inside faces** — and are NEVER constrained edges
  ([[constraints-are-chart-features-only]]); no snap-rounding needed (grid coords).
- No raster anywhere; the axis/skeleton is TIN/contour geometry (TIN-only constraint).
- #130 contamination: the entrance is ALSO where the MLS stencil eats land — do not attribute
  mls numbers here to the insertion; judge on naive/ct/case1 columns (mls is dead anyway,
  scoreboard finding 5).
- Category borders are analytic (categorizeV2Node) — insertion does not change them; the
  scoreboard rows stay comparable before/after by construction.

## 7. Session table (agent fills; verdicts name their population)

| # | rung | invocation | result | verdict |
|---|---|---|---|---|
| 1 | L0 | `bridge_audit v2 1` | 87 bridge faces / 366; per category: land 59, slope 19, pit 5, escarp 4; **channel 0, flat 0, thalweg 0** | Population = all v2 faces. `faceEscapesStrip` bridge faces EXIST but own **0.00%** of the flat/channel/thalweg error. The §2 glossary's mechanism label is FALSIFIED. |
| 2 | L0 | `bridge_audit v2 1` E-block vs `geo_scoreboard v2 1 --methods naive` | n and mean\|err\| identical row-for-row in all 10 categories; flat+channel = (5647.3+3227.7)/60425.3 = **14.69%** | Population = 160801 stride-1 truth nodes. The промер HOLDS: two eyes, one number — the instrument's error accounting re-derives #131's 14.7%. |
| 3 | L0 | `case1_profile v2 70 540 670 4` | routes across the mouth: `f` for x∈[540,588] (naive 10.000 vs truth 12.000), `s` (HSS) for x∈[592,648] (naive 4.81 vs 12.0); `x` only on the backshore x≥652 (truth 0) | Population = the y=70 cut. Second, pre-existing eye agrees: the entrance error rides route `f`/`s`, never `x`. |
| 4 | L0 | `bridge_audit v2 1` Y-block | channel-family error by y band: y0–100 **1214.1** (mean 1.720), y200–300 **2924.4** (mean 1.480), … total 12855.1 | Population = thalweg+flat+channel nodes. The entrance band owns only **9.4%** of it. §1's "the error is at the channel entrance" is FALSIFIED — the error is channel-WIDE. |
| 5 | L0 | `bridge_audit v2 1 1000` N-block | **7** bed-sampling nodes for the entire ~700 m × 80 m cut — exactly the fairway axis soundings (y = 120, 190, 307, 408, 505, 624, 698), all ON the axis; **zero** off-axis bed nodes anywhere; in y∈[70,120] zero bed nodes at all | Population = all 231 TIN nodes. §1's open enumeration question ANSWERED: no off-axis bed node exists. This is the real defect, and it is channel-wide. |

| 6 | L1 | `bed_densify_lab v2 25 1` (axis line only, 26 pts) | thalweg **0.928→0.391**; flat 1.313→1.165; channel 0.982→0.977; every other category Δ ≤ +0.000; bv unchanged; consistency 231/231, depthChanged=0 | Population = v2 stride-1 nodes. Axis-only densification fixes the AXIS and almost nothing else — the bed is 80 m wide, the thalweg is a line. |
| 7 | L1 | `bed_densify_lab v2 25 1 --cross 2` (79 pts) | thalweg →0.043; flat →0.641; channel →0.947; slope +0.001 | Same population. Across-bed sampling is what moves `flat`; the trend says the DoD is within reach. |
| 8 | L1 | `bed_densify_lab v2 12.5 1 --cross 4` (370 pts) | **flat 1.313→0.214** ✓; **thalweg 0.928→0.018** ✓; **channel 0.982→0.900** ✗; slope 0.269→**0.284 (+0.015)**; bank/escarp improve; pit/nearshore/land unchanged; bv 0→0 everywhere it was 0; consistency 231/231, depthChanged=0 | Same population. The ORACLE CEILING: with the bed perfectly sampled, `flat` clears the DoD by 2.3x and `channel` does not move. |
| 9 | L1 | `bed_densify_lab v2 12.5 2 --cross 4 --case1` | channel: naive 0.906 vs case1 **1.028**; thalweg case1 1.297→0.043; flat case1 1.552→0.599 | Population = stride-2 nodes. On the densified TIN the Case1 z-rule is WORSE than plain naive in `channel` — the residual channel error is not a z-rule's to close. |

## 7a. L0 verdict — the mechanism is real, its NAME and its LOCALIZATION were wrong

The task was specified around "bridge triangles at the channel entrance". L0 measured both halves and
only the *product thesis* survives; the two framing claims do not:

- **NOT bridge faces.** `faceEscapesStrip` flags 87 faces, and they own 24.8% of the field error —
  but all of it in land/slope/pit/escarp. In flat/channel/thalweg it flags **nothing** (row 1), and the
  profile eye independently shows routes `f`/`s`, not `x` (row 3). *Why:* the rim is 10 m and the bed is
  12 m, so both sit inside the SAME chart interval [10,20] — a face spanning rim→bed never escapes its
  strip. The predicate is blind to this defect by construction, not by accident.
- **NOT the entrance.** The entrance has the worst *mean* (1.720) and the field-worst single node
  (−7.28 @ (605,70)), which is what the profile and worst_cell eyes had shown — but it owns 9.4% of the
  channel-family error (row 4). The single-cut evidence in §1 generalized from a max to a total.
- **The real defect (row 5):** the dredged bed — ~700 m × 80 m — is sampled by exactly **7 TIN nodes**,
  the fairway axis soundings, ~100 m apart and all on the axis. Off-axis: zero. Between soundings:
  zero. So every face covering the bed interpolates rim→sounding or rim→rim, and reads too shallow
  everywhere except at the 7 soundings. Channel-wide under-sampling, exactly as the y-banding shows.

**This does not fork the task** — the product move (§1: densify the TIN so it stops spanning the cut,
N→N+1, z from chart evidence) and the DoD (§5, field-wide flat AND channel < 0.5 m) are unchanged and
were always written field-wide. What changes is L1's extent: not "K≈2–5 points at the entrance" (which
by row 4 could reach at most ~9% of the target error and could never meet the DoD) but **densify the
recovered axis along the whole channel**, which is also what §3.2's chart-only z rule actually licenses
(axis soundings extended along the recovered axis; [[thalweg-on-flat-no-crossing]]).

Off-axis bed width is deliberately NOT part of L1: the chart says only "≥10" off the axis, so filling
the bed's width is the elastic/relaxation question #136 owns, not this task's initial-z question (§3.4).

## 7b. L1 verdict — the mechanism works, and it stops exactly at the bed's edge

Inserting bed nodes is the right move and it is decisive where it applies. With the bed sampled at
12.5 m along-axis × ±40 m across (370 points, oracle placement, chart-only z):

- **`flat` 1.313 → 0.214** and **`thalweg` 0.928 → 0.018** — the DoD's < 0.5 m met with room to spare.
- **`channel` 0.982 → 0.900** — essentially untouched, and the DoD is NOT met there.
- No category regressed beyond the +0.02 allowance (`slope` +0.015 is the largest, and it GROWS with
  insertion density: +0.000 → +0.001 → +0.015 across rows 6/7/8 — a real cost to watch, not noise).
- Every invariant held at every density: originals 231/231 bit-identical, bracketViol never introduced.

**What is easy here and what is not — read the 0.214 honestly.** The bed is HORIZONTAL and the chart
states its level (seven equal 12.0 m fairway soundings), so once a node lands anywhere on the bed its
depth is right by construction. The `flat` win therefore measures PLACEMENT COVERAGE, not depth
cleverness — the z rule is a constant. That is not cheating (a real dredged channel carries exactly
this information, S-57 DRGARE/DRVAL), but it does mean the whole difficulty of this task sits in L2:
recovering axis and bed width from the chart alone. Rows 6–8 bound what L2 can be worth; they do not
themselves earn it.

**Why `channel` does not move:** that category IS the 1V:3H side slopes of the cut, and by construction
no point is inserted there (`onBed` admits only Flat/ThalwegAxis). The slope lies between the charted
10 m rim and the 12 m bed — a case-1 between-contour strip, i.e. estimator territory, not insertion
territory. Row 9 tested that hand-off and it FAILED: on the densified TIN, Case1 reads 1.028 against
plain naive's 0.906. So neither lane closes `channel` today.

**Why the field worst stays at −7.28 @(605,70):** at y = coastY the dredged cut meets the shoreline, so
truth jumps 0 → 12 m across nothing. That is a DISCONTINUITY (the wall lane), not an under-sampling
defect — no density of bed points can fix it, and rows 6–8 confirm the worst never budges. L3's
"field worst must move off (605,70)" is therefore not achievable by this task's mechanism, and should
be re-assigned rather than chased here.

## 7c′. Author steer 2026-07-18 (reframes L2)

- The task's real shape: **first establish the channel bed in 2D geomorphologically** (recognize the
  footprint from chart features — a classifier's job, possibly the existing one, possibly wrong),
  **then carve** it using the depths the chart carries. L1 solved the carve half with an oracle
  footprint; the recognition half is L2 and is the actual work.
- **Fairway soundings are NOT always equal** — some land on the channel side slopes, not the bed. The
  §3.2 "chain of equal soundings" signature and the zAlongAxis rule must tolerate that (a wall
  sounding is shallower than the maintained depth; do not let it drag the bed level up).
- **DRGARE/DRVAL1 is out of scope for now** — recognition must work from isobaths + soundings alone.
- First step taken: `viewer-export-verif` (main.cpp) — the v2 scene with the PRODUCTION classifier
  faces (`classifyAll`) so the author eyeballs where it sees the channel. First census on v2:
  Channel=13 / Ridge=42 / Bank=1 / Pit=0 / Slope=137 / Flat=11 of 366 faces — vs analytic
  channel-family 63 faces (33 channel + 14 thalweg + 16 flat), bank 21, pit 7. The mismatch is the
  author's "возможно неправильно" made countable; per-face confusion audit = next промер.

## 7c″. The production classifier does NOT find the synthetic channel (measured 2026-07-18)

Author looked at `/view` and said: the Channel layer sits at the SIDE of the map, and where the
channel actually is there is nothing. Verified by count (`bridge_audit v2` X/K blocks, and
`bed_densify_lab` Z block) — the author's eye is right and the drawing is faithful:

- All **13** faces the classifier labels `Channel` lie at y ∈ [748, 822] — the far offshore edge —
  and their analytic categories are **bank (8) and escarp (5)**. Distance from each to the analytic
  channel axis: **58–375 m**. Not one is on the cut.
- The real cut (63 faces: 33 channel + 14 thalweg + 16 flat) is labelled **Slope (51) / Flat (5) /
  Ridge (7)** — `Channel`: **0**. The pit (7 faces) → `Pit`: **0**. The bank (21) → `Bank`: **1**.
- So the two hypotheses the author named resolve as: the DRAWING is faithful (the classifier really
  does put Channel at those coordinates), and the CLASSIFIER is what is wrong on this scene.

**Tested and rejected — "it just has no channel in its input".** The obvious excuse was that a
shape-based classifier cannot label a feature the TIN does not contain (L0: the bed has 7 nodes). So
the same cross-tab was run on the DENSIFIED mesh (370 bed points, the bed fully present):
`Channel` on the cut goes 0 → **4** of 63 (1 channel + 3 flat), while escarp false positives go
5 → 8. Putting the bed into the TIN does **not** make the classifier see it. The defect is in the
classifier, not (only) in its input.

**Hypothesis for WHY (not yet measured — do not quote as fact):** a dredged cut is a FLAT-bottomed
trapezoid, and a curvature/concavity-keyed channel detector looks for a trough-shaped extremum. A flat
bed has zero interior curvature — its concavity lives only on the two bottom break-lines — so it reads
as `Flat`/`Slope`, while the escarpment's concave toe reads as a trough and wins the label. If that
holds, recognizing a *dredged* channel is a different problem from recognizing a natural thalweg: the
signature is man-made (flat bottom at one maintained depth + parallel rims + a corridor), not a
curvature extremum. Next промер: read which internal signal in `classifyFace` fires where.

Instruments added for this: `bridge_audit` X block (classifier × analytic confusion) and K block
(each Channel face's world position + distance to axis); `bed_densify_lab` Z block (Channel row
before → after densification); shared `classifierConfusion()` in `src/validate/scoreboard.{h,cpp}`;
`leadline viewer-export-verif <outdir> [v1|v2]` for the /view scene.

## 7c. What L2 must now do (revised by L0+L1)

The oracle ceiling is established, so L2's question is no longer "which placement" in the abstract but
"how much of a 1.10 m `flat` gain survives chart-only axis recovery":

1. Recover the axis from the two 10 m rims (rim-midline vs `contourSkeleton`, §3.1) and compare it to
   `verifChannelAxisX` — §5 kill criterion (b) is the acceptance test, already quantified.
2. Recover the bed WIDTH: the across-bed extent was an oracle here (`bedHalfWidth`). Chart-only, the
   rim pair bounds the cut and the 1V:3H dredged side slope (USACE, already cited in the fixture) puts
   the bed edge ~6 m inside each rim — that is the hypothesis to measure, not to assume.
3. Re-run rows 6–9 with the recovered geometry; the gap to the oracle numbers IS the L2 result.
4. `channel` needs its own decision: it is out of reach of both insertion (no bed there) and the Case1
   z-rule (row 9). Either a side-slope insertion rule or an explicit DoD amendment — author call, since
   §5 set `channel < 0.5` as a quantifier and L1 shows the current mechanism cannot deliver it.

## 8. Relations

- **#140** (new, Sonnet) — the acceptance gate this task waits on: face-set identity промер
  (analytic centerline vs recovered `thalwegFromChart` axis on the product v2 TIN) + the
  corridor-operator internals block explaining §7c″'s confusion. Resume here on its table.
- **#131** (completed) — chose this task; re-run its §8 table after L1 (this is the
  before/after surface). **#132** sweep is orthogonal (estimator knobs, not topology).
- **#083/#120** — the axis geometry this task consumes; a #120-shaped fix may fall out of L2.
- **#136** — inserted-z relaxation (elastic); explicitly out of scope here, feeds on L1 output.
- **#130** — coastline stencil defect sharing the same ground; separate estimator lane.
- **#128** — fixture bumps will re-baseline all numbers; land AFTER L1's before/after pair or
  re-run L1 after it.

## Backlog hygiene disposition (2026-12-09)

Requeued in `new/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. L0/L1 were measured and the #140 blocker is answered; remaining work is chart-only dredged-channel footprint/width recognition plus re-measurement against the oracle rows. Re-estimate: hard; needs a fresh owner/session.
