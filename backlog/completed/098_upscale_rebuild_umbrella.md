# 098 — UMBRELLA: rebuild upscale "correctly" (087→088→092→089→091→090)

- Stage: 4 (geomorphology — headline)
- Module: GEOMORPH / INTERPOLATE / VALIDATE
- Complexity: epic (umbrella over 087–092)
- Status: new
- Opened: 2026-06-24
- Combines: 087 BPI, 088 Gradient Field, 092 Correspondence, 089 Features, 090 Placement, 091 Hormann
- Stands on: 095 (honest sparse input) + 096 (baseline by regions) — without them steps are unmeasurable
- Related: 083 (contour skeleton = locus of ambiguity 092), 085 (probe viewer = gate), 063 (wrinkles CT)

## Why (context)

On honest sparse input (095), the current upscale **loses to naive P1** everywhere except wall
(096: channel −5%, bank −26%, slope −11%). Visually this is "meaningless work": lots of edges break for rendering,
few insertion points, and they are in the wrong places. The reason — current upscale is built from exactly the
approaches that docs 087–092 mark as dead end/root cause. This task — **rebuild**
upscale fundamentally, **one step at a time with visual gate**, not patch.

## Current (fact) vs Designed (087–092)

| layer | now in code | defect (per docs) | correct step |
|---|---|---|---|
| slope direction | `faceSlope` per-face (piecewise constant, breaks on edges) | root cause of wrong aspect/flow/curv/insertion (088) | **088** vertex-based field |
| position index (bank/pit) | TPI implicit in `bank_pit` + `curvature` (two homes) | duplication, tangle (087) | **087** one `bpiAt` |
| "where flow between sparse contours" | no (field locally flat in strip) | gap between contour graph and field (092) | **092** correspondence + slope-lines |
| feature detection | scattered; 064: over-detect ~298 banks/tile, up to 546 m | "flat triangle" ≠ bank (089) | **089** robust criterion + thin facade |
| where to place point | `refine` centroid (040), few points | centroid useless on flat (090) | **090** argmax offset along slope-line |
| z reconstruction | steered-MLS / Clough-Tocher | already lost to P1 (030/043/063) | **091** Hormann (only untested) |
| rendering | display grid k×k (appendFace) | this is NOT insertion — pure render; on flat naive looks like edge breaking "without spline" | leave as is (this is correct — curvature render), don't confuse with (090) |

Conclusion: "lots of edges without spline" = display grid (correct, but nothing to show on P1); "few
Steiner" = centroid refine (090 replaces with argmax offset); "not spline" = CT lost, betting on 091.

## Sequence (dependency topology)

Order follows DAG from "Depends on / Blocks" subtasks:

1. **087 BPI** — consolidate position index into `bpiAt` (refactor, low risk). Foundation for 089.
2. **088 Gradient Field** — vertex-based direction field (root cause). Blocks 089/090/091.
3. **092 Correspondence + slope-lines** — "where flow between contours". Feeds 088, blocks 090/091.
4. **089 Features** — robust criterion (close over-detect 064) + thin `BathyFeature` facade.
5. **091 Hormann (SPIKE)** — 1D sampler along slope-line; kill-criterion. This is `S` for 090-Slope.
6. **090 Placement** — argmax offset along slope-line (1D spline / 2D Coons). Core of "where point" fix.

> NB: author listed 090 before 091, but 091 (Hormann sampler) — is 1D-`S` inside 090, and is spike
> with right to honest negative. So 091 goes BEFORE 090. Confirm order.

Each sub-doc already carries its own "Gate (/view) + invariant tests" — we don't duplicate here, execute per them.

## Self-control mechanisms (how agent keeps itself honest at each step)

Apply EVERY step, in this order:

1. **Audit-first (claim-vs-reality).** Step BEGINS with instrumenting current behavior and showing
   defect on generalized sparse + real tile — BEFORE any fix. Audit result (number/picture
   "what's wrong now") is fixed. Don't change until difference is visible. [[instrument-to-see-mismatch]]
   [[suspect-own-implementation-first]]
2. **Per-region RMSE ledger.** After step — `headline_gate` (generalized 401²), record per-region
   RMSE in JOURNEY next to baseline 096. Prohibition: don't worsen worst-case. Goal: move target region.
   No global-average conclusions. [[worst-case-not-average]]
3. **Kill-criterion upfront.** Before code of step, record what counts as FAILURE (esp. 091: Hormann does not beat
   P1 per-region → honest negative in JOURNEY/DECISIONS, close). No "assumed win".
4. **Visual gate by author's eyes.** Layer in /view, if possible old-vs-new side-by-side (088: per-face
   vs vertex arrows; 089: old vs new criterion; 090: centroid vs argmax place). Next step does NOT
   start until author says "gate ok". [[gate-is-3d-viewer]]
5. **Invariant test before "done".** Subtask invariants green. "No stage without gate AND test".
6. **Refactor, not wrapper; no god-class; reuse.** 087/088/089 directly require "rewrite, don't bolt on";
   don't introduce third home (reuse `kRingNodes`, structure-tensor `anisotropy`,
   `contour_loop`, `faceSlope` as brick). Observe commit limits, cut into sub-commits.
7. **Skeptic pass before showing.** Run "Self-check" (2–3 manual input→output; "what would look the same
   with broken logic?") BEFORE concluding "gate passed". [[verify-on-real-data]]
8. **Clean-room at each step.** Method public? raster? new points? — three questions from sub-doc header;
   `needs-citation` stop-flags (correspondence rules 092, scarp discriminator 089) respect.

## Execution rhythm

One step → audit → code (sub-commits) → invariant test → `headline_gate` in ledger → `/view` →
**author looks and says warmer/colder** → commit step with gate link → next step.
Between steps agent does NOT jump ahead.

## Umbrella gate (definition of done)

- Passed gates 087→088→092→089→091→090 (each — picture + invariant).
- Final per-region RMSE on generalized sparse: upscale does NOT lose to naive where structure exists (channel/bank),
  and not worse than naive on smooth slope — honestly, measurably, visible in /view.
- Progress ledger (by steps) in JOURNEY — this is the article body.

## Do NOT

- Don't patch current centroid/per-face/CT path — rebuilding per docs.
- Don't confuse display grid (render) with point insertion (090).
- Don't declare step successful without per-region measurement + author's visual gate.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current umbrella, 'Why' section now PARTIALLY SUPERSEDED by #117: the losses are
explained and measured (kernel bandwidth ≈ feature width smears flanks; k-ring clamp forbids
reaching truth between sparse isobaths; case-1/case-2 regime mixing; wall z-double degenerate
amplitude). Sequence decision (author 2026-07-06): 092 FIRST, protocol appended there; 091 next
with kill-criterion; 090 after. Densification alone flips the global sign (+2.8%) but is NOT the
mechanism fix (self-referential stencils — see 115).
CHECK SOUNDING: the #117 battery — upscale_lab --spots (closure medians), --tune, --real CV on 3 charts,
wrinkle gauge, headline_gate; targets recorded in 092's protocol (60% flank closure etc.).

## Verdict (2026-07-18, backlog review — umbrella folded)

CLOSED. Members settled: 087, 089 completed; 091 answered (adopt-as-prior → hss/case1, scope =
nearshore per #131); 088 superseded by measurement (normal_gap + Renka–Cline oracle); 092 and 090
PARKED with scoped revival conditions. The program "rebuild upscale as a chain of foundation
layers" was replaced by the measured loop (docs/RESEARCH_LOOP.md: microscope → scoreboard →
structure-first insertion #139/#136); 095/096 remain as independent fixture/budget tasks.
