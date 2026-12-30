# 259 — Film: the chart says no, ships go here daily

- Stage: showcase; status: preproduction.
- Module: film. The interactive page is not part of this ticket.
- Complexity: hard; split by cut and by scene.
- Filed: 2026-12-24; rewritten by the author's request 2026-12-29.
- Relates: #309 (tide scene), #303, #304, #257, #118; [the pain and the audiences](../../docs/MARKET_PAIN_AND_USERS.md).

## How it is made (author, 2026-12-30)

Production follows [docs/FILM.md](../../docs/FILM.md): premise, screenplay, one style frame, style module, storyboard,
animatic, motion. State of the gates: [gates/259_film/GATES.md](../../gates/259_film/GATES.md). The premise and the two
screenplays in [gates/259_film/](../../gates/259_film/PREMISE.md) replace the scene tables below once the author
accepts gate 0; the premise lists what that changes. Capabilities outside the two stories become clips.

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
| 0:40–1:00 | The mesh and elastic surface | Insert nodes, then use the approved four-point shot. Four gold markers stay fixed as the fold between them bends. |
| 1:00–1:20 | Geomorphology principles | Four promoted seabed rules from [GEOMORPH_PRINCIPLES.md](../../docs/GEOMORPH_PRINCIPLES.md) shown directly on the relief: **P1** monotone slope (no overshoot), **P2/P10** concave coastal profile, **P3** steep headland vs gentle bay, **P8** smooth along strike |
| 1:20–1:42 | Shelf to channel | A cutting plane: the flat shelf becomes a bed; one number, 3.6 → 5.1 m |
| 1:42–2:00 | Landforms & bay thalwegs | Channel, bank and pit labelled in the same place; **expected thalwegs (#118) run across flat triangles in bays up to confirmed depths**, styled distinct from source-supported axes |
| 2:00–2:20 | Known and assumed | The confidence layer over the same surface |
| 2:20–2:45 | The answer | The band resolved, a route found; with #309, the tide opens the window |
| 2:45–2:55 | Close | Pull back; "C++, public data, code written with AI agents" |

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
| 0:30–0:47 | Constrained mesh | Insertion and local edge flips on real intermediate states |
| 0:47–1:01 | Elastic solve | Reuse the approved four-point shot. Explain fixed and free depths in the narration and credit Smith & Wessel (1990). |
| 1:01–1:15 | Curved patches | One triangle becomes cubic patches; a level plane cuts it into an isobath |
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

### Mandatory before/after visual demos (author, 2026-12-29)

Each shown as a matched **WITHOUT → WITH** visual transition on the same camera with a short source chip:
1. **Elastic plate, in both cuts** — the author accepted the five-second four-point synthetic shot
   (`data/demo259/elastic_four_points/four_fixed_points.mp4` in the shared film assets). Reuse the fixed camera, four gold
   markers and single moving surface in both edits. The shape change previews two computed states on the same TIN.
   Keep the full chart-only versus final reconstruction for the closing reveal.
2. **Anisotropic field (P8, Merwade 2006)** — cross-slope bleed vs smoothing aligned along contours/channels.
3. **Thalwegs & channel beds (#118, #255, #258)** — flat shelf/sill vs valley axis through flat triangles and deep bed.
4. **Source-isobath corner smoothing** *(experimental, display-only, #231 / Catmull–Rom)* — originals stay exact.
5. **Final computed-isobath smoothness** — jagged naive contours vs smooth contours under P1 + P8 + elastic relaxation.
6. **Vertical quay walls (P4, #264, open)** — current ramp reproduced in the gallery; the finished pair depends on #264.
   State 2026-12-30: the wall is built on the branch `bb/264-thr_e9j9abqcgj` (vertical in the GLB, full depth at the
   wall); only isobaths at real quays remain open. The pair goes into the engineering film from that branch.

## Saved work

[Integrated materials](../../gates/259_film_handoff/INTEGRATION.md) hold the earlier 12-minute script, storyboard and
bibliography; they are a source of shots, no longer the plan. Local renders: `data/demo259/film4/` (the bay draft),
`data/demo259/film_resume_303/` (channel before and after, sections).

## Next

Done 2026-12-29 (awaiting author visual review before any animation):
- Navigation cut shot list on Lituya Bay (`US5AK1NB`, with accepted Cooper River `US5SC1LO` tide cut-in from #309):
  [SHOT_LIST.md](../../gates/259_navigation_cut/SHOT_LIST.md).
- Three must-land stills rendered at 1920×1080 in Blender 5.0.1 using classified bathymetric bands and BRIEF §0.5
  advisory plates: [GALLERY.md](../../gates/259_navigation_cut/GALLERY.md).
  Reproduce with `PATH=/usr/bin:/bin blender -b -P tools/demo/render_259_stills.py` and
  `python3 tools/demo/overlay_259_stills.py`.

The [isolated comparison stills](../../gates/259_navigation_cut/GALLERY.md#isolated-comparisons-for-visual-review) are
ready for review alongside the hero shots. Animation begins after author approval.
