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
| 0 | Premise | `PREMISE.md`: the question of the film in one sentence, the home place, the excursions, the unit system, the capabilities left to clips | Is this the film I want |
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

1. **One question.** The first 20 seconds show the question as a picture. The last scene answers it in the same frame.
2. **A home place.** The question is asked and answered on one chart, at one marked position. A film may leave it for
   an excursion: at most two in a cut of up to three minutes, at most one under two minutes.
3. **An excursion earns its way.** It answers a question the home place has just raised. It is labelled with its chart
   when it starts. It ends by returning to the home frame with the same camera.
4. **One device, repeated.** One marker ties the plan, the relief and the section. The viewer learns it once.
5. **A comparison holds still.** The camera is locked and one thing changes: the model state, or the water level, or
   the layer. Never two at once.
6. **One run per place.** Every scene of one place uses one program run: the same start, end, draught and margin.
   Numbers on screen are read from the run's files by the shot script. Nobody types them.
7. **One unit system per cut.** Feet for a US navigation audience, metres for an engineering one. The other unit may
   stand small beside it on screen. The voice uses one.
8. **A cut is not a catalogue.** A capability that does not answer the question of the cut becomes a clip: 15 to 25
   seconds, one capability, on the chart that shows it best, with the same style module and the same device. Clips are
   listed in `PREMISE.md` and may be joined into a reel.
9. **Voice.** Sentences of eight to ten words. At most two numbers in a sentence. A colour or a term is on screen
   before the voice names it. The voice never mentions what the picture direction calls optional.
10. **Confidence is said as it is.** At the place that decides the answer, show the confidence number and the status.
    A Caution route is called a candidate with weak support. Nothing is called safe ([BRIEF §0.5](../BRIEF.md)).

## 3. Picture

1. **One world.** Every seabed view in a cut comes from one renderer with one material, one light and one depth
   palette. Every plan view uses one plan style. A different place must look like another part of the same world.
2. **One style module.** Colours, fonts, sizes, camera presets, vertical scale and the advisory plate live in
   `tools/film/style.py`. Depth and confidence colours are taken from [the visual system](VISUAL_SYSTEM.md). A shot
   script imports the module and holds no colour literal and no font path of its own.
3. **Four cameras.** `PLAN` from above, `OBLIQUE` with one azimuth and elevation per place, `SECTION` square to the
   cut, `CLOSE` for a few faces. A shot uses one of them. A move goes from one preset to another and stops.
4. **Land in the first oblique.** The viewer needs a shore to know where the water is.
5. **One vertical scale per place,** printed on screen once.
6. **Text.** One typeface. At most twelve words on screen in a scene, the source chip apart. A panel carries at most
   two numbers. No dashboards, no plotting-library axes, no working notes.
7. **The frame must read at a glance.** One subject per frame. If a still needs its caption to be understood, change
   the still.

## 4. Before asking for a review

Run these and put the answers into the message that asks for the review.

- [ ] `GATES.md` has the author's yes for every earlier gate.
- [ ] `grep -nE "#[0-9a-fA-F]{6}|\.ttf" <shot scripts>` finds nothing outside `tools/film/style.py`.
- [ ] Every place in the cut is the home place or a listed excursion.
- [ ] Every number in the voice and on screen is found in a run file or a ticket, named in the screenplay.
- [ ] The contact sheet was looked at as one image: same background, same water colour, same type in every frame.
- [ ] The voice was read against the stills: nothing is named before it is shown.
- [ ] The advisory plate is in every frame that bears a depth.

## 5. Where things live

- `gates/<ticket>_film/` under git: `PREMISE.md`, screenplays, `GATES.md`, the style frame, storyboards.
- `data/` is ignored by git: renders, voice files and working scripts only. A screenplay never lives there.
- `tools/film/`: the style module and the shot scripts that reached gate 4.
