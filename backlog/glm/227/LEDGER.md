# LEDGER — #227 geomorphological rules for normals against overshoot

Deadline: `backlog/glm/227/DEADLINE` (2026-12-19 ~01:55 MSK). One 10-hour autonomous run.
Branch: `glm/227-normals` (worktree `.worktrees/glm-227`). Heavy binaries only through
`backlog/glm/227/run_capped.sh` (6 GB cap, logs under `backlog/glm/227/runs/`).
Data: `/home/localadm/projects/leadline/data-local/crossband_typed_194` (absolute path).
Tune pairs: `corpus/tune.txt` (5). Holdout: `corpus/holdout.txt` (12), once at the end, ≤ 2 rule sets.

## Итерация 1 — what does the meter need to see, and where do normals live?

Started 2026-12-18 ~16:00 MSK.

**Question.** Build an overshoot meter independent of the tuned mechanism; establish the
baseline overshoot census of the current defaults on tune charts.

**Rival explanations to separate later (recorded up front).**
- R1: overshoot comes from normals that exceed the monotone corridor (slope > 3×strip
  average, Fritsch & Carlson 1980) — a normal-magnitude problem.
- R2: overshoot comes from normals pointing the wrong way across a strip (negative slope
  against the strip's depth direction) — a normal-direction problem (fake pit/hill).
- R3: overshoot comes from the solver (biharmonic swing, sparse placement), not from the
  normals at all; normal rules alone cannot remove it.

**Discriminating test.** Clean 1D Hermite lab: strips with the chart-implied end slopes;
if the meter fires on Hermite profiles whose slopes violate R1/R2 corridors and stays silent
on corridor-respecting slopes, normals are sufficient to explain strip overshoot (R1/R2);
if the full surface still overshoots with corridor-respecting normals, R3 has weight.

**Predictions.**
- R1 predicts: excursion grows monotonically once slope/Δ passes 3; zero excursion below.
- R2 predicts: wrong-way slope immediately dives outside the strip near the shallow end.
- R3 predicts: full-surface overshoot count ≫ Hermite-lab count on the same sites.

Raw evidence appended below after each run. Verdicts: found / not found / open.

### Setup notes

- Worktree fast-forwarded to origin/master `ab3b045` (adds #223 contour tie fix, #231 curve probe).
- DEADLINE set. QUEUE.md seeded with 7 questions.

### Raw evidence (2026-12-18 ~16:20–17:10 MSK)

Instrument: `backlog/glm/227/scratch/hermite_lab.py`. Parses `.chart` (contours→polylines,
soundings), builds per-vertex cross-rung evidence (strip widths to the shallower/deeper rung,
secants δ± = Δrung/width, nearby soundings), applies candidate normal rules, evaluates the cubic
Hermite across each strip with the rule's slope at one end and the strip secant at the other.

**Meter validation (synthetic, known answers): 9/9 PASS.** Linear → 0; FC box [0,3Δ]² sweep → 0;
m0=4Δ,m1=0 → +0.37 above; m0=6Δ → +2.5; m1=6Δ → −1.31; wrong-way m0<0 → dives below; (5Δ,Δ) → no
excursion but 2 interior extrema, relief 0.741 m (invented S-wiggle inside the strip).

**Census (5 tune charts, one chart is US3EC08M with fractional rungs 5.4/9.1/10.9/18.2; ≤ 50 m;
37k–314k vertex-strip samples per chart):**

| rule | exc>0 % (5 charts) | exc p95 (m) | exc max (m) | invented-relief p95 (m) | slope keep (med) |
|---|---|---|---|---|---|
| harm (P1 shape, secants) | 0 / 0 / 0 / 0 / 0 | 0 | 0 | 0 | 1.00 |
| harm + corridor cap | 0 everywhere | 0 | 0 | 0 | 1.00 |
| **max_side (steeper side, QP #216 spirit)** | **15.7 / 28.7 / 18.0 / 10.5 / 17.8 %** | up to 77 | up to 29868 | 0.15–0.40 | 1.00 |
| max_side + corridor cap | 0 everywhere | 0 | 0 | 0 | 1.00 |
| harm × 2.5 (P3 modulation ceiling) | 0 | 0 | 0 | **0.49–0.94** | 2.50 |
| power p=1.5 / p=1.7 (Dean) | 0 everywhere | 0 | 0 | 0 | 0.88–1.32 |
| flat-floor c=1 (prompt example) | 0 everywhere | 0 | 0 | 0 | 1.00 |

Worst max_side sites (plan-inspected, GR4APP12): all are **side=sh with a near-contact deep rung**
— del_other (deep secant) 1.8–13.5 m/m while del_this (the strip actually fed) 0.0017–0.0144 m/m.
The deep rung sits 1–2 m from the vertex (isobath package/wall); the "steeper side" magnitude then
feeds a near-vertical slope into a 1.7–3 km wide plain strip. Excursion = the plain's depth range
inflated by the wall slope (e.g. 4.99 m/m × 2876 m strip width).

**Verdict (found, R1+R2 confirmed at evidence level = cross-rung secants):**
1. The corridor structure is real and the FC box is a *sufficient* (not necessary) region; the exact
   monotone region (m0,m1 ≥ 0) is: m0+m1 ≤ 2Δ, or (3Δ−2m0−m1)² ≤ 3m0(m0+m1−2Δ) (derived by hand,
   validated by the meter sweep).
2. With secant evidence, the harmonic mean (P1's shape) is corridor-safe by construction
   (harm ≤ 2·min(δ±) < 3·min). The **steeper-side choice is the corridor-unsafe one** — 10–29 % of
   vertex-strips, catastrophic in the steep-against-flat (shelf-break/wall) situation.
3. P3's ×2.5 ceiling does not exit the strip but invents 0.5–0.9 m p95 in-strip relief (false
   terraces / false intermediate isobaths) — a shape defect, not a bracket defect.
4. The prompt's flat-floor rule is corridor-safe. The Dean power transform is corridor-safe for
   adjacent rungs with r=z2/z1 ≤ 2.5 (analytic: m0/Δ = (r^p−1)/(p(r−1)); exceeds 3 only for r ≳ 10
   at p=1.7 — i.e. safe ≤ 50 m charts, unsafe across charted gaps like 20→100).

**What this does NOT yet show (scope limit):** the census feeds rules with cross-rung *secants*.
The product's real evidence is max-over-TIN-edges (`computeContourSlopes`) or face-gradient
accumulation (QP). Next iteration feeds TIN-like evidence (nearest-sounding slopes) to test
whether harm stays corridor-safe on real evidence, or the *cap* becomes load-bearing.

**Conjecture (to test):** a single shared normal per vertex cannot represent a near-contact rung
pair (wall against plain); per-side normals (the 2026-12-18 crease permission) are required for
shape, with each side's slope ≈ that side's own secant.

## Итерация 2 — TIN-like evidence (max-edge slopes): is P1 as coded corridor-safe?

**Question.** The census fed rules with cross-rung secants. The product feeds them max-over-TIN-edges
(`computeContourSlopes`) or face-gradient accumulation (QP). Does harm stay safe on real evidence?

**Method.** k=12 nearest TIN vertices (soundings + contour vertices of other rungs) as the edge-slope
proxy at each contour vertex; max and median slope per side; rules on that evidence; same Hermite meter.

**Predictions.** R1 predicted violations: max-edge slope ≫ strip secant near walls → harm of max-edge
slopes can exceed 3δ_strip. R3 (solver-only) predicted no rule-level violation.

**Raw evidence (GR4APP12 / JP34NC8G):**

| rule | exc>0 % (GR4 / JP3) | exc max (m) | invented-relief p95 | slope keep med |
|---|---|---|---|---|
| harm_edge (P1 as coded: max-edge harm, no cap) | **7.0 / 6.5 %** | 598 / 427 | 0.14 / 0.02 | 1.11 / 1.25 |
| harm_edge + per-strip corridor cap | 0 / 0 | 0 | 0 | 1.05 / 1.10 |
| harm_edge_med (accumulation-like) | 1.9 / 0.2 % | 119 / 24 | 0 | 0.95 / 1.05 |
| steeper_edge (QP spirit) | **28.7 / 51.7 %** | 15697 / 230292 | 0.52 / 0.44 | 1.46 / 5.74 |
| steeper_edge + per-strip corridor cap | 0 / 0 | 0 | 0 | 1.17 / 1.49 |
| **side_cap (per-side min(edge_max_side, 3·δ_side))** | **0 / 0** | 0 | 0 | **1.00 / 1.00** |
| side_secant (per-side arrival tangent δ_side) | 0 / 0 | 0 | 0 | 1.00 / 1.00 |

First cap implementation skipped one-sided vertices (no opposite rung on one side); after making the
cap per strip FED (always cap by the strip being fed, 3·δ_strip), all capped rules reach 0 %.

**Verdict (found).**
1. On real (max-edge) evidence the harmonic mean alone is NOT corridor-safe: 6.5–7 % violations.
   The steeper-side magnitude (QP #216) violates on 28.7–51.7 % of vertex-strips.
2. The per-strip corridor cap [0, 3·δ_strip] is the load-bearing rule: 0 % everywhere, costing only
   5–49 % of the evidence slope on the steepest sites (keep 1.05–1.49).
3. Per-side normals capped per side (side_cap) give 0 % AND exact slope retention (keep 1.00) — the
   cleanest rule shape; it is exactly the form the 2026-12-18 crease permission allows.
4. Evidence aggregation matters: max-over-edges is the offender; accumulation (median) is much
   closer to safe (0.2–1.9 % residual, still needs the cap).

## Итерация 3 — closed rings without interior data

**Question.** A closed isobath with no soundings inside (bank crest / pit floor the chart does not
sound): what inward normal does the chart license?

**Census (tune charts):** GR4APP12 49 rings ≤ 50 m, 2 empty; AU439145 188 rings, 24 empty;
GR3CFQQK 76, 4 empty; JP34NC8G 78, 5 empty (4–13 %). Empty rings are small (113 m – 4.4 km perimeter).
With interior soundings the interior extreme is anchored (bank: zs_min < L; pit: zs_max > L).

**Rule (candidate G6).** Empty ring → the chart supports a plateau at the ring level only: inward
normal = 0 (no invented crest height, no invented floor). Supported ring → interior anchored by the
soundings; inward slope by the corridor to the next outer rung. Testable in the product by the
false-island census of `iso_quality --iso` (#207).

**Status: open — rule drafted, product-level test pending the C++ port.**

## Итерация 4 — C++ port: corridor cap + empty-pocket flat (both opt-in, default untouched #161)

**Code.**
- `buildFcPenalty` (tension path, `--tension-corridor-cap` / `normalCorridorCap=false`): per contour
  vertex, 3x the strip secant to each adjacent ladder rung (power-space, where the monotone region
  maps 1:1); the FC target toward each neighbour is capped by the strip it feeds; ladder-end falls
  back to the other side's secant (one-sided corridor). Stats: `normalCorridorCapped`.
- `applyClosedContourTargets` (`--tension-empty-pocket-flat` / `emptyPocketFlat=false`): the same
  accepted empty single-rung pockets as project:191, retargeted from the derivative-continuation
  dome to the ring level (flat interior). `ClosedContourGuidance` grew `pocketLevel`; stats
  `emptyPocketFlatNodes`.
- Schema rows added; canonical hash now `a549b4f9308c0319`, tension `f15fbb565fb2b892`.
- Unit tests: `tension_surface_corridor_cap_is_live_and_keeps_plain_depths`,
  `tension_surface_empty_pocket_flat_is_opt_in_no_invented_crest`. Full Debug ctest green.

**Findings made while building the fixtures (mechanisms, recorded for the rules).**
1. **Sliver shadow:** at near-contact rung pairs (1 m apart) the base-TIN evidence at the wall-top
   vertex is structurally ONE-SIDED — the sliver between the rungs shadows all data on the other
   side (`sM = 0`), and the FC guard then SKIPS the vertex entirely (needs both sides > 0). The
   lab's kNN proxy cannot see this; on the real TIN the failure mode at these sites is ABSENCE of
   guidance, not inflated guidance. The corridor cap only engages where both sides carry evidence.
2. **FC weight collapse:** the per-edge FC stiffness `fcNormalWeight * cotw / d^2` degenerates on
   the long skinny edges around the shadow zone — the soft prior barely moves the solved field in
   small fixtures even at weight 200. End-to-end target-level effects are hard to observe in
   synthetic fixtures; the real-charts measurement (next iteration) is the arbiter.
3. **Bracket-clamp asymmetry in empty pockets:** on the BANK side (shoal interior) the post-solve
   bracket clamp already neutralises the project:191 dome (interior bracket floor = ring level, so
   the invented crest is clamped away). On the PIT side (depression interior, bracket [ring, next
   deeper rung]) the dome survives the clamp and invents a floor: measured domeMean 16.31 m inside
   an empty 15 m ring (1.31 m invented) vs 15.00 m under `--tension-empty-pocket-flat`.
   The flat rule is a no-op on the bank side (no harm) and removes exactly the invented pit floor.

**Verdict (found):** both rules implemented opt-in; the empty-pocket flat rule removes a measured
1.31 m invented pit floor in the unit fixture; the corridor cap engages on wall-against-plain
evidence and is corridor-exact by construction. Product-level measurement next.

## Итерация 5 — product-level measurement of the two opt-in rules (with answer, frozen sites)

> Corrected 2026-12-19 after the critic's pass (see the last section): the two sites are one tune
> pair (GR4APP12) and one hold-out-corpus pair (JP44MONC), and the pocket rule DID engage on
> JP44MONC (1 → 8 pockets). The original text below is kept as written.

**Method.** `crossband_bench --variant tension` on frozen pairs (same reference population checked by
`ref_sample_hash`); `leadline densify` + `iso_quality` x-ray (whole product, ≤ 50 m); densify summary
now prints `corridor-capped` and `pocket-flat` counters. GR4APP12 hidden 100 m, JP44MONC hidden 10 m.

**Raw evidence.**

| pair / axis | default | corridor cap | empty-pocket flat |
|---|---|---|---|
| GR4APP12 recon_br mean / p95 (m) | 97.918 / 224.079 | 99.577 / 227.186 | = default |
| GR4APP12 recon_un mean (m) | 134.434 | 139.419 | = default |
| GR4APP12 hidden turn / truth turn (deg) | 8.94 / 14.46 | 8.99 / 14.46 | = default |
| GR4APP12 x-ray unexcused breaks | 7024 | 7046 (+22) | = default (0 pockets) |
| JP44MONC recon_br mean / p95 (m) | 130.427 / 513.354 | 130.868 / 513.358 | = default |
| JP44MONC recon_un mean (m) | 112.577 | 110.387 (−1.9 %) | = default (inert on this pair) |
| AU439145 x-ray (whole product) | unexc 5711, loops 859 | — | identical headline (3 pockets / 21 nodes) |

Cap engagement: 2730 capped targets on GR4APP12 with the flag on, 0 with it off.
(Correction 2026-12-19: an earlier version of this line also gave a share of all FC targets;
that share was never computed and is removed.)

**Verdict (measured).**
1. The corridor cap fires where predicted but is product-NEUTRAL at the tested points: +1.7 % bracketed
   mean on GR4APP12 100 m (slightly worse), −1.9 % unbracketed mean on JP44MONC 10 m (slightly better),
   +22 unexcused breaks on the GR4APP12 x-ray. It does not earn a default change (#161 bar not met);
   its value is the lab-demonstrated corridor exactness, i.e. a GUARANTEE, not a measured gain.
2. The empty-pocket flat rule is a correctness fix with near-zero product reach as wired: the
   project:191 acceptance gates let 0-3 pockets/chart through (GR4APP12 0 of 0 guided nodes,
   AU439145 3 pockets / 21 nodes; JP44MONC's count was not printed and that pair's numbers did
   not move), and on the BANK side the bracket clamp already neutralises the dome. The loose
   acceptance (flag replaces the slope-vote gates) is implemented and unit-tested; the remaining
   limiter is seeding (NoFreeNodes inside small rings) — placement (#228) territory.
3. The false islands (859-1031 loops/chart) are NOT produced by empty-pocket domes; they come from
   the general interpolation in data-poor areas. The pocket machinery is a minor lever in the product.

**Implication for #227's question.** On the tension path, the post-solve clamp + elasticity already
suppress most strip excursion; the normals govern SHAPE, not excursion, at product scale. The
corridor rules matter where the bracket does not bind: the QP (bracket as inequality constraints)
and the C1 path (#229) — there the steeper-side target (measured 10-51 % corridor violations in the
lab) is live and the cap port is the load-bearing change. Next iteration: QP slope-target cap.

## Итерация 6 — QP slope-target cap (flag `slopeCorridorCap`): written in session 1, verified in the wrap-up

**Question.** Does the QP's steeper-side slope target need the same fed-strip corridor, and does the
cap change the QP result?

**Rival explanations.**
- (a) The QP bracket (inequality constraints) already keeps every node inside its strip, so the cap is inert.
- (b) The steep target rings INSIDE the bracket (a within-strip wiggle the bracket cannot see); the cap
  removes the ringing.

**Discriminating test.** Unit fixture `local_relax_qp_slope_corridor_cap_bounds_target_projection`: 7×7
lattice on a 0.001 m/m chart plane, a 0.5 m/m slope target at every vertex, shallow corridor 0.005 m/m.
(a) predicts both runs inside the bracket and equal; (b) predicts uncapped ringing around the chart
profile and capped nodes on it.

**Raw evidence (2026-12-19).** 10 free nodes, bracket [0, 500] m.
- Uncapped: 7.100 … 15.065 m where the chart plane says 10.033 … 10.177 m; worst departure 5.032 m.
- Capped: 9.970 … 10.088 m; worst departure 0.107 m.
- Both inside the bracket, so (b) holds: the ring is a shape defect the bracket does not see.

**Defects found and fixed while verifying.**
1. The test indexed `in.nodes` with a free-node index (out of bounds, abort in the Debug build).
2. Product bug under the opt-in flag: the side (shallow / deep) was read from `zLoc[jSlot]`, but `zLoc`
   is indexed by LOCAL vertex index, not by interior slot: another vertex's depth decided the side.
   Fixed to the neighbour's local index.
3. The fixture gave the deep side an infinite cap; the implementation reads infinity as "secant
   missing" (a ladder end) and substitutes the other side's cap. The fixture now uses 1.0 m/m.
4. The lint gate (`scripts/lint.sh`, not run in session 1) failed: 5 functions over the lizard limits
   (5 arguments, 30 lines) and formatting. Restructured without changing behaviour: `buildFcPenalty`
   reads `FcPenaltyInput` / `FcSlopes` through six small helpers; `detect/diagnoseClosedContourGuidance`
   take `ClosedContourScan`; `guideOneRing` is split into `ringAccepted` / `finishReject` /
   `applyRingGuide`; `addSlopeEdgePenalty` into `slopeEdgeEnds` / `cappedProjection`; one shared
   `rungDistanceM` (`hormann_profile.cpp`) replaces two copies of the strip-width code.

**Verdict: found in the fixture, open on real charts.** The cap removes the within-bracket ringing of
the steeper-side target (5.03 → 0.11 m from the chart profile). The product measurement planned for
this iteration (the frozen #216 sites, with answer) was not run: session 1 was cut here and session 2
did nothing. It is the first item of #235.

## Session record — 2026-12-19 (wrap-up)

| | Session 1 | Session 2 | Wrap-up |
|---|---|---|---|
| Where | ZCode session `sess_9db4801d…`, project `leadline`; idle task "leadline research 227" | ZCode session `sess_d1f60f97…`, started in project `ers` with `RESTART_PROMPT.md` | session 1, resumed by the author |
| When | 2026-12-18 15:51 to about 18:50 MSK | after 19:13 MSK 2026-12-18; last update 13:35 MSK 2026-12-19 | 2026-12-19, from 13:44 MSK |
| How it ended | cut by the off-peak time limit of the plan (about 3 h) in iteration 6 | two user turns (restart prompt, "Continue the previous task…"), both answered with empty text | by the author's request: consolidate, merge, push |
| What it left | commits `b25c23a`, `c2be56f`, `b2bb044`, `3536ef0`, `3585970` on `origin/glm/227-normals`; iteration-6 code uncommitted, never run to a green test; no `REPORT.md`; `QUEUE.md` stale since iteration 3; about 350 MB of `.iso` outputs committed by `git add -A` | nothing: no file in the worktree, the repository or the `ers` project changed after 19:13; no commit; not registered as an idle task | `REPORT.md`, this entry, `QUEUE.md`, ticket #235, merge to `master` without the binaries |

The empty answers of session 2 are an observation. That it failed because it ran in a foreign project
is a plausible cause, not established (its tool calls are not visible from here).

**State of the assignment's cycle at the stop.** DEADLINE (01:55 MSK 19.12) passed. The hold-out was
never run, so no number here may change a default. Rules in C++: three opt-in flags
(`--tension-corridor-cap`, `--tension-empty-pocket-flat`, `--sched-slope-corridor-cap`), each with a
unit test; Debug ctest and the lint gate green on the branch after the wrap-up.

## Independent critic — 2026-12-19 (documents only, read-only)

One pass by a separate read-only agent over `REPORT.md`, this ledger, `QUEUE.md` and ticket #235,
against the raw logs in `runs/`. It checked the documents; the measurements stay self-reviewed.
Findings, each with the correction now applied:

| # | Finding | Correction |
|---|---|---|
| 1 | The documents said the wrap-up was merged to `master` before any merge existed | Stated as the mechanism instead: one commit to `master` without the binaries, filed with these documents |
| 2 | Iteration 5 called its two sites "frozen tune pairs". JP44MONC → JP54MONC is a row of `corpus/holdout.txt` | Relabelled: one tune pair and one hold-out-corpus pair used as the frozen #216 site. That pair is spent for these flags |
| 3 | Meter excursions were written as multiples of Δ; the meter's Δ is 10 m | Written in metres: 0.37 m and 2.50 m |
| 4 | "7–52 % on 5 tune charts": the TIN-proxy census ran on 2 charts (GR4APP12, JP34NC8G); 5 charts applies to the secant census | Every such claim now names the two charts; the secant census gives 10.5–28.7 % for the steeper side on 5 charts |
| 5 | "JP44MONC: 0 pockets / the rule was inert". The bench logs print `closedct 1/6` (default) vs `8/6` (flat) | The rule engaged (8 pockets, 6 nodes) and the hidden-isobath numbers did not move. Reach is 1–8 pockets per chart, not 0–3 |
| 6 | "The clamp plus elasticity already keep the surface inside the strip" was written as measured | Written as an inference: what is measured is < 2 % movement and 239 clamp events of 34 769; no product-TIN excursion meter exists |
| 7 | "Slope kept 1.05–1.49 of the evidence slope": the lab's keep ratio is to the fed strip's secant | Reworded; iteration 2's "costing only 5–49 % of the evidence slope" is superseded by the same correction |
| 8 | "Turn unchanged": measured 8.94° → 8.99° | Both numbers given |
| 9 | Iteration 4 named the test `…_keeps_plain_depths`; it is now `…_is_live_and_opt_in` | Annotated here; the rename happened in the wrap-up because the test asserts the flag, not the band's depths |
| 10 | "699–1031 loops per chart": 1031 is the #216 opt-in row for GR3CFQQK, not a run of this study; this study x-rayed GR4APP12 and AU439145 | 699 and 859 quoted with their charts |
| 11 | "Loops come from interpolation in data-poor areas" read as a fact | Marked as a plausible cause |
| 12 | Fixture means 16.308 / 15.000 m: no log preserved | Quoted at the ledger's precision with that caveat |
| 13 | "2730-type cap fires" in the fixture was ambiguous | "The cap fires (> 0 targets)" |
| 14 | Raw logs cover iterations 4–6 only; "originals exact in every run" is asserted by tests, not printed | Both stated in the report |
| 15 | No lint log preserved | `runs/wrap/lint_branch.log` on the branch; the merged tree's log is `runs/wrap/lint_master.log` |

No finding on the code against the documents: flag names, defaults, what each flag caps, the ladder-end
fallback, the zLoc fix and all four unit tests match.

## Итерация 7 — smoke run of the merged tree (2026-12-19, with answer, one run each)

**Question.** After the squash onto `master` (built on base `58d658f`; landed as `36d1583` on `b3da062`) and the lint restructuring, does the code still
reproduce the recorded numbers, and does the QP cap run on a real chart at all?

**Method.** Release build of the merged tree. Tension path: the iteration-5 command on GR4APP12 hidden
100 m, default and with both tension flags. QP path: the frozen #216 command on the same chart
(`--variant canonical --sched-budget 32768 --sched-width 0.025 --sched-spacing-width 0.02
--no-sched-profile --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp`),
without and with `--sched-slope-corridor-cap`. Same reference population (`ref_sample_hash` equal).

**Raw evidence.** Logs `runs/wrap/m_*.log`.

| Run | clamps (lo / hi) | recon_br mean / p95 (m) | recon_un mean (m) | hidden turn (truth 14.46°) |
|---|---|---|---|---|
| tension, default | — | 97.918 / 224.079 | 134.434 | 8.94° |
| tension, both flags | — | 99.577 / 227.186 | 139.419 | 8.99° |
| QP (#216 frozen) | 4895 (1040 / 3855) | 93.264 / 242.251 | 126.740 | 13.98° |
| QP + slope corridor cap | **3625 (1105 / 2520)** | 94.079 / 241.576 | 132.857 | 13.15° |

**Verdict.** The merged tree reproduces the recorded tension numbers to the last digit. The QP cap runs
on a real chart (no crash, invariants printed clean) and is the first real-chart data point for it:
bracket-clamp events −26 %, hidden-isobath mean +0.9 %, p95 −0.3 %, hidden turn further from truth (13.98° → 13.15°, truth 14.46°: error 0.48° → 1.31°), unbracketed
mean +4.8 %. One run on one tune pair: a smoke measurement, not a verdict; it is the starting point of
#235 item 1, which adds JP44MONC and the product x-ray.

## Review — 2026-12-20 (read-only review of the wrap-up, then corrections)

| # | Finding | Correction |
|---|---|---|
| 1 | Ticket number collision: `#233` was already the channel classifier / FAIRWY–DRGARE ticket (`b3da062`, 18:26) when the wrap-up filed its consolidation as #233 (22:11) | Renumbered to **#235** (`backlog/new/235_227_normals_consolidated_result_and_remaining_work.md`); every reference in `backlog/glm/227/` and `backlog/QUEUE.md` follows. Commit messages `36d1583`/`cc09bbb` keep the old number |
| 2 | Iteration 7 said "turn closer to truth" for the QP cap; 13.98° → 13.15° against truth 14.46° moves away from it | Corrected above |
| 3 | Iteration 7 named the squash `58d658f`; that is the base it was built on, the commit on `master` is `36d1583` | Corrected above |
| 4 | P14's product reach mixes current-code runs (JP44MONC bench, AU439145 x-ray) with a GR4APP12 x-ray made before the rule dropped the slope-vote gate | Stated in the P14 row of `docs/GEOMORPH_PRINCIPLES.md` |

Code notes for #235 (not defects of the default path, which is unchanged): with `--sched-slope-corridor-cap`
the QP target is also clamped to zero when its sign disagrees with the current local depth difference
(side picked from `zLoc`, so it can change between PDAS iterations), which is more than a magnitude cap;
`buildSlopeCorridorCaps` runs on every QP context build even with the flag off; the `densify` summary line
gained `corridor-capped` / `pocket-flat` between `closedct` and `clamps`.
