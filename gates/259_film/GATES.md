# 259 — gates

The order and the meaning of the gates: [docs/FILM.md](../../docs/FILM.md). A gate is passed when the author's yes
stands here with its date.

| # | Gate | File | State |
|---|---|---|---|
| 0 | Premise | [PREMISE.md](PREMISE.md) | Rewritten 2026-12-30 on the author's direction: problems and answers; what moves an isobath. Waits for the author. |
| 1 | Screenplay | [Navigation](NAVIGATION_SCREENPLAY.md), [Engineering](ENGINEERING_SCREENPLAY.md) | Revised 2026-12-30. Waits for gate 0, then for the author. |
| 2 | Style frame | `favorite-*-titled.png`, `rudyerd-*-titled.png` (ignored by git), frame 2 of the storyboard | **Yes, 2026-12-31** ("Берем"): closed and open on one camera, a real ship's AIS track across both. |
| 3 | Style module | [style.py](../../tools/film/style.py) | Made from the approved frames, 2026-12-31. No colour or font literal outside it. |
| 4 | Storyboard | [storyboard_navigation.jpg](storyboard_navigation.jpg); engineering not started | First version refused 2026-12-31. The second, 20 frames, was withdrawn that day. The third, 21 frames, was commented frame by frame. The fourth, 22 frames: **Yes, 2026-12-31** ("вроде все ок"). The author reopened the order and titles that day for story coherence and accepted the two product cards in the 24-frame revision. |
| 5 | Animatic | [animatic_navigation.mp4](animatic_navigation.mp4), [motion plan](MOTION_PLAN.md) | **Passed, 2027-01-01.** The author answered the product question and cleared motion. |
| 6 | Motion and final render | [film_navigation.mp4](film_navigation.mp4) | Rendered. Awaits the author. |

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

### Build of the author’s story edit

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

The first edit (205.2 s) was sent back before the author saw it: read without pictures, its voice described frame after
frame and the story was gone. The cause was the rule of eight to ten words in a sentence, enforced by the voice script; it is
now thirteen at most, uneven, and each text answers the one before or raises the next. The voice comes from
`tools/film/voice.py` and enters half way through a bridge.

The delivered edit is 189.13 s, 1920×1080 H.264 at 30 fps with AAC. Whisper (local) on the encoded sound returns every sentence
at its frame. Loudness −17.9 LUFS, true peak −2.9 dBTP, no pause over 1.5 s. `must_have.py`: all 29.

## Product direction, 2026-12-31

The author watched `649e7be5` and asked, “I do not understand what we are presenting at all.
What is the product?” The new opening names Leadline over a locked view of the chart
and what it adds. Before the sources, four views of that same bend show the contours,
seabed, confidence and water for the chosen ship at its tide. The intended viewer is
the person planning or answering for a voyage ashore. The revised animatic went back to the author.

The revised edit runs 210.47 s, with 24 midpoint pictures and ten still-based bridges
reviewed from the H.264/AAC file. The name is visible at 00:21.67 and is spoken in
the first sentence over that card, before 00:25. Kokoro speaks the metal pronunciation
of “lead”. The local focused Whisper readback spells it “Led Line”. The other scenes
retain the author’s voice files and pictures. The longest pause is 1.488 s at −42 dBFS,
integrated loudness −18.0 LUFS, and true peak −2.9 dBTP. The navigation guard reports all
30 entries.

## Gate 5 approval, 2027-01-01

Asked whether the product was clear before motion began, the author answered:

> we present a new chart layer that does not contradict the original chart but complements it with useful data built by the laws of geomorphology

This is the product sentence. Gate 5 passed with this answer. The screen wording and
voice were revised to name the chart layer before the gate 6 render. The revised animatic
runs for 3 min 34.13 s.

## Gate 6 motion revision

