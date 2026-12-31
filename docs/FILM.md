# FILM.md — how a film is made here

For anyone who writes, renders or edits a film, a cut or a clip in this repository. The ticket states the goal and the
audience. This file states the order of work and the rules of story and picture. Where a shot table in a ticket
conflicts with this file, this file wins and the ticket is corrected.

Why it exists: #259 spent four days producing shots before the story and the look were fixed. The cut that came out
used five places, five visual styles and eleven scenes, and no rewrite of the narration could join them.

## 1. Order of work

Work goes through seven gates in this order. Each gate leaves a file in `gates/<ticket>_film/`. The author looks at it
and says yes; the yes is written with its date into `gates/<ticket>_film/GATES.md`. The next gate does not start before
that line exists.

| # | Gate | What is delivered | What the author judges |
|---|---|---|---|
| 0 | Premise | `PREMISE.md`: what the film shows in one sentence, the list of problems or controls with sources, the places, the unit system | Is this the film I want |
| 1 | Screenplay | `<CUT>_SCREENPLAY.md`: picture, voice and on-screen text per scene | Does the story hold when read aloud |
| 2 | Style frame | `style_frame.png`: one 1920×1080 still of the home place | Is this picture good enough to forward |
| 3 | Style module | `tools/film/style.py`, made from the approved frame | Nothing; gate 4 proves it |
| 4 | Storyboard | `storyboard_<cut>.jpg`: one still per scene on one sheet, rendered by the final renderer through the style module | Does the film read without sound |
| 5 | Animatic | `animatic_<cut>.mp4`: the stills on the timeline with draft voice | Rhythm and length |
| 6 | Motion and final render | The film | The film |

- No motion is rendered before gate 5 has its yes. No second scene is rendered before gate 2 has its yes.
- A change to an earlier gate reopens every later one. Say so in `GATES.md`; do not patch the later files quietly.
- Gate 2 is one frame. Bring two or three variants of that one frame at most, side by side, and ask which is closest.
- If the author refuses a gate twice, stop making variants. Ask what in the frame is wrong: place, angle, colour,
  light, text or scale. Change that one thing.
- Shots made before a gate was passed are material. They do not bind the screenplay.

## 2. Story

Name the product and say what it does in the first half minute. Show what goes in and what comes out.

**Start from the viewer’s problem.** The premise gives the film one question about a real situation. In the navigation
film, one ship’s departure carries that question from the opening map to the closing comparison. Each scene answers
something the preceding scene raised, then gives the viewer a reason to see the next. Use cited practitioners’ words
where they help explain the same question. The closing map answers the opening in the same place. In an engineering
film, each scene switches one control and shows what it moves. A fragment of the model or a number earns its place
through what it helps answer.

1. **One opening picture.** The first 20 seconds show the problem as a picture. The last scene returns to that frame
   with the answers on it.
2. **A home place.** The film opens and closes on one chart, at one marked position, and most chapters stay there.
   It may leave for an excursion when a capability shows better elsewhere: at most three places in a film.
3. **An excursion earns its way.** It answers a question the home place has just raised. It is labelled with its chart
   when it starts. It ends by returning to the home frame with the same camera.
4. **One device, repeated.** One marker ties the plan, the relief and the section. The viewer learns it once.
5. **A comparison holds still.** The camera is locked and one thing changes: the model state, or the water level, or
   the layer. Never two at once.
6. **One run per place.** Every scene of one place uses one program run: the same start, end, draught and margin.
   Numbers on screen are read from the run's files by the shot script. Nobody types them.
7. **One unit system per cut.** Feet for a US navigation audience, metres for an engineering one. The other unit may
   stand small beside it on screen. The voice uses one.
8. **Every capability hangs on a problem or a control.** A capability enters a film as the answer to a named problem
   or as a named control. One that fits neither becomes a separate clip of 15 to 25 seconds in the same style.
