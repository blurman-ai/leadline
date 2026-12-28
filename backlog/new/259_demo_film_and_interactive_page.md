# 259 — Film: the chart says no, ships go here daily

- Stage: showcase; status: preproduction.
- Module: film. The interactive page is not part of this ticket.
- Complexity: hard; split by cut and by scene.
- Filed: 2026-12-24; rewritten by the author's request 2026-12-29.
- Relates: #309 (tide scene), #303, #304, #257, #118; [the pain and the audiences](../../docs/MARKET_PAIN_AND_USERS.md).

## Goal

A film people want to forward. A viewer with no background retells, after watching without sound, what the program
does. Everything on screen is real program output on public data, with the advisory plate of
[BRIEF §0.5](../../BRIEF.md) in a corner.

## Two audiences, two cuts from the same shots

1. **Navigation cut, 2:30–3:00.** For makers of routing software, simulators and autonomous-vessel benches, and for
   former colleagues. English.
2. **Engine cut, 60–90 s.** For employers who build CAD geometric kernels, China first. Chinese subtitles; delivered
   on Bilibili or as a file, because YouTube does not open there.

## The hook

Not "the space between chart lines". Open with the pain every navigator knows:

> The chart says no. Ships go here every day.

A vessel of 12.5 m draught, a 10–20 m depth area painted red as a whole, the route check refuses the route. Then the
surface is built, and the band falls apart into where there is water and where there is not. With #309 the water
rises and the window opens.

## Navigation cut

| Time | Scene | On screen |
|---|---|---|
| 0:00–0:20 | The refusal | Chart, vessel, the whole band red, the route refused |
| 0:20–0:40 | What the chart knows | Soundings and contours light up; everything else is unknown |
| 0:40–1:05 | The mesh | Triangles between the points, nodes inserted, chart points stay pinned |
| 1:05–1:30 | Shelf to channel | A cutting plane: the flat shelf becomes a bed; one number, 3.6 → 5.1 m |
| 1:30–1:50 | Landforms | Channel, bank and pit labelled in the same place |
| 1:50–2:15 | Known and assumed | The confidence layer over the same surface |
| 2:15–2:40 | The answer | The band resolved, a route found; with #309, the tide opens the window |
| 2:40–2:50 | Close | Pull back; "C++, public data, code written with AI agents" |

### The tide scene

Place accepted by the author, 2026-12-29: Cooper River above Charleston, US5SC1LO, 32.9727 N 79.9175 W. Numbers, limits
and commands: [#309](../completed/309_tide_window_appraisal.md); image `gates/309_tide_window.png`.

- Draught 7.5 m, margin 1 m, not the 12.5 m of the hook. The band has no window in January 2027, the surface has 60.
- For the shot: 1 January 2027, open 05:55 to 12:13 UTC, high water 1.36 m at 09:12.
- The route is Caution: confidence at the deciding place is 0.09. Show it, and do not call the passage safe.
- "Ships go here every day" is not checked for this place.

## Engine cut

Robustness first, since that is what kernel teams lack.

| Time | Scene | On screen |
|---|---|---|
| 0:00–0:10 | Result | The finished seabed, one line of what it is |
| 0:10–0:30 | Exact decisions | A nearly collinear case, the exact sign, the count of charts run with zero failures |
| 0:30–0:50 | Constrained mesh | Insertion and local edge flips on real intermediate states |
| 0:50–1:15 | Curved patches | One triangle becomes cubic patches; a level plane cuts it into an isobath |
| 1:15–1:30 | Close | Methods and their sources, contact |

The other methods go to an illustrated atlas after the credits, not into the cuts.

## Three shots that must land

1. The chart rises into relief; the charted points and lines stay where they are and glow.
2. A cutting plane travels through the relief, and the shelf turns into a channel in one frame.
3. The water level drops, and the isobath is drawn as a shoreline on the surface itself.

## Look

- One place for the whole film, with land around it. Start from the Lituya Bay draft (`data/demo259/film4/`); the
  channel of US5LMOEE is one scene, not the frame of the film.
- 1920×1080, 30 fps, a moving camera. No plotting-library charts and no working notes in the frame.
- Vertical scale so that slopes do not read as walls (the draft used ×7 at sea; ×30 was too much).
- Show the mesh where it is handsome: a close-up of insertion making the triangles even, not the long needles.
- Shoot where the surface is clean. Do not frame the side channel of #304 until it is repaired.
- Narration in sentences of eight to ten words. The caveat is said once, in the confidence scene.
- Depth colour: try classed bands with labelled isobaths
  ([research](../../gates/259_film_handoff/CARTOGRAPHIC_RESEARCH.md)).

## Saved work

[Integrated materials](../../gates/259_film_handoff/INTEGRATION.md) hold the earlier 12-minute script, storyboard and
bibliography; they are a source of shots, no longer the plan. Local renders: `data/demo259/film4/` (the bay draft),
`data/demo259/film_resume_303/` (channel before and after, sections).

## Next

Write the shot list for the navigation cut on one place, render the three must-land shots as stills, and show them
to the author before any animation.