The first motion edit was returned because it showed completed pictures before their
explanations. Use each accepted still as the last state. Start from the chart or the
unmarked section and bring in the evidence as the voice names it. Keep the two departures
on the same AIS track. The flat fixture bends through 64 eased poses and the four product
views start on bare charts. The water drop, methods and sources keep their earlier takes.
All surfaces use the [v317 run and engine](../../tools/film/README.md#motion-edit).

The revised film has 6,444 frames at 1920 × 1080 and 30 fps, H.264 and AAC, and runs for
3 min 34.80 s. The narration samples and order match the animatic. Silence between
lines was adjusted for timing. Local Whisper matched all 604 words after normalizing
number spellings and homophones. The longest pause was 1.486 s at −42 dBFS, loudness
was −17.9 LUFS and true peak was −2.8 dBTP.

The 24 shots and 23 transitions were reviewed on frame strips sampled at 4 fps. The last
21 frames of each shot use its accepted card before compression. The longest measured
gap between visible changes during speech was 3.50 s outside the specified exceptions.
All 30 navigation requirements passed. See the [motion measurements](MOTION_CUES.md)
for the words, drawings and holds. The revised film awaits the author's gate 6 review.

### Gate 6 — review cut with OpenCPN

The departure and cruise tracks retain the same cream stroke throughout the draw.
Titles change with their pictures. The new OpenCPN shot shows the 3 ft S-57 layer
over the NOAA chart, then switches it off and back on at the same camera.

The 3:43 film has 25 shots and 24 transitions. The half-size drafts and the
finished cut were reviewed on strips at four frames per second. The endpoint
comparison found zero changed pixels in the completed drawing layers before
encoding. The narration was checked with a local recogniser. Its longest pause
was 1.486 s and its true peak was −2.8 dBTP. All 31 navigation requirements passed.
See the [motion cues](MOTION_CUES.md) and [endpoint measurements](MOTION_MATCH.md).
The film awaits the author's gate 6 review.

The follow-up review keeps the original depth labels through the strait cut, begins
the profile at the 60 ft shelf, and gives the keel ruler and the final output panel
1.2 s and 1.5 s of rest. Both OpenCPN states were captured at the same view with
Show Depth Units turned off. The requested frames were checked at 1920×1080,
and the narration is packet-identical to `d20297e9`.

## Style revision, 2027-01-01 (reopens gates 2–6)

After watching the Gate 6 cut, the author returned the look of the plan views: the Blender
sheets and tubes read as raised plastic stickers casting shadows over the land, unlike the
authentic chart portrayal in OpenCPN at the end of the film. The film concept remains sound.

Three directions for the revised cut:

1. **Gate 2 (new style frame) — Yes, 2027-01-01** ("да, так похоже"): flat S-52 Day
   cartography sampled directly from `gates/259_film/opencpn/off.png`, stored as `S52` in
   `tools/film/style.py`. Continuous dark coastline around every bank, creek and island;
   closed depth-area contours; zero drop shadows on chart layers or lines.
2. **Linger on the no-go comparison.** Hold longer on the locked Cooper River departure
   (`By the chart` cut twice vs `By rebuilt seabed` open with a 151 ft lane) so the viewer
   absorbs that the ship cannot leave by the chart and can by the rebuilt surface.
3. **Mention S-100 (S-101) and S-57 export** cleanly without rebuilding the whole story
   around it, citing the verified `#319` (`EncDotNet.S100`) and `#320`/`#322` (`OpenCPN`)
   outputs.

## New scenario, 2027-01-01 (reopens gates 1, 4, 5 and 6)

The author refused the cuts of this day: five places in five styles, slides in place of motion, scenes that do not follow from
each other. A connected scenario was proposed in chat and accepted with one word, «Делай»: build the whole film and show only
the finished one. It is written down as the [screenplay](NAVIGATION_SCREENPLAY.md). Kept from the earlier yeses: the flat S-52
look, the opening in which the red parts open, the long pause on the closing comparison, a short mention of S-57 and S-101,
no voice for now.

## Finished film of the connected scenario, 2027-01-02

`data/film259_world/final/film_navigation_2027-01-02.mp4`, 4:47, 1920x1080, no sound, twelve scenes. Made with
[the 3D world](../../tools/film/README.md). Watched from first to last frame on strips of 1.5 to 2 frames a second and at full size in the places
that changed. It awaits the author's review.

- The scenario said about 4:00. The film is longer because each demonstration is held before the next one.
- The inputs in the old `v317/` folder went away with the worktree that held them. Lituya was made again from the chart and the
  recorded engine revision; the surface is byte for byte the copy that survived in another worktree. `lmoee`, `favorite` and the rest have to be made again before those scenes are re-rendered.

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
