# 259 — premise of the two films

Gate 0 of [the film rules](../../docs/FILM.md). Rewritten 2026-12-30 on the author's direction: the navigation film
follows a real departure; the engineering film shows what moves an isobath. The navigation premise follows the
author’s coherence direction of 2026-12-31 in [GATES.md](GATES.md).

## Navigation film — “The Chart Says No”, three to four minutes, feet

**In one sentence.** “we present a new chart layer that does not contradict the original chart but complements it with useful data built by the laws of geomorphology”

**Audience.** The person ashore at a shipping company who plans or answers for a voyage.
The electronic chart is the input. Every charted contour and sounding stays fixed. The
outputs are contours at the requested interval, the seabed, the support for each modelled
depth, and the area with enough water for the specified ship and tide.

The real departure opens the film. Two breaks in the chart’s go area take us to the bend, where
Leadline shows what it adds to the chart.
Favorite Channel shows how the shallow end of a wide depth band can conceal deeper soundings.
The elastic sheet and Lituya Bay explain how the bottom takes shape between those measurements.
The Louisiana channel shows how much a section can change when the bed is carried through.
The film brings those methods back to the bend, shows where the chart supports the rebuilt
depths, and checks the same ship and tide across the river. The closing map answers the opening
on the reach the run covers. Four views of the bend bring the product’s outputs together.

- **Places.** Cooper River, US5SC1LO and US5SC1MO, is home. The brief detours are Favorite
  Channel, Alaska, US4AK5RJ, Lituya Bay, Alaska, US5AK1NB, and the Louisiana coast, US5LMOEE.
  [Favorite Channel run](../../backlog/new/312_strait_closed_by_a_wide_band.md).
- **Sources.** The practitioners’ accounts explain the safety-contour jump, broad depth bands,
  manual work, chart confidence and tide. The screenplay identifies each excerpt and its terms.
  [Practitioner sources](../../docs/MARKET_PAIN_AND_USERS.md),
  [screenplay credits](NAVIGATION_SCREENPLAY.md#credits-and-quotation-sources).
- **Track and output.** Gold tracks come from historic AIS position reports. The program computes
  the seabed and the area that meets the depth test for the chosen draught, margin and tide.
- **Screenplay and required scenes.** [NAVIGATION_SCREENPLAY.md](NAVIGATION_SCREENPLAY.md),
  [MUST_HAVE.md](MUST_HAVE.md).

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

## For the author to review

- The navigation animatic carries one departure through the three excursions and returns to the
  same question at the Cooper River bend. [Gate 5](GATES.md).
- The engineering film runs about 2:45 to show the eleven controls. [Engineering screenplay](ENGINEERING_SCREENPLAY.md).
