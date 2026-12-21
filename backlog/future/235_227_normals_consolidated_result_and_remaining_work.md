# 235 — Normals against overshoot (#227): what two idle sessions left, and the measurement that remains

> **Parked 2026-12-21 (product push): QP corridor-cap measured negative (`daca62e`, `backlog/glm/235/`); remaining normal/C1 R&D paused while shipping v1 product.**

- Stage: 4 product surface (research)
- Module: GEOMORPH / INTERPOLATE
- Depends on: #227 (the question), #216 (frozen QP sites), #228 (points inside small rings), #229 (the C1 path that will consume the normals)
- Complexity: medium: the code paths exist behind flags; this is measurement and a verdict, then a decision
- Filed: 2026-12-19 (consolidation of the #227 idle runs; not a new direction)

## The change needed, and why it matters

The 2026-12-18 direction says overshoot is governed by the normals at the source data, chosen by
geomorphological rules. Two idle runs on #227 were cut before they could deliver a verdict. The rules
they found are in the code behind three opt-in flags and half of them are measured. What is needed is
the missing measurement and a verdict, so the author can decide two things: whether the **fed-strip
corridor** becomes the normal rule of the C1 path (#229) and of the QP, and whether an **empty closed
ring reads as a plateau** instead of a continued derivative (project:191). The product default stays
as it is until then ([AGENTS.md](../../AGENTS.md), #161).

## What the two sessions left

| | Session 1 | Session 2 |
|---|---|---|
| Where and when | ZCode session in project `leadline`, 2026-12-18 15:51 to about 18:50 MSK | ZCode session started in project **`ers`** with `backlog/glm/227/RESTART_PROMPT.md`, after 19:13 MSK 2026-12-18 |
| How it ended | cut by the off-peak time limit (about 3 h) in iteration 6 | two user turns, both answered with empty text |
| Result | 5 commits on `glm/227-normals`: meter, lab census, two opt-in rules in C++, product measurement; iteration 6 (QP cap) uncommitted and unverified | nothing: no file changed, no commit |

The wrap-up of 2026-12-19 finished and verified iteration 6, passed the lint gate, wrote the report and
merged everything to `master` as one commit without the binaries (the research branch keeps them in its
history). Full record: [`backlog/glm/227/REPORT.md`](../glm/227/REPORT.md),
[`LEDGER.md`](../glm/227/LEDGER.md), [`QUEUE.md`](../glm/227/QUEUE.md).

## What came out

**Found.**

1. **Fed-strip corridor (R1).** A normal at a contour vertex, taken toward a neighbour, is bounded by
   3× the secant of the strip that neighbour lies in (Fritsch & Carlson 1980). It covers the prompt's
   example (a steep descent the chart ends on a flat floor), shelf breaks and rollovers, near-contact
   isobath packages and a wall against a plain. Chart-only census: with secant evidence (5 tune charts)
   the steeper-side choice leaves the strip on 10.5–28.7 % of vertex-strips; with TIN-proxy evidence
   (2 charts) the harmonic mean of max edges leaves it on 6.5–7.0 % and the steeper side on 29–52 %.
   With the cap: 0 %.
2. **How evidence is aggregated is itself a rule.** Max-over-edges is the offender; a median is nearly
   safe (0.2–1.9 %); secants are safe by construction.
3. **An empty closed ring is a plateau (R4).** Inward normal 0 where no sounding and no contour lie
   inside. The default continuation invents a pit floor (1.31 m in the unit fixture).
4. **One normal per side where two strips' secants are far apart (R2).** Exact in the lab; for #229.

**Did not come out.**

- A product gain on the tension path: the cap is near-neutral there (GR4APP12 hidden 100 m +1.7 %,
  JP44MONC hidden 10 m −1.9 %, with answer; one run each). That the post-solve clamp already keeps the
  strip is an inference from it, not a measurement.
- Any effect of the empty-ring plateau at product level: it engages on 1–8 pockets per chart (3–21
  nodes) and no number moves; small rings hold no free node (placement, #228).
- A blind judge for these flags: JP44MONC → JP54MONC is a row of `corpus/holdout.txt` and was measured
  with both flags on as the frozen #216 site. It is spent for them.
- The QP cap on real charts beyond one smoke run: implemented and unit-tested (fixture: ringing
  5.03 m inside the bracket → 0.11 m); one run on GR4APP12 hidden 100 m gives clamp events −26 %,
  hidden-isobath mean +0.9 %, unbracketed mean +4.8 %.
- The blind hold-out. Never run; nothing may change a default on these numbers.
- Channel flanks and thalwegs, bank crests, soundings on a flat, walls and shore, P3 under the corridor.

**Defects the wrap-up found in session 1's code:** a QP cap that read the shallow/deep side from
another vertex's depth (fixed); a unit test that indexed out of bounds (fixed); five functions over the
lint limits (restructured); about 350 MB of `.iso` outputs committed to the research branch (kept out of
`master`).

## Controls now in the code (all opt-in)

| Flag | Path | Effect | Unit test |
|---|---|---|---|
| `--tension-corridor-cap` | tension solve | caps the Fritsch–Carlson target toward each neighbour by the fed strip's secant; counter `corridor-capped` | `tension_surface_corridor_cap_is_live_and_opt_in` |
| `--tension-empty-pocket-flat` | tension solve | empty closed rings get flat targets at their level, without the slope-vote gate; counter `pocket-flat` | `tension_surface_empty_pocket_flat_is_opt_in_no_invented_crest`, `…_accepts_gradient_rings_dome_rejects` |
| `--sched-slope-corridor-cap` | QP relaxer (needs `--sched-local-relax-qp`) | caps the slope-target projection toward each free neighbour | `local_relax_qp_slope_corridor_cap_bounds_target_projection` |

## Work, in order

Each item names the case, the command and the expected result. Tune charts and frozen sites only;
the hold-out runs once, last.

1. **QP cap on the frozen #216 sites (with answer).**
   Case: GR4APP12 hidden 100 m and JP44MONC hidden 10 m, the commands in
   [`backlog/glm/216/LEDGER.md`](../glm/216/LEDGER.md), then `leadline densify … 1.0 50` with
   `--surface canonical --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp`
   and `iso_quality --iso`.
   Add `--sched-slope-corridor-cap`. Already seen once on GR4APP12 (2026-12-19, one run): clamp events
   4895 → 3625, recon_br mean 93.264 → 94.079 m, recon_un mean 126.740 → 132.857 m.
   Expected: `unexc50` and `maxUnexc10` no worse than the #216 table,
   fewer bracket-clamp events, closed loops not more, `dangling_interior_ends` and `isobath_on_land` 0.
   Cross-check with #232's `--sched-slope-target-mode 1` (harmonic aggregation).
   **Result 2026-12-20** ([`backlog/glm/235/REPORT.md`](../glm/235/REPORT.md), one run per cell, with
   answer): the cap alone is **not better** on either site. GR4APP12: clamp events −26 %, but unexc50
   2 → 3, maxUnexc10 62.35° → 81.26°. JP44MONC: unexc50 1 → 2. Harmonic aggregation (#232 mode 1)
   costs +4.3 % recon_br on GR4APP12 and passes on JP44MONC by one segment of a 13-segment crop.
   Product x-ray: GR4APP12 unchanged, AU439145 slightly fewer breaks/loops, max unexcused turn
   174.7° → 176.3°. No default change. Open: JP44MONC `def` no longer reproduces the #216 row
   (unexc50 4 → 1, maxUnexc10 180° → 76.54°); its hidden turn is about 30° against 9.66° in every variant.
2. **A meter on the product's own targets.** Case: the same charts. Add a counter of FC and QP targets
   outside the fed strip's corridor on the real TIN, printed next to `corridor-capped`, and a census of
   the vertices the FC guard skips for one-sided evidence. Expected: the share lies between the lab's
   7 % (harmonic mean) and 52 % (steeper side); skipped vertices cluster at near-contact rung pairs.
3. **P3 under the corridor.** Case: the lab census (`hermite_lab.py … edge`) plus item 1's sites with
   `--tension-corridor-cap`. Expected: in-strip relief p95 from 0.5–0.9 m to below 0.2 m, hidden-isobath
   numbers unchanged.
4. **Two-end paired Hermite along real cross-lines** in the lab. Expected: joint violations where both
   ends are capped; rare elsewhere.
5. **Soundings inside strips.** Extend the lab meter with a supported-extremum test (a sounding within a
   chart-derived radius). Expected: most interior extrema near soundings are supported.
6. **Reach of the empty-ring plateau**, after #228 places points inside small rings. Expected: more
   pockets per chart than today's 1–8; x-ray closed loops unchanged or fewer.
7. **Hold-out, once**: rule set A = corridor cap on both paths; rule set B = A plus P3 bounded by the
   corridor. Both declared in [`QUEUE.md`](../glm/227/QUEUE.md) before the run; the JP44MONC pair is
   excluded because it is spent.

Walls and shore, channel flank and thalweg, bank crest stay open as situations of their own; R2 goes to
#229.

## Useful answer

For each rule: the measured effect on overshoot and on hidden-isobath shape at real sites (≤ 50 m),
where it fails, and a verdict: adopt as the normal rule of the QP and of #229, keep opt-in, or reject.
A negative verdict is a result. The verdicts then feed the proposed registry rows and the
`DECISIONS.md` text collected in section 8 of the report.
