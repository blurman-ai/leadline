# 053 — Surface geomorphology: gradients, isobath pinning to walls, banks (umbrella)

> **Closed 2026-12-18 as superseded: the umbrella predates the 2026-12-14 surface model; its sub-tasks are closed or parked (#024 future, #025 closed, #054 future) and geomorphology now acts through the BRIEF §1.1 controls (#227, #228).**

- Stage: 4 (geomorphology — main)
- Module: GEOMORPH / INTERPOLATE / GATES
- Complexity: — (umbrella; see sub-tasks)
- Depends on: 020–022 (TIN, contours, naive), 024 (`faceSlope` done), 025 (`planCurvatureAt` done), 050/052 (viewer as comparison surface)
- Blocks: —
- Sub-tasks: [024](024_perface_slope_aspect_gradient.md) (gradients — finish), [054](../future/054_pin_isobaths_to_walls.md) (walls — new), [025](025_tin_curvature_ridges_banks.md) (banks — finish)

## Priority shift (read first)

Full channel reconstruction (medial axis, profile along thalweg) — heavy, **deferred to [051](../completed/051_signed_channel_reconstruction.md)**. Now it's better to take what's closer to data, builds on already-built (per-face gradient, signed curvature detector, wall-flags in DCEL) and gives quick visible result. Three directions, each — independent improvement with separate picture in viewer.

**Channels (thalweg axis, profile along soundings) — NOT here, that's 051.** We don't touch them here.

## Three directions (= three sub-tasks)

Two of three are already-filed tasks, with "Re-focus 053" section added; only wall is new.

1. **[024] Gradients — bring to use and visibility.** Per-face slope/aspect
   already computed (`faceSlope`, C2), but nearly invisible. Make it VISIBLE in viewer
   (color by aspect / slope arrows) and provide as common input for 054/025. Foundation:
   almost no new math — integration + visualization + dz/dn as service. (Section
   "Re-focus 053" in 024 itself.)
2. **[054] Pin isobaths to walls (NEW).** At a quay, seabed does NOT slope gently —
   depth held at design depth tight to wall; vertical — the wall itself (jump across:
   shore↔water). Naive smears because wall-node has one z. Mechanism = **z-double on wall**
   (two z: deep water / shallow rear) — exactly what was deferred in 020. Local operation at
   wall-edges, independent of soundings and gradient → cheapest and most visible point.
3. **[025] Find banks and lift surface to them.** Bank = signed curvature kc>0
   (detector exists) + confirmation with consistent outward sign. Mechanism like channel,
   but on light closed object: detect → gather bank soundings → lift to
   measured shoal with bracket-clamp. Soundings primary; none — fallback by geometry
   (low confidence); no data → naive.

## Recommended order and rationale

Author proposed **gradients → walls → banks** (foundation first), but also noted that
with walls "cheaper and more visible to start". Real dependencies:

- **054 (walls) independent** — local operation, gradient not needed.
- **025 (banks) depend on gradient** — consistent-sign rule uses dz/dn.
- **024 (gradients)** — thin layer: math ready, only export + viewer layer + dz/dn service for 025.

**Recommendation: 024 → 054 → 025.** First thin 024 (de-risks common viewer machinery
on simplest case and gives dz/dn needed by 025), then cheap independent win 054, then heavy 025
relying on both. If author wants brightest result first — 054 and 024 can swap (054 depends on nothing);
file order doesn't break.

## Relationship to existing tasks 024–033

This umbrella task is re-prioritization of old roadmap. Mapping:

- 024 (per-face slope) — **computation done** (`faceSlope` in code); 054 makes it
  VISIBLE and usable as input. 054 reuses 024, doesn't duplicate.
- 025 (curvature/banks) — **detector done** (`planCurvatureAt`); 056 builds on it
  application (sign confirmation + soundings + lift).
- 026–029 (flow/accumulation/thalweg/drainage) — this is the deferred heavy
  channel reconstruction → [051]. We don't touch it here.

## Scope (as always)

- Build on already-built (`faceSlope`, `planCurvatureAt`, wall-flags, `sampleDepth`,
  `anisoEstimateAt`, `contourLevel`, `kRingNodes`) — no duplication.
- Per-commit limits; test at each step; invariants: originals-exact, bracket,
  "no data → == naive", wall remains adjacency barrier.
- Every non-trivial method — public source; no source → **stop-flag**
  (especially 055: threshold "steep drop at wall" needs public citation, else calibrated
  as own solution in DECISIONS).
- Determinism. Every commit green.
- Metric honest: where possible — shape/local at object, not just area-wide RMSE over
  all chart (it drowns local effect in sea of flat). Any outcome — result.
- Connect to viewer (050/052): each point VISIBLE — layer in viewer + slice, toggle
  naive/improvement.

## Umbrella acceptance

Closes when all three sub-tasks close (each with own gate and invariant test).
No separate gate for umbrella — its result = sum of three visible effects in viewer
with naive/improvement toggle.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: STALE UMBRELLA — candidate to close (author call): child 054 (wall pinning) is shipped
in production (wall z-double), 024/025 are trimmed self-standing tasks, channels moved on long ago
(051 -> 108/113). Nothing here that the children do not carry themselves.
CHECK SOUNDING (if kept): none needed beyond the children's own check soundings — which is itself the closure argument.
