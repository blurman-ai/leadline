# 259 — premise of the two films

Gate 0 of [the film rules](../../docs/FILM.md). Rewritten 2026-12-30 on the author's direction: the navigation film
answers real problems of navigators, and the geomorphology goes to them too; the engineering film shows what moves an
isobath. Waits for the author's yes in [GATES.md](GATES.md).

## Navigation film — "The Chart Says No", about 3:50, feet

**In one sentence.** A depth band on a chart gives a navigator five problems; for each the program gives something
he can use.

| # | The problem, from a public source | What the program gives |
|---|---|---|
| 1 | The safety contour jumps to the next charted contour; a whole band becomes no-go (Nautical Institute, AMSA) | Contours every 3 ft between the charted ones; the no-go shrinks to the shallow water |
| 2 | One wide band, 20 to 200 m for example, closes a whole strait although the soundings inside read 50 to 70 m (the author's observation on Japanese charts; Capt. R. Sharma) | The strait opened where its own soundings show deep water |
| 3 | Crews draw their own no-go line by hand (OCIMF) | A draft of that line, shaped by seabed rules: the elastic sheet, nine rules with their literature, the landforms |
| 4 | A modelled depth does not say what is measured and what is guessed | Every depth marked charted, bounded or assumed |
| 5 | A loaded ship must leave the port and the chart closes the way; the officer draws the no-go by hand with the tide (tidal-port practice, INTERTANKO, Caroletti) | The go area from berth to sea at the hour of departure |

- **Place.** The bend of the Cooper River, US5SC1LO, for the opening, chapters 1, 4, 5 and the close. Chapter 2
  is Favorite Channel by Shelter Island, Alaska, US4AK5RJ, closed by one area of 18 to 300 ft: [#312](../../backlog/new/312_strait_closed_by_a_wide_band.md). Chapter 3
  shows the seabed rules on the channel of US5LMOEE and the shore of Lituya Bay.
- **Sources.** [The pain and who has it](../../docs/MARKET_PAIN_AND_USERS.md), researched 2026-12-29 from the open web.
  A second search, 2026-12-30, found practitioners' own words for problems 1, 3 and 5; they open those chapters.
  Problem 4 has weak first-hand support: see the limits there.
- **Not in the film.** Route laying. The program rebuilds the seabed and its isobaths; it is not a route planner (author,
  2026-12-31). A chapter that promised a route proposal was cut. A line in a frame is the AIS track of a real ship.
- **What may never drop out.** [MUST_HAVE.md](MUST_HAVE.md), checked by `tools/film/must_have.py` (author, 2026-12-31).
- **Screenplay.** [NAVIGATION_SCREENPLAY.md](NAVIGATION_SCREENPLAY.md).

## Engineering film — "What Moves an Isobath", about 2:45, metres

**In one sentence.** One computed isobath between two charted ones, and eleven controls switched on one at a time, each
moving the line: flat triangles, vertex insertion with exact predicates, the elastic solve and its tension, monotone
slope (P1), shore profile (P2/P10), headland and bay (P3), smoothing along the strike (P8), the channel bed, source
isobaths as curves (#231), the quay wall (#264), the slicing step.

- **Frame.** One plan frame with a section inset through one marker, held through the film. Which frame:
  [#310](../../backlog/new/310_frame_where_controls_move_the_isobath.md).
- **Screenplay.** [ENGINEERING_SCREENPLAY.md](ENGINEERING_SCREENPLAY.md). Chinese subtitles as in the ticket.

## Where the six mandatory demos of 2026-12-29 went

| Demo | Now in |
|---|---|
| Elastic plate, the four-point shot | Navigation, chapter 3; engineering, scene 2 |
| Anisotropic field, P8 | Navigation, chapter 3; engineering, scene 3 |
| Thalwegs and channel beds | Navigation, chapter 3; engineering, scene 4 |
| Final computed-isobath smoothness | Navigation, close; engineering, scene 8 |
| Source-isobath corner smoothing, #231 | Engineering, scene 5. Required by the author, 2026-12-30. Display only, experimental; the CLI flag was removed in #239, so the shot goes through the library path |
| Vertical quay walls, #264 | Engineering, scene 6. #264 is done and on `master`; isobaths at real quays are #311 and are not framed |

## For the author to accept or refuse

1. The navigation film is five problems and five answers, with the Cooper River bend as its place.
2. The engineering film is 2:45, not 60 to 90 seconds: eleven controls do not fit into less.
3. The film now has four places against the three of the rules, because chapter 2
   gained Favorite Channel. Accept four, or drop Lituya Bay from chapter 3.
