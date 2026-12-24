# 259 — Demo: a short film and an interactive page about the geometry engine

- Stage: showcase
- Module: web client / new small modelling module
- Complexity: hard (split when it starts)
- Filed: 2026-12-24 (author)
- Started: 2026-12-25, first stage only (place, licence, sample of 18 s)
- Relates: #255, #258 (channel and its bed), #257 (confidence layer), #118

**The scenario is a draft, not nailed down. Every scene, the order and the place are open for discussion with the author. Do not start before that talk.**

## Goal

Show professional competence in computational geometry to people who build CAD geometry kernels. Dry drawings are boring: one place, one continuous camera flight,
60 to 90 seconds, hardly any text. English captions, others if needed. Beside it a page where the viewer moves the same parameters.

## Draft scenario

| Scene | On screen | Needs |
|---|---|---|
| 1. Riddle | a flat chart: coast, a few isobaths, sparse depths. "This is all we know" | ready |
| 2. Failure | the chart rises into 3D: edges shoot from bank to bank, dams across the channel | ready |
| 3. Nature | a line runs along the middle of the channel, side valleys branch off; banks and pits light up | #255, #118 |
| 4. Birth of the bottom | the mesh rebuilds in a wave, dams break, the surface is drawn tight like cloth | #258 |
| 5. Engineering | an axis, a parametric channel profile swept along it, cut out of the bottom, edge rounded, volume shown; width, depth, slope and radius change live | new module |
| 6. Robustness | close-up of a nearly degenerate case: ordinary arithmetic breaks, exact predicates hold | small scene |
| 7. Honesty | confidence layer, green to red | #257 |
| 8. Proof | wipe: our bottom against a real survey the program has not seen | survey data |

Scenes 5 and 6 are the bridge to CAD: sweep, subtract, round, on a natural surface instead of a cube.

## Rules

- Every frame comes from real output of the program. What is not built yet is not shown, and nothing is faked.
- Do not claim B-Rep, NURBS or general boolean operations; the project does not have them. The subtraction of scene 5 is our own code, not a library.
- Say openly that the code was written with AI agents.
- Place: a chart and a survey whose licence allows publication. NOAA first (US5BALAD, US5BALAE, US5BALAF, US3EC08M are in the corpus); check the terms. Other
  countries only after a check of theirs.
- Clean room as everywhere.

## Open questions for the discussion

1. Which place: beautiful, with a channel, and with a public survey?
2. How long, and is scene 8 or scene 5 the ending?
3. Look: dark and cinematic, or a clean engineering style?
4. Film first, or the page first?
5. Which parameters may the viewer move?

## First step after the discussion

A sample of 10 to 15 seconds with scenes 1 and 2, to judge the style.