9. **Voice.** Short spoken sentences of uneven length, thirteen words at most. Each shot's text
   answers the one before or raises the next; a text that only describes the picture is rewritten. At most two numbers in a sentence. A colour or a term is on screen
   before the voice names it. The voice never mentions what the picture direction calls optional.
10. **Confidence is said as it is.** At the place that decides the answer, show the confidence number and the status.
    A Caution route is called a candidate with weak support. Nothing is called safe ([BRIEF §0.5](../BRIEF.md)).
11. **Not a route planner.** The program rebuilds the seabed and its isobaths. A film never promises a route. A line
    in a frame is the recorded track of a real ship, with its source, never one we drew.

12. **Nothing obligatory drops out.** Each film has a `MUST_HAVE.md`. Every scene of a screenplay names what it covers in a
    line `**Covers.** ID, ID`. `tools/film/must_have.py` refuses a screenplay or a storyboard with a gap. Rewriting a
    script lost the geomorphology and the literature twice before this rule.

## 3. Picture

1. **One world.** Every seabed view in a cut comes from one renderer with one material, one light and one depth
   palette. Every plan view uses one plan style. A different place must look like another part of the same world.
2. **One style module.** Colours, fonts, sizes, camera presets, and vertical scale live in
   `tools/film/style.py`. Depth and confidence colours are taken from [the visual system](VISUAL_SYSTEM.md). A shot
   script imports the module and holds no colour literal and no font path of its own.
3. **Four cameras.** `PLAN` from above, `OBLIQUE` with one azimuth and elevation per place, `SECTION` square to the
   cut, `CLOSE` for a few faces. A shot uses one of them. A move goes from one preset to another and stops.
4. **Land in the first oblique.** The viewer needs a shore to know where the water is.
5. **One vertical scale per place,** kept in the style module.
6. **Text.** One typeface. At most twelve words on screen in a scene, the source chip apart. A panel carries at most
   two numbers. No dashboards, no plotting-library axes, no working notes.
7. **The frame must read at a glance.** One subject per frame. If a still needs its caption to be understood, change
   the still.

8. **Chart data in every view** (author, 2026-12-31). Plan, oblique and section all show the charted isobaths and
   soundings in gold with their depths, so that the viewer sees what the program adds. Computed isobaths are white.
9. **Confidence has no edge** (author, 2026-12-31). One unbroken colour scale, each zone flowing into the next.
10. **No filler text** (author, 2026-12-31). A title, one line, the quote or the literature behind the rule. No footers,
    no "not for navigation" plate: a film is not a chart. What is weak is said through the confidence layer.
11. **Sections run through the soundings they show.** A dot beside the drawn bed reads as an error.
12. **True proportions.** A ship in a section has its real length and draught against the same scales as the seabed.

## 4. Before asking for a review

Run these and put the answers into the message that asks for the review.

- [ ] `GATES.md` has the author's yes for every earlier gate.
- [ ] `grep -nE "#[0-9a-fA-F]{6}|\.ttf" <shot scripts>` finds nothing outside `tools/film/style.py`.
- [ ] Every scene carries the film’s question forward or shows the effect of a named control; each place and source is identified.
- [ ] Every number in the voice and on screen is found in a run file or a ticket, named in the screenplay.
- [ ] The contact sheet was looked at as one image: same background, same water colour, same type in every frame.
- [ ] The voice was read against the stills: nothing is named before it is shown.
- [ ] `tools/film/must_have.py` passes for the film; its output is in the message.
- [ ] Every frame was opened at full size: no pit, spike, torn edge or label over a label.
- [ ] The message lists no weakness of the frames. One that is known is traced to its cause and removed first (author,
      2026-12-31).

## 5. Where things live

- `gates/<ticket>_film/` under git: `PREMISE.md`, screenplays, `GATES.md`, the style frame, storyboards.
- `data/` is ignored by git: renders, voice files and working scripts only. A screenplay never lives there.
- `tools/film/`: the style module and the shot scripts that reached gate 4.
