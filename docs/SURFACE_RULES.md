# Surface rules

The one list of what the surface must and must not do. Read it before any change to depths, mesh, isobaths or the
landform classifier. `DECISIONS.md` and tickets tell why and how; where they differ from this page, this page holds.

**Only the author changes a rule.** An agent may add a test, a measurement or a question. A ticket that touches the
surface names the rules it touches and shows every rule's check before and after. A rule may not be narrowed to what is
easy to compute ("partly surrounded" once became "closed", see `JOURNEY.md` section 24, and again in December 2026).

State: **held** = a test fails when the rule is broken. **partly** = a test covers some cases. **open** = no test, or the
product breaks the rule today.

## Data

| Id | Rule | Source | State, check |
|---|---|---|---|
| D1 | Charted soundings and isobath vertices keep place and depth exactly. | BRIEF 1 | held: `tension_surface_originals_exact_invariants_and_determinism` |
| D2 | A computed depth is never held fixed. | author, 2026-12-24 | partly |
| D3 | A synthetic isobath stays between its charted neighbours in value and place. | BRIEF 7 | partly; 51 vertices past a level (#271) |
| D4 | Soundings and charted isobaths outrank depth areas. The border of two depth areas with a common limit L (one ends at L, the other begins at L) is an isobath of L where the chart draws none and no sounding contradicts; it is marked as restored, not as charted. The range inside a depth area is no evidence of a depth, but the area may give a side. DRGARE and FAIRWY are no evidence of a depth or a landform. | author, 2026-12-26; #233, #262, #270, #292 | open: restored isobaths not built yet (#292) |

## Soundings, banks and pits

| Id | Rule | Source | State, check |
|---|---|---|---|
| S1 | **No sounding is a spike.** The surface comes to every sounding broadly; no cone, no crease at the point. This holds for banks and pits too: their top or bottom is gentle. | #042; author, 2026-12-26 | open: broken today; #289 brings the test |
| S2 | **Only banks and pits stand out.** An ordinary sounding is part of the slope, floor or channel around it. | author, 2026-12-26 | open: broken today, #289 |
| S3 | A bank or a pit is a sounding that an isobath goes round **at least partly**. The isobath may be open; a closed one is a special case. | author, 2026-06-22 and 2026-12-26; `JOURNEY.md` 24 | open: classifier tests say otherwise, see below |
| S4 | The sounding tells bank from pit, and how high or deep. A bend without a sounding gives no height. A bank takes the shallowest sounding, a pit the deepest. | #042, IHO S-44; #191 | held for the classifier: `bank_lift_target_is_shallowest_not_nearest`, `landform_partial_bend_is_not_an_extremum` |
| S5 | No hollow and no hump without a charted depth. | #267, #280 | partly: `tension_surface_does_not_dive_where_no_sounding_is`; misses a sag between two soundings of one depth |
| S6 | Inside a closed isobath without a sounding: a pit goes 0.1 m past the isobath, a shoal up to 0.1 m short of the next shallower isobath. The side can always be told. | author, #270 | held: `limiter_caps_deep_closed_ring_without_sounding`, `limiter_ramps_shoal_closed_ring_to_next_level_minus_01` |
| S7 | **Classification is a stage of its own, before the surface.** Chart, then forms (channels, banks, pits, neither), then surface. One stage finds every form once; the bed, the limiter, the isobaths, the lines, the confidence layer, the router and the viewer read its result and find nothing by themselves. | #251, #253; author, 2026-12-26 | partly: `scripts/stage_check.sh`, `chart_forms_are_those_of_the_detectors`; two channel detectors that disagree, banks and pits found and read by nobody, the limiter has its own notion |

## Isobaths

| Id | Rule | Source | State, check |
|---|---|---|---|
| I1 | A synthetic isobath has no corner sharper than the charted isobaths of that place, measured over one chord length that follows the chart. | BRIEF 0.1; author, 2026-12-26 | open: broken today, #288 |
| I2 | A synthetic isobath is not drawn through a sounding. It passes beside it, with a clearance that follows the chart; a sounding equal to the level belongs to the shoal side. | author, 2026-12-26 | open |
| I3 | A drawn line is the section of the surface. Nobody smooths the line to hide the surface. | BRIEF 1.1 | open, no test |
| I4 | No break in open water, nothing on land. | BRIEF 0.1 | held: `dangling_interior_ends`, `isobath_on_land` |

## Channels and mesh

| Id | Rule | Source | State, check |
|---|---|---|---|
| C1 | No edge from one wall of a channel to the other, no dam across it. | #258, #262 | held: `channel_bed_keeps_edges_from_joining_the_walls_of_the_product_surface`, `channel_bed_opens_a_dam_and_builds_none` |
| C2 | The bed runs near the middle of the channel and not through every sounding. | author, #258 | held: `channel_bed_runs_along_the_middle`; bends are #265 |
| M1 | Mesh size and every other length follow the chart. No fixed metres, no constant for one chart. If the chart is cut into cells, their number is fixed and not their size. | author, 2026-12-26 | open: the mesh follows the spacing of the soundings (#288); the old limits of 50 m and 350 m are parameters without effect, to be removed |
| M2 | Averaging between neighbouring cells may make a place finer and never coarser. | author, 2026-12-26 | open |
| M3 | No mesh edge in water joins two different charted objects (sounding, isobath, another isobath) directly; at least one computed vertex lies between them, so neighbouring soundings never form a pyramid. Exception: a hard constraint segment that itself joins two objects. | author, 2026-12-26 | held: `chart_object_mesh_splits_direct_edges_on_scene`, `chart_object_mesh_splits_direct_edges_on_real_fixture`; the shore is such an object: `shore_strip_has_vertices_between_the_shore_and_the_first_soundings` |
| M4 | Soundings which are not local extrema must not concentrate anything around themselves. | author, 2026-12-26 | held: `mesh_is_no_denser_at_an_ordinary_sounding`, `mesh_is_denser_at_a_bank_and_at_no_other_sounding` |

## How a result is judged

| Id | Rule | Source |
|---|---|---|
| J1 | **Never against the naive triangulation.** Not worse, or half as bad, proves nothing. It may be shown in a picture as the starting point. | author, 2026-12-26 |
| J2 | Judge against the rule itself (breaches: 0), the version before, mesh nodes without soundings, and the real bottom: survey and hidden soundings. | author, 2026-12-26 |
| J3 | Judge the worst place and look at the map. A flaw in the picture is a cause to find and not a frame to move. | BRIEF 0.1; author |
| J4 | A flat bay is shown as uncertain whatever fills it. | author, 2026-12-24 |
| J5 | **Order of work: classification, smoothness, confidence; accuracy of depths after that.** Until the rules S and I hold, the hold-out gate (#161) is run and written down and does not stop a change that removes breaches. Charted depths stay exact all the while, and nobody claims accuracy. | author, 2026-12-26 |

## Known contradictions, to be removed

1. **S3 against the classifier.** `landform_partial_bend_with_sounding_is_not_a_bank` has a 12 m sounding inside an open
   bend of the 10 m isobath and demands that no extremum is found, "not containment". It is indeed no bank, but by S3 it is
   a pit. `GEOMORPH_PRINCIPLES.md` (P-pi1, P-ba1) asked for closed contours. The page is corrected; test and code are #289.
2. **S7 against the product.** Banks and pits: `landform_objects.*` runs in the stage (`chart_forms.*`, #289) and nobody reads it; `extremum_limiter.*` has its own
   notion. Channels are found twice: `isobath_channels.*` (#255) feeds the beds and the lines, `channel_axes.*` (#238) feeds
   `.iso.channels`, the GeoJSON export, the report and the route report; the router goes by face depths. #252 was to join them; #266, #267, #270 and #280 went on without it.
3. **J1 against the gates.** The hold-out gate (#161) and older entries of `DECISIONS.md` use the plain TIN as a bar. The
   comparison with the product before the change is the one that counts.

## Question for the author

An isobath goes partly round a sounding, and on the open side the bottom goes on in the same direction: still shallower
behind a shallow sounding, still deeper behind a deep one. Is it a bank or a pit, or a spur and a channel head? The
classifier says it is neither (`landform_shoal_open_to_one_side_is_not_a_bank`).
