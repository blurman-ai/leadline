# 259 — gates

The order and the meaning of the gates: [docs/FILM.md](../../docs/FILM.md). A gate is passed when the author's yes
stands here with its date.

| # | Gate | File | State |
|---|---|---|---|
| 0 | Premise | [PREMISE.md](PREMISE.md) | Rewritten 2026-12-30 on the author's direction: problems and answers; what moves an isobath. Waits for the author. |
| 1 | Screenplay | [Navigation](NAVIGATION_SCREENPLAY.md), [Engineering](ENGINEERING_SCREENPLAY.md) | Revised 2026-12-30. Waits for gate 0, then for the author. |
| 2 | Style frame | `favorite-*-titled.png`, `rudyerd-*-titled.png` (ignored by git), frame 2 of the storyboard | **Yes, 2026-12-31** ("Берем"): closed and open on one camera, a real ship's AIS track across both. |
| 3 | Style module | [style.py](../../tools/film/style.py) | Made from the approved frames, 2026-12-31. No colour or font literal outside it. |
| 4 | Storyboard | [storyboard_navigation.jpg](storyboard_navigation.jpg); engineering not started | First version refused 2026-12-31. The second, 20 frames, was withdrawn that day. The third, 21 frames, was commented frame by frame. The fourth, 22 frames: **Yes, 2026-12-31** ("вроде все ок"). The author reopened the order and titles that day for story coherence. The reordered sheet is ready for review with gate 5. |
| 5 | Animatic | [animatic_navigation.mp4](animatic_navigation.mp4), [motion plan](MOTION_PLAN.md) | **Made, waits for the author.** |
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

## Coherence direction, 2026-12-31

Before the animatic review the author asked for one connected story about one ship and one
question about whether it can leave the port and how we know. The answer at the Cooper River bend now
comes after the evidence and methods. Favorite Channel introduces the wide-band problem,
the Lituya shots stay together, and the Louisiana cut leads to the methods sheet. The opening
departure returns at the end with the modelled go area. The author asked for new titles,
the revised order and still-based bridges in this gate. The earlier approval is for the
fourth storyboard's stills. The new edit awaits the author's review.

The existing picture has these limits. Frame numbers below are in the new order.

| Frame | What the accepted picture shows | Cause and handling |
|---|---|---|
| 01, 19, 21 | Gold contours and soundings without their depth labels. The dashed arrows in 19 illustrate a check by hand. | `port.py` paints the gold marks and records the selected label positions in JSON. `card.py` skips these self-annotated frames, so the labels are absent. The arrows are manually drawn between selected soundings in `port.py`. The voice describes a sounding check. |
| 17 | The subtitle assigns all three-foot steps to the white contours. | `style.py` omits levels already represented by the gold chart contours from the white contour list. The voice says the white lines fill the chart’s gaps. |
| 18 | The confidence gradient is present. The marker has no numerical support, depth or status. | The `confidence` still exports the continuous support field through `shot.py`, while `card.py` draws the ring and legend without a marker readout. The voice describes support and gives no unshown point value. |
| 20 | “Aground” on the card can read as a real event. | The left sketch compares the keel to the shallow edge of the chart band at the same tide. It is a calculation for this section. The voice says exactly what overlaps. |
| 21 | The map reads as the whole departure to sea. | The connected-area check starts 187 m off the berth and stops before the dredged reach at Range F. The voice confines the result to the two bends that the run checks. |

### Gate 5 build

The edit reads 22 PCM voice files and computes their time on the 30 fps timeline.
Kokoro 82M (`af_heart`) generated the draft on this machine. The accepted renders
were copied to `data/film259_style/animatic/` and retitled with `card.py --plates`. Pixel comparison
against the accepted exports found changes only in the title or subtitle on 17 stills.
The bridges use plates without overlapping headings. The section bridge projects the actual cut
from the Louisiana run. The water bridge uses the datum and lowered views on one camera.

```sh
uv run -q --no-project --with pillow python tools/film/animatic.py
python3 tools/film/must_have.py navigation gates/259_film/NAVIGATION_SCREENPLAY.md
```

Local inputs and review evidence live in `data/film259_style/animatic/`. The linked
[screenplay credits](NAVIGATION_SCREENPLAY.md#credits-and-quotation-sources) give NOAA’s
AIS use wording and the attribution and reuse conditions for the excerpts.

The delivered edit is 205.20 s, 6,156 frames and 17.23 MB, with 1920×1080 H.264 at
30 fps and AAC narration. All 22 extracted midpoint frames matched the expected pictures.
The narration and the images were also checked separately for the departure, the obstruction,
the evidence and the answer. Whisper ran locally on the encoded audio. The retakes clarify
the published methods, weak support and the recorded track. Integrated loudness is −18.1 LUFS
with a true peak of −2.9 dBTP. At a −42 dB silence threshold the longest pause is 1.34 s.
`must_have.py` reports all 29 navigation entries, and the colour and font literal scan is
clear outside the style module.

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
