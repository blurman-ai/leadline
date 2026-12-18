# 228 — Laws for placing free points between the source data

- Stage: 4 product surface (research)
- Module: INTERPOLATE (scheduler)
- Depends on: DECISIONS 2026-12-18 (free points between chart data by spacing laws)
- Complexity: hard

## Question

Where between contour vertices, constrained contour edges and soundings should free points go, and at what
distance from them, so that the triangulation carries smooth isobaths? The laws must be derived from the
chart (strip width, contour link, sounding spacing), not chosen per chart. Compare at equal budget.

Sources the author put in scope (2026-12-18), none established:
- splitting fans of long thin triangles at a source isobath (Ruppert 1995; Shewchuk; this project's
  off-centre sliver insertion of 2026-06-22);
- medial-axis (skeleton) points between neighbouring isobaths (Thibault & Gold 2000; Dakowicz & Gold 2001);
- points on lines of steepest descent between isobaths (Gousie 1998);
- the residual sharp turn of an isobath after relaxation as the next candidate.

Merged into this ticket on 2026-12-18 (read them as evidence, not orders): #059 (catalog of fixes for
invalid flat triangles), #090 (error-driven placement: argmax departure from P1), #139 (bed nodes between
the chart data; its L0 instrument falsified the "bridge faces" premise), #223 (exact-level soundings with no
free node near — a placement defect). Parked and related: #118 (bed lines in channels).

## Why it matters

The scheduler ranks candidates by height gain only; triangle shape is not a criterion (#223 shows a defect
no height relaxation can reach). The regular `tension` seeding is not the placement model (DECISIONS
2026-12-18).

## Useful answer

For each source: where it helps or hurts the worst sites of the #207 x-ray and the hidden-isobath sites,
at equal budget, with the mechanism. A proposed placement law with its derivation from chart quantities.

## Check site from #223 (2026-12-18)

JP44MONC hidden 10 m, frozen #216 command: after the #223 contour tie fix the line still turns 76.5° at the
`z = 10.0` sounding `(11136.15,11839.27)` (target `< 50°`). The corner is in the piecewise-linear level set:
the sounding sits between two long edges and no free vertex is near it. A placement law that puts free points
near exact-level soundings should round it. Numbers: `backlog/glm/223/LEDGER.md`.

