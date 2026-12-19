# REPORT — #227 geomorphological rules for overshooting normals

Status 2026-12-19: **partial answer, consolidated after two interrupted idle sessions**. The product
default is unchanged (#161). Every behaviour change here is opt-in. The continuation is
[#235](../../new/235_227_normals_consolidated_result_and_remaining_work.md).

Labels, as the assignment requires: **with answer** = the scorer saw a hidden isobath; **chart-only** =
no truth involved. The measurements are **self-reviewed**. The four documents had one pass by an
independent read-only critic (2026-12-19); its findings and the corrections are in `LEDGER.md`.

## 1. Question

[Ticket](../../new/227_geomorph_normal_rules_against_overshoot.md): on a smooth surface an overshoot
comes from the normals (gradients) given at the source data. Which geomorphological rules, read from the
chart alone, choose those normals so the surface between two source isobaths never leaves the strip and
never invents a feature, while keeping the slopes the chart implies?

## 2. Answer in one page

1. **The chart-readable quantity that bounds a normal is the secant of the strip the normal acts in**
   (rung gap ÷ local strip width; levels and geometry are both on the chart). Rule **R1, fed-strip
   corridor**: the slope a contour vertex sends toward a neighbour is at most 3× the secant of the strip
   that neighbour lies in. 3× is the sufficient monotone region of a cubic between two values (Fritsch &
   Carlson 1980, SIAM J. Numer. Anal. 17(2):238–246). One rule covers the prompt's example (a steep
   descent the chart ends on a flat floor does not carry its slope past the rung: the floor strip's secant
   bounds it), shelf breaks and rollovers, near-contact isobath packages and a wall against a plain.
2. **Where R1 binds.** Only where evidence-based slopes outrun the strip. Chart-only census on the tune
   charts: with cross-rung secants as evidence the harmonic mean never leaves the strip and the
   steeper-side choice leaves it on 10.5–28.7 % of vertex-strips (5 charts); with TIN-proxy evidence the
   harmonic mean of max-edge slopes (P1 as coded) leaves it on 6.5–7.0 % and the steeper side on
   28.7–51.7 % (2 charts). The cap brings every one to 0 % (§4.2).
3. **How the evidence is aggregated is itself a normal rule.** Max-over-edges is the offender; a median
   edge slope is nearly safe (0.2–1.9 %); secants are safe by construction.
4. **R4, an empty closed ring is a plateau**: a closed isobath with no sounding and no contour inside
   supports a flat interior at its own level, so the inward normal is 0. A continued derivative invents
   a pit floor there (1.31 m in the unit fixture). This reverses the project:191 continuation on the pit
   side; on the bank side the bracket clamp already removes the invented crest.
5. **R2, one normal per side where two strips' secants are far apart** (the crease the 2026-12-18
   decision permits). Exact in the lab (0 % excursion, slope fully kept); not ported. It belongs to the
   C1 path (#229).
6. **What the product measurement says (with answer).** On the tension path the corridor cap moves the
   hidden-isobath numbers by under 2 % (GR4APP12 +1.7 %, JP44MONC −1.9 %) while clamp events are few
   (239 of 34 769 free nodes on GR4APP12). Inference from that, not a measurement: the post-solve clamp
   already enforces the strip there, so the normals govern shape rather than excursion. No meter has
   counted excursions on the product's own TIN. The QP cap is implemented and unit-tested; on real charts it has
   one smoke run (clamp events −26 %, hidden-isobath mean +0.9 %, §4.5).
7. **Not reached** (§7): a product-TIN excursion meter, the QP cap on real charts, the P3 modulation
   under the corridor, channel flanks and thalwegs, bank-crest radial normals, soundings on a flat as a
   relief licence, walls and shore, and the blind hold-out (never run, so nothing here may change a
   default).

## 3. Session record

| | Session 1 | Session 2 | Wrap-up |
|---|---|---|---|
| Where | ZCode session `sess_9db4801d…` in project `leadline`; idle task "leadline research 227" | ZCode session `sess_d1f60f97…` started in project **`ers`** (`/home/localadm/projects/ers`) with `RESTART_PROMPT.md` | session 1, resumed by the author |
| When | 2026-12-18 15:51 to about 18:50 MSK | started after 19:13 MSK 2026-12-18; last update 13:35 MSK 2026-12-19 | 2026-12-19, from 13:44 MSK |
| How it ended | cut by the off-peak time limit of the plan (about 3 h) in iteration 6 | two user turns (restart prompt, then "Continue the previous task…"), both answered with empty text | by the author's request: consolidate, merge, push |
| What it left | 5 commits on `origin/glm/227-normals` (`b25c23a`…`3585970`); iteration-6 code uncommitted and never run to a green test; no `REPORT.md`; `QUEUE.md` stale since iteration 3; about 350 MB of `.iso` outputs committed by `git add -A` | **nothing**: no file in the leadline worktree, the repository or the `ers` project changed after 19:13; no commit; not registered as an idle task | this report, `LEDGER.md`, `QUEUE.md`, ticket #235; iteration 6 verified; merged to `master` as one commit without the binaries |

Observation versus explanation for session 2: the empty answers and the absence of any file change are
observations. That it failed because it ran in a foreign project is a plausible cause, not established
(its tool calls are not visible from here).

The research branch `glm/227-normals` was deleted on 2026-12-19 at the author's request: its history
held about 350 MB of `.iso` outputs. Everything it carried is in `master` (squash commit `36d1583`);
its commit hashes below are historical.

## 4. Evidence

### 4.1 Instrument: the cross-strip Hermite meter (chart-only)

`scratch/hermite_lab.py`. A strip between two source isobaths with end slopes m0, m1 is the cubic
Hermite; the meter reports the excursion outside the strip and relief invented inside it (interior
extrema). Validated on synthetic cases with known answers, 9/9, with a strip of 10 m: linear → 0; the
Fritsch–Carlson box [0, 3Δ]² → 0 over a 31×31 sweep; (4Δ, 0) → 0.37 m above the deep rung; (6Δ, 0) →
2.50 m; wrong-way slope → below the shallow rung; (5Δ, Δ) → no excursion but two interior extrema (an
invented S-wiggle).

The exact monotone region of the cubic, derived by hand and confirmed by the sweep: with both slopes
non-negative, m0 + m1 ≤ 2Δ, or (3Δ − 2m0 − m1)² ≤ 3·m0·(m0 + m1 − 2Δ). The box [0, 3Δ]² is a subset.

Limit: the evidence fed to the rules in the lab is either cross-rung secants or a k-nearest-neighbour
proxy for TIN edge slopes, not the product's TIN. The lab separates the rule from the solver but cannot
see mesh effects (§6.1).

### 4.2 Census of candidate rules (chart-only, depths ≤ 50 m)

One sample per (contour vertex, strip it feeds). 37k–314k samples per chart. "exc" = samples whose
Hermite leaves the strip; "relief" = invented in-strip relief, p95; "slope kept" = the rule's slope as a
multiple of the fed strip's own secant, median.

| Rule | Evidence | Charts | exc > 0 | worst excursion | relief p95 | slope kept |
|---|---|---|---|---|---|---|
| harmonic mean of the two sides | secants | 5 | 0 % | 0 | 0 | 1.00 |
| Dean power p = 1.5 / 1.7 | secants | 5 | 0 % | 0 | 0 | 0.88–1.32 |
| flat-floor rule (prompt example), c = 1 | secants | 5 | 0 % | 0 | 0 | 1.00 |
| steeper side (the #216 QP choice) | secants | 5 | 10.5–28.7 % | up to 29 868 m | 0.15–0.40 m | 1.00 |
| harmonic mean × 2.5 (the P3 ceiling) | secants | 5 | 0 % | 0 | **0.49–0.94 m** | 2.50 |
| harmonic mean, **as coded** (max edge per side) | TIN proxy | 2 | **7.0 % / 6.5 %** | 598 / 427 m | 0.14 / 0.02 m | 1.11 / 1.25 |
| harmonic mean of median edges | TIN proxy | 2 | 1.9 % / 0.2 % | 119 / 24 m | 0 | 0.95 / 1.05 |
| steeper max edge (QP choice) | TIN proxy | 2 | **28.7 % / 51.7 %** | 15 697 / 230 292 m | 0.52 / 0.44 m | 1.46 / 5.74 |
| any of the three above + **fed-strip corridor cap** | TIN proxy | 2 | **0 % / 0 %** | 0 | 0 | 1.05–1.49 |
| per-side normal = own strip's secant | secants | 2 | 0 % / 0 % | 0 | 0 | 1.00 |

The five charts are GR4APP12, JP34NC8G, GR3CFQQK, AU439145, US3EC08M; the two with TIN-proxy evidence
are GR4APP12 and JP34NC8G (listed in that order where two values are given).

Reading: the huge worst excursions sit where two rungs nearly touch (1–2 m apart) beside a kilometre-wide
plain; a wall-scale slope is then fed into the plain. They show the size of the error a normal rule must
prevent, not a depth the product reaches (the clamp stops it).

### 4.3 Closed rings without interior data (chart-only)

| Chart | closed rings ≤ 50 m | with no sounding inside |
|---|---|---|
| GR4APP12 | 49 | 2 |
| AU439145 | 188 | 24 |
| GR3CFQQK | 76 | 4 |
| JP34NC8G | 78 | 5 |

### 4.4 Unit fixtures (synthetic, known answer, in `tests/`)

| Fixture | Default | Opt-in rule |
|---|---|---|
| Empty 15 m ring inside 10 m water, free nodes inside (`tension_surface_empty_pocket_flat_is_opt_in_no_invented_crest`) | derivative continuation: interior mean 16.31 m (a 1.31 m pit floor the chart does not show) | `--tension-empty-pocket-flat`: 15.00 m |
| The same ring on a 10→20 slope (`…_accepts_gradient_rings_dome_rejects`) | rejected (mixed slope signs), 0 pockets | accepted and flattened |
| 7×7 lattice, 0.5 m/m slope target on a 0.001 m/m chart plane, shallow corridor 0.005 m/m (`local_relax_qp_slope_corridor_cap_bounds_target_projection`) | QP rings 7.10–15.07 m: worst departure from the chart profile **5.032 m** | `--sched-slope-corridor-cap`: worst departure **0.107 m** |
| Steep package (10 m, 20 m, 30 m soundings 2 m below) under a 0.1 m/m plain (`tension_surface_corridor_cap_is_live_and_opt_in`) | 0 targets capped | the cap fires (> 0 targets); the solve changes; originals exact, CDT legal |

The first two fixtures assert inequalities; the means quoted come from a debug print in session 1 and
are not preserved in a log. The QP fixture prints its two numbers in every Debug test run.

### 4.5 Product level, tension path (with answer)

`crossband_bench --variant tension`. "recon_br" = deviation from the hidden isobath where it is
bracketed; "recon_un" = the unbracketed remainder; "pockets" = `closedct` pockets / nodes.

| Site | Default | `--tension-corridor-cap` | `--tension-empty-pocket-flat` |
|---|---|---|---|
| GR4APP12, hidden 100 m: recon_br mean / p95 | 97.918 / 224.079 m | 99.577 / 227.186 m (+1.7 %) | identical to default |
| GR4APP12, hidden 100 m: recon_un mean | 134.434 m | 139.419 m | identical |
| GR4APP12, hidden 100 m: turn (truth 14.46°) | 8.94° | 8.99° | 8.94° |
| GR4APP12, hidden 100 m: clamps / pockets | 239 / 0 / 0 | 238 / 0 / 0 | 239 / **1 / 3** |
| JP44MONC, hidden 10 m: recon_br mean / p95 | 130.427 / 513.354 m | 130.868 / 513.358 m | identical |
| JP44MONC, hidden 10 m: recon_un mean | 112.577 m | 110.387 m (−1.9 %) | identical |
| JP44MONC, hidden 10 m: clamps / pockets | 360 / 1 / 6 | 359 / 1 / 6 | 360 / **8 / 6** |

**QP path, one smoke run on the merged tree** (the frozen #216 command on GR4APP12 hidden 100 m,
with answer, one run): bracket-clamp events 4895 → 3625 (−26 %) with `--sched-slope-corridor-cap`;
recon_br mean 93.264 → 94.079 m (+0.9 %), p95 242.251 → 241.576 m; recon_un mean 126.740 → 132.857 m
(+4.8 %); hidden turn 13.98° → 13.15° (truth 14.46°). A starting point for #235, not a verdict.

Which pairs these are: GR4APP12 → GR5V6K02 is a tune pair. JP44MONC → JP54MONC is a row of
`corpus/holdout.txt` (a shape-axis-only cell, by the freeze's own caveat). It was run as the frozen #216
site the assignment names. Consequence: **that pair has now been measured with both flags on and cannot
serve as a blind judge of them.**

Product x-ray (`leadline densify … 1.0 50` + `iso_quality --iso`, whole chart):

| Chart | Default | Corridor cap | Empty-pocket flat |
|---|---|---|---|
| GR4APP12: unexcused breaks / closed loops / unsupported / level marks | 7024 / 699 / 9 / 2 | 7046 / 698 / 9 / 2 | identical (0 pockets; run before the rule dropped the slope-vote gate) |
| GR4APP12: clamp events (bracket / DEPARE) | 239 / 0 | 238 / 0 | 239 / 0 |
| GR4APP12: corridor-capped targets | 0 | 2730 | — |
| AU439145: unexcused / loops / unsupported / level marks | 5711 / 859 / 59 / 46 | — | identical, with pockets 1 / 21 → 3 / 21 |

Every run printed `dangling_interior_ends = 0` and `isobath_on_land = 0`. Originals exact is asserted
by the unit tests of the flags; these runs do not print it.

## 5. Rules, with situation, normal, source, failure and effect

| ID | Chart situation | Normal it sets | Public source | Where it breaks | Effect on overshoot | Effect on shape |
|---|---|---|---|---|---|---|
| **R1 fed-strip corridor** | any contour vertex; binding at steep-against-flat: shelf break, near-contact rung package, wall against plain, steep descent ended by a flat floor | slope toward a neighbour ≤ 3 × secant of the strip that neighbour lies in; one-sided at a ladder end | Fritsch & Carlson 1980 | where the strip is not bounded by two rungs (a ladder end falls back to the other side); where the TIN evidence is one-sided (§6.1) the penalty is skipped before the cap applies | lab: 6.5 % (harmonic of max edges) and 29–52 % (steeper side) of vertex-strips on two charts → 0 %; QP fixture 5.03 → 0.11 m; tension path: hidden-isobath numbers moved under 2 % | tension: 7024 → 7046 unexcused breaks, turn 8.94° → 8.99°; keeps 1.05–1.49 × the fed strip's secant at the capped sites (lab) |
| **R2 per-side normals** | two strips at one vertex with far-apart secants | one normal per side, ≈ that side's own secant | crease across a source isobath (DECISIONS 2026-12-18); Fritsch & Carlson per strip | not ported; needs a C1-with-crease surface | lab 0 % | slope fully kept (1.00 × secant); removes the terrace a single shared normal forces |
| **R3 flat floor after a steep descent** | the prompt's example | no slope beyond the floor's secant | as R1 | is R1 applied to the floor strip | lab 0 % | same as R1; no separate switch |
| **R4 empty closed ring = plateau** | closed isobath, no sounding and no contour inside | inward normal 0; interior at the ring level | chart reading: an empty ring bounds depth on one side only; IHO S-4 shoal bias does not license an uncharted floor | rings without free nodes inside (small rings; placement, #228) | fixture: removes a 1.31 m invented floor | engaged on 1–8 pockets per chart (3–21 nodes); hidden-isobath numbers and x-ray headline unmoved |
| **R5 evidence aggregation** | how side slopes are read before any mean | accumulate or take secants, never the max edge | Fritsch & Carlson (secants of intervals) | none found in the lab | max edge 29–52 % → median 0.2–1.9 % (two charts) | — |

## 6. Mechanisms found on the way

1. **Sliver shadow.** Where two rungs nearly touch, the base TIN gives the wall-top vertex one-sided
   evidence: the sliver between the rungs shadows all data on the other side, the FC guard needs both
   sides and skips the vertex. At these sites the failure is absence of guidance, not inflated guidance,
   and the cap cannot engage. The k-nearest proxy of the lab does not see this.
2. **Clamp asymmetry in empty pockets.** On the bank side the interior bracket floor is the ring level,
   so the clamp removes an invented crest; on the pit side the bracket is [ring, next deeper rung] and
   the invented floor survives.
3. **The x-ray's closed loops are not pocket domes.** Loops are 699 (GR4APP12) and 859 (AU439145) with
   or without the pocket rule. A plausible cause, not measured: interpolation in data-poor areas.
4. **P3's ceiling invents relief inside the strip.** ×2.5 on the harmonic mean never leaves the strip in
   the lab but adds 0.5–0.9 m p95 of in-strip relief (false intermediate isobaths). Not tested at
   product level.
5. **On the tension path the cap is near-neutral.** Clamp events are few (239 of 34 769 free nodes on
   GR4APP12) and the cap moves the hidden-isobath numbers by under 2 %. That the clamp, not the normals,
   governs excursion there is an inference (§2.6).

## 7. What was not done

- The QP cap on real charts (the frozen #216 sites). Code and unit test only.
- A meter on the product's own TIN (pre-solve count of targets outside the fed strip's corridor, and of
  excursions before the clamp), replacing the k-nearest proxy.
- P3 modulation under the corridor; R2 for #229.
- Channel flank and thalweg, bank crest, soundings on a flat, walls and shore.
- The blind hold-out. It was to run once at the end for at most two declared rule sets; no rule set
   reached the bar where that run is worth its cost. One hold-out-corpus pair was spent as a frozen
   site (§4.5).

## 8. Proposed text (applied 2026-12-20 with the corrections in `LEDGER.md` § Review)

### 8.1 `docs/GEOMORPH_PRINCIPLES.md`, three registry rows

| ID | Principle | Normal / curvature effect | Verdict | Where | Source | Measured effect |
|---|---|---|---|---|---|---|
| **P13** | **Fed-strip corridor**: a normal is bounded by the strip it acts in | slope toward a neighbour ≤ 3 × secant of that strip; one-sided at a ladder end | OPT-IN (`--tension-corridor-cap`, `--sched-slope-corridor-cap`); lab-confirmed; tension path near-neutral; QP not measured on charts | `src/interpolate/tension_surface.cpp` (`contourCorridorCaps`, `addFcEdgePenalty`), `src/interpolate/local_relax_qp.cpp` (`buildSlopeCorridorCaps`, `cappedProjection`), `rungDistanceM` in `hormann_profile.cpp` | Fritsch & Carlson 1980 | lab, two charts with TIN-proxy evidence: 6.5 % (harmonic of max edges) and 29–52 % (steeper side) of vertex-strips leave the strip → 0 %; GR4APP12 hidden 100 m +1.7 %, JP44MONC hidden 10 m −1.9 % (with answer) |
| **P14** | **An empty closed ring is a plateau** | inward normal 0 where no sounding and no contour lie inside | OPT-IN (`--tension-empty-pocket-flat`) | `closed_contour_guide.cpp` (`applyFlatRingTargets`, `ringAccepted`) | IHO S-4 (shoal bias); chart reading | fixture: invented 1.31 m floor removed; product: engaged on 1–8 pockets per chart, numbers unmoved (JP44MONC bench and AU439145 x-ray on the final rule; the GR4APP12 x-ray predates dropping the slope-vote gate) |
| **P15** | **One normal per side at a strip break** | each side keeps its own strip's secant | LAB ONLY → #229 | — | DECISIONS 2026-12-18 (crease) | 0 % excursion, slope retained |

Note for P3: its ×2.5 ceiling should be bounded by the same corridor; untested.

### 8.2 `DECISIONS.md`

> ## 2026-12-19 — #227: a normal is bounded by the secant of the strip it acts in; an empty closed ring is a plateau (both opt-in)
>
> **Decision.** Two opt-in controls implement the first normal rules of the 2026-12-18 direction.
> `--tension-corridor-cap` and `--sched-slope-corridor-cap` cap the slope a contour vertex sends into a
> strip at 3× that strip's secant (Fritsch & Carlson 1980). `--tension-empty-pocket-flat` reads a closed
> isobath with nothing inside as a plateau at its level instead of continuing the exterior derivative.
> The product default is unchanged: the tension path measured near-neutral (+1.7 % / −1.9 % on two frozen
> hidden-isobath sites, with answer) and the QP cap is not measured on charts.
>
> **Why.** Cross-strip Hermite census on tune charts: with max-edge evidence 6.5 % (harmonic mean) and
> 29–52 % (steeper side) of vertex-strips leave the strip; the cap restores 0 %. Evidence in
> `backlog/glm/227/REPORT.md`.
>
> **Rollback.** Both flags off; no default changes.

### 8.3 `docs/ALGO_WIKI.md`, literature map row

> | Fritsch–Carlson as a gradient limiter, not a penalty | Opt-in on both paths (`--tension-corridor-cap`,
> `--sched-slope-corridor-cap`); tension path near-neutral, QP unit-tested only → #235 |

Related on `master`: #232's `--sched-slope-target-mode` already selects how the side slopes are
aggregated (steeper side by default, harmonic as mode 1). The census of §4.2 predicts the harmonic
modes are the safer ones; that is a lab prediction, not a product measurement.

### 8.4 `TIMELOG.md`, one entry

> 2026-12-18/19 — #227 normals against overshoot (GLM; two idle sessions and a wrap-up). Session 1
> 2026-12-18 15:51–18:50 MSK: iterations 1–5 and half of 6, 5 commits; cut by the plan's time limit.
> Session 2 (restart, 2026-12-18 evening): no output. Wrap-up 2026-12-19 13:44–16:00 MSK: iteration 6
> verified and fixed, lint gate, one critic pass on the documents, consolidation into #235, squash to
> `master`.

## 9. Reproduction

```sh
# lab: meter validation + census + edge-evidence census
python3 -I backlog/glm/227/scratch/hermite_lab.py data-local/crossband_typed_194/GR4APP12.chart edge

# tension path, with answer
build/release/crossband_bench --coarse data-local/crossband_typed_194/GR4APP12.chart \
  --truth data-local/crossband_typed_194/GR5V6K02.chart --variant tension --holdout 100 \
  --sample-step 25 [--tension-corridor-cap]

# product x-ray
build/release/leadline densify <chart> out.iso 1.0 50 [--tension-corridor-cap]
build/release/iso_quality --iso out.iso --chart <chart> --worst 3

# unit tests (Debug) and the lint gate over the changed files
cd build/debug && ctest -j1 --output-on-failure
scripts/lint.sh <changed .h/.cpp files>
```

Raw run logs of iterations 4–6 are in `backlog/glm/227/runs/` of the worktree and are not committed, as
in the other glm studies. The lab outputs of iterations 1–3 (meter validation, census, ring census) were
printed to the terminal only; their numbers exist in `LEDGER.md` and can be regenerated by the first
command.

## 10. Limits of this evidence

- Tune charts only for the census; the TIN-proxy census covers two of the five.
- One tune pair and one hold-out-corpus pair at product level, one run each; the differences are within
  what a single run can show and are not a series (RESEARCH_LOOP: read a single run as one sample).
- The lab's edge evidence is a proxy, not the product TIN.
- No excursion meter exists on the product's TIN; "the clamp already keeps the strip" is an inference.
- The blind hold-out was not run; the JP44MONC pair is spent for these flags.
- The summary print of `leadline densify` gained two counters (`corridor-capped`, `pocket-flat`).
- Measurements self-reviewed; the documents had one independent critic pass.
