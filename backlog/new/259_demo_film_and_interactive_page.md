# 259 — Film about chart-based seabed reconstruction and the geometry engine

- Stage: showcase; status: preproduction / visual review, not a finished film.
- Module: film; interactive page remains secondary, scope not yet fixed.
- Filed: 2026-12-24; author scope correction recorded 2026-12-29.
- Relates: #255, #258, #257, #118, #303, #304.

## Goal and audience

The film is about the whole project's reconstruction of underwater relief from a chart, NOT about a channel.
Show computational-geometry competence to CAD-kernel employers, while remaining understandable to general
viewers and former colleagues. The intended response is: beautiful, and I understand how it works.
Input is an existing chart, not raw survey processing or a proposal to survey the chart.
The initial five-minute preference was relaxed by the author: preserve important content first, trim later.
The old 60–90-second continuous channel-flight scenario is superseded; no development-failure history.

## Coverage to establish against the actual implementation

- Chart constraints and the unknown space between source objects.
- TIN construction, insertion/refinement, exact predicates and preservation of original constraints.
- Different landforms: channels, banks, pits and slopes; not only the current channel case.
- Surface construction, curved patches and how the surface produces intermediate isobaths.
- Per-cell evidence/confidence: distinguish chart support from assumptions.
- Practical appraisal/simulation uses and demonstrated validation, with their actual limitations.
- Literature during each method: readable author/title/year subtitles; illustrated catalogue/end bibliography.
First reconcile the full script with the project's achievements; give each substantial method a clear visual example.
Do not fill an implementation gap with imagined CAD sweeps, booleans, rounding, tides or vessel-clearance results.

## Proposed visual storytelling, not yet approved as the full screenplay

1. Living map: source chart rises into relief; source objects stay fixed while reconstruction appears between them.
2. Sectioned model: a cutting plane reveals a profile directly in the terrain; useful for a local depth explanation.
3. Geometry close-up: points, real facets, inserted nodes, patches and isobaths explain the relevant method.
Use these as complementary chapter devices. A channel fly-through is one example, not the film's organising principle.
Channel sequence: source -> actual shelf highlight -> matched before/after -> section/profile -> brief contextual flight.
Any wipe is editorial comparison, not solver telemetry; staged algorithm animation requires actual intermediate states.

## Visual direction and delivery checks

The author tentatively accepted the paired composition, not its rendering quality. Palette/light trials remain experiments.
Research classified depth bands, labelled isobaths and restrained relief shading; continuous colour is not the only option.
Use the [cartographic research and alternatives](../../gates/259_film_handoff/CARTOGRAPHIC_RESEARCH.md); do not anchor on one suggestion.
Before delivery, check the full-scene goal and all mandatory beats. A standalone after-shot never replaces before/after.
Inspect the actual images; reject unreadable floors, washed-out colours, deep shadows and illegible labels before presenting.
Keep camera, depth classes, lighting and scale matched; no display smoothing or invented texture to hide mesh defects.
#303 repaired the main channel; #304 remains visible in the reviewed view. Smoothness is not depth accuracy or safe passage.
Preserve advisory framing and visible evidence on depth-bearing outputs. Use public data/methods and verify publication rights.

## Saved work and next step

[Integrated materials](../../gates/259_film_handoff/INTEGRATION.md) preserve the script, storyboard, bibliography and earlier diagnostics.
Local follow-up: `data/demo259/film_resume_303/` (scene contract, profiles, comparisons, sections, light/palette studies).
Next: review the COMPLETE script and methods inventory, propose a coherent film-wide storyboard, then refine representative shots.
Do not resume expensive full-film rendering on the strength of approval of one composition. The interactive page is not authorised as new engine work.
