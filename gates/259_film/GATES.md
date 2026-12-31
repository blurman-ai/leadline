# 259 — gates

The order and the meaning of the gates: [docs/FILM.md](../../docs/FILM.md). A gate is passed when the author's yes
stands here with its date.

| # | Gate | File | State |
|---|---|---|---|
| 0 | Premise | [PREMISE.md](PREMISE.md) | Rewritten 2026-12-30 on the author's direction: problems and answers; what moves an isobath. Waits for the author. |
| 1 | Screenplay | [Navigation](NAVIGATION_SCREENPLAY.md), [Engineering](ENGINEERING_SCREENPLAY.md) | Revised 2026-12-30. Waits for gate 0, then for the author. |
| 2 | Style frame | `favorite-*-titled.png`, `rudyerd-*-titled.png` (ignored by git), frame 2 of the storyboard | **Yes, 2026-12-31** ("Берем"): closed and open on one camera, a real ship's AIS track across both. |
| 3 | Style module | [style.py](../../tools/film/style.py) | Made from the approved frames, 2026-12-31. No colour or font literal outside it. |
| 4 | Storyboard | [storyboard_navigation.jpg](storyboard_navigation.jpg); engineering not started | First version refused 2026-12-31. The second, 20 frames, was withdrawn the same day: it was shown with four known weaknesses. The third, 21 frames, was commented frame by frame the same day. The fourth, 22 frames: **Yes, 2026-12-31** ("вроде все ок"). |
| 5 | Animatic | `animatic_navigation.mp4` | Being made. |
| 6 | Motion and final render | — | Not started. |

## The refusal of 2026-12-31, and what changed

| The author's words, in short | Done |
|---|---|
| The pit in the channel is still there | An engine defect: [#314](../../backlog/completed/314_wall_between_a_sounding_and_an_isobath_close_to_it.md) |
| Charted isobaths and soundings must be seen in every view | In gold with depths, in plans, obliques and sections; `card.py` stops on a frame without them |
| Confidence zones must flow into one another | The program now exports a number without classes, `_SUPPORT` ([#315](../../backlog/completed/315_confidence_without_steps.md)); nothing is evened out in the picture |
| The ship is too short | 119 m of real length on the scale of the section |
| No superfluous text, no "not for navigation" | Footers and plates removed; rule in [FILM.md](../../docs/FILM.md) §3 |
| Geomorphology and literature dropped out again | Ten shots in chapter 3, six works named on them; [MUST_HAVE.md](MUST_HAVE.md) and its check |

## Causes behind the four weaknesses of the second storyboard (2026-12-31)

| Weakness | Cause | Done |
|---|---|---|
| The headland rule hardly shows | The charted contours already hold the steepness; the rule only bends the strip between them, by 0.13 m or less at the 99th percentile on 21 NOAA charts. The shot asked the wrong question | Two profiles from the shore on one scale |
| The shore profile hardly shows | The same, and a line that missed the soundings | A line through three soundings, against straight lines between them |
| No green on the confidence layer | Each class owned a third of the scale, so a charted sounding on a slope could be red | [#315](../../backlog/completed/315_confidence_without_steps.md) |
| Soundings beside the drawn bed | The section was a straight line past them | Sections run through soundings |

**A known weakness is not shown with a note. It is removed, or the frame is not shown.**

## The author's comments on the third storyboard (2026-12-31)

| Third | Comment, in short | Fourth | Done |
|---|---|---|---|
| All | Too many depth numbers | All | Every dot stays, a third of the numbers |
| 6, elastic sheet | The bend is not visible | 6 | A lower camera; folded and bent sheets side by side |
| 7, no false trough | The break is too sharp | 7 | The cause was in the engine: two slopes at one charted isobath ([#317](../../backlog/new/317_bed_breaks_at_charted_isobaths.md)) |
| 10, 11, 12 | Beautiful, but what is it about? | 10, 11 | Headland and bay on one scale in one frame; one place with and without the rule |
| 17, water drop | Not clear | 16 | The old shore, the new shore and the 120 ft between them in one frame |
| 19, tide | Not clear that the chart shuts the way | 20 | One ship, one tide: aground by the chart, afloat by the seabed |
| 20, close | No frame shows shut by the chart and open by the rebuilt seabed | 21 | The whole way out, cut twice above, open below |
| — | No port entered or left | 1, 19, 20, 21 | A real departure from a berth, one ship through the film |
| — | The squares with methods and sources are gone | 17 | Fifteen methods with their sources |
| — | Say that there is no AI inside | 17 | The title of the sheet |

## What exists from before the gates

Renders and scripts in `data/film259_*` and the stills in `gates/259_navigation_cut/` are material. The cut of
2026-12-29 in `data/film259_directors_cut/*.mp4` follows the earlier eleven-scene script. Its shots use five places and
several palettes written into each script, so none of them is a style frame.

## Open

- Done 2026-12-31: the detailed cell US5AK1KU (1:12,000) carries the same area of 18 to 300 ft; 48 % of the ship's track inside
  that cell lies in it, so the larger scale does not open the strait.
- Done 2026-12-31: one run feeds every port and tide shot, the AIS departure of 2024-07-16.
- "Ships go here every day" is not checked for this place (#259, the tide scene). The screenplay does not say it.
- Chapter 1 needs computed contours every metre at the bend and the no-go drawn from the surface. Check that the
  surface there is clean enough to show; if not, say so before the style frame.
- The engineering film needs one frame where as many of the eleven controls as possible visibly move the line:
  [#310](../../backlog/new/310_frame_where_controls_move_the_isobath.md).
- The storyboard was made on the author's word of 2026-12-31 before a separate yes to gates 0 and 1; a yes to it covers the five chapters.
- The cargo ship at the bend (AIS, 2024-07-16, 119 m, 7.6 m draught) passes 6 m from the marker. 6 of 147 display points of its track
  lie in refused faces for 21 ft on the rebuilt surface, against 19 by the band; the tide at that hour is not taken into account.
- In the tide section the band profile is cut to 200 m before and 440 m after the marker: farther upstream it has faces of depth 0 not yet explained.
- The pairs without a rule come from a scratch build with one rule switched off: `tools/film/rule_switch.patch`. The product has no such switch.
