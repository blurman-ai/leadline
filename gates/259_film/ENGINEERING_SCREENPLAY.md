# What Moves an Isobath — engineering film

**English screenplay, about 2:45, in metres; Chinese subtitles.** Gate 1 of [the film rules](../../docs/FILM.md);
premise in [PREMISE.md](PREMISE.md).

**What the film shows.** One computed isobath between two charted ones, and every control that decides where it
runs. Each control is switched from off to on in front of the viewer; the line moves; a chip names the control and
its value. The charted points and contours are gold and never move.

| # | Control | Parameter (default) | What the viewer sees the line do |
|---|---|---|---|
| 1 | Flat triangles only | `--surface naive` | Break at every triangle edge |
| 2 | Vertex insertion, exact predicates | scheduler, `--sched-budget` (4096) | Lose its corners as the mesh gets room |
| 3 | Elastic solve | `--tension-scale` (2.5), Smith & Wessel (1990) | Swing as tension is turned, then settle |
| 4 | Monotone slope across a contour, P1 | `--tension-fc-normal` (4), `--tension-navier-contours` | Stop bulging past the charted contour |
| 5 | Shore profile, P2/P10 | `--tension-adaptive-power` (p from 1.0 to 1.7) | Move toward the shore side |
| 6 | Headland and bay, P3 | `--tension-curv-gain` (−0.5) | Close up off the headland, spread in the bay |
| 7 | Smoothing along the strike, P8 | `--tension-aniso` (1), Merwade (2006) | Stop leaking across the channel |
| 8 | Channel bed | channel axes and beds, #255, #258 | Turn up the channel where the shelf was |
| 9 | Source isobaths as curves, #231 | experimental, display only; original vertices exact | The charted line lose its corners while its vertices stay put |
| 10 | Quay wall, P4, #264 | `WALL` break edge | Run up to the wall at full depth instead of fanning away from it |
| 11 | Slicing | `--densify-interval` (1 m), `--densify-max-depth` (50 m) | Multiply: one line per step |

Parameters and defaults: [the flag audit](../../docs/PARAM_FLAG_AUDIT.md) and `leadline params --json`; the rules:
[geomorphology principles](../../docs/GEOMORPH_PRINCIPLES.md). Before a shot is made, its script reads the default
from `leadline params --json`; a control whose off and on states do not move the line on the chosen frame gets
another frame, not a bigger number. The frames are found by [#310](../../backlog/new/310_frame_where_controls_move_the_isobath.md).

**The frame.** One `PLAN` frame with a `SECTION` inset through one marker, held for the whole film. Controls 5 and 6
need a shore with a headland and a bay; control 8 needs the channel of US5LMOEE. The place is chosen at gate 2 so
that one frame serves as many controls as possible; each change of place is labelled.

## 0 · 00:00–00:12 · A line that is not on the chart

**Covers.** G1, DATA

**Picture.** `PLAN`. Two charted contours in gold with their soundings. Between them one bright line, and a marker
on it. The `SECTION` inset shows the same marker on the profile.

**Voice.**

> This line is not on the chart. We computed it. Here is everything that decides where it runs.

**On screen.** NOAA ENC · charted contour (gold) · computed contour.

## 1 · 00:12–00:32 · The mesh

**Covers.** G1, DATA

**Picture.** Controls 1 and 2. The triangles between the charted points appear; the line runs straight across each
and turns at each edge. Vertices are inserted one at a time on real intermediate states; only the faces around each
are redrawn. `CLOSE` once: a vertex almost on a gold edge, the orientation test with its real coordinates and exact
sign.

**Voice.**

> Start with flat triangles between the charted points. The line breaks at every edge. Add vertices where the mesh is
> too coarse. Which side of an edge a point lies on is computed exactly. No rounding decides the topology. The gold
> never moves.

**Chips.** `surface naive` → insertion · exact orientation, Shewchuk (1997).

## 2 · 00:32–00:52 · The elastic sheet

**Covers.** S1, LIT, DATA

**Picture.** Control 3. Five seconds of the accepted four-point shot as an inset: four gold points, the sheet
between them settling. Then the main frame: the tension chip counts up and the line moves with it; the section
inset shows the profile tightening.

**Voice.**

> Now the free vertices settle like an elastic sheet. Tension is the first control. With none, the sheet overshoots
> between the contours. More tension pulls it taut. Watch the line as we turn it.

**Chips.** `tension-scale` 0 → 2.5 · Smith & Wessel (1990).

## 3 · 00:52–01:35 · Five rules of the seabed

**Covers.** P1, P2, P3, P8, L6, LIT, DATA

**Picture.** Controls 4 to 7 and the pit rule, about eight seconds each, each off → on with the camera locked and the previous line
left as a thin ghost.

1. P1: the section inset shows a bump between two contours flatten into a slope that only goes down.
2. P2/P10: the line shifts toward the shore; the profile is steep near the shore and flat offshore.
3. P3: the lines crowd off the headland and spread in the bay.
4. P8: across a channel the lines stop bleeding from bank to bank and run along it.
5. L6: with no charted depth inside, the pit the sheet dug below its neighbours disappears.

**Voice.**

> Five rules come from how a seabed is shaped. One: between two contours the slope keeps its direction. Two: a shore
> profile is steep near the land and flat offshore. Three: steep off a headland, gentle in a bay. Four: smooth along
> a channel, never across it. Five: no pit where nothing was sounded. Each moves the line.

**Chips.** `tension-fc-normal 4` · `tension-adaptive-power` · `tension-curv-gain −0.5` · `tension-aniso 1` · Fritsch & Carlson (1980) ·
Dean (1991) · Munk & Traylor (1947) · Merwade, Maidment & Goff (2006).

## 4 · 01:35–01:53 · The channel bed

**Covers.** P6, L1, DATA

**Picture.** Control 8, on the channel of US5LMOEE, labelled. `SECTION` along the channel with the marker: the
shelf, then the bed. In `PLAN` the line that crossed the channel now turns up it.

**Voice.**

> A channel needs more than smoothing. The engine finds its axis and carries the bed between soundings. At this
> marker the depth goes from three point six to five point one metres. The line now turns up the channel.

**Chips.** Channel axis, Thibault & Gold (2000), drawn as a line · 3.6 m → 5.1 m at one position.

## 5 · 01:53–02:08 · The charted line itself

**Covers.** SRC, DATA

**Picture.** Control 9. `CLOSE` on a bend of a gold charted contour. Its vertices are marked. The straight segments
between them give way to a curve through the same vertices; the vertices do not move. The computed line beside it
loses the corner it had copied.

**Voice.**

> The chart stores a contour as points joined by straight segments. The cartographer drew a smooth line. We can draw
> the curve through the same points. Every charted vertex stays exact. The corner was never in the seabed.

**Chips.** Source isobath as a curve · experimental, display only · #231.

## 6 · 02:08–02:23 · The quay

**Covers.** G6, DATA

**Picture.** Control 10. `SECTION` square to a quay, the marker 2 m from the wall. Without the wall rule the bottom
ramps up to the quay. With it the wall is vertical and the full depth stands right against it. `OBLIQUE`: the wall as
a vertical face. Use the matched pair of #264; do not frame isobaths at real quays until #311 is done.

**Voice.**

> A quay is a wall, and smoothing must stop at it. Without that rule the bottom ramps up to the berth. With it the
> wall is vertical. Full depth stands right against it.

**Chips.** Quay wall as a break edge · depth at 2 m from the wall, before and after, read from the #264 report.

## 7 · 02:23–02:35 · The cut

**Covers.** S2, DATA

**Picture.** Control 11. `OBLIQUE`, stop. A level plane passes through the surface and leaves the line. The step chip
changes and more planes leave more lines. Tilt back to the `PLAN` frame.

**Voice.**

> The line itself is a level cut through the surface. One product control sets the step between cuts.

**Chips.** `densify-interval` 1 m.

## 8 · 02:35–02:46 · All off, all on

**Covers.** FINE, CRED, DATA, METHODS, NOAI

**Picture.** The frame of scene 0, locked. Everything off: the broken line. Everything on: the final line. Twice.
The gold does not move. Credits over the last state.

Before the closing card: the sheet of squares, every method as a small drawing with its source.

**Voice.**

> Same chart. Every charted point exact. Every other line is a decision you just watched. Published methods only, and
> no AI inside.

**Credits.** [NOAA ENC](https://www.charts.noaa.gov/ENCs/ENCs.shtml) ·
[Shewchuk (1997)](https://people.eecs.berkeley.edu/~jrs/jrspapers.html) ·
[Smith & Wessel (1990)](https://doi.org/10.1190/1.1442837) · Merwade, Maidment & Goff (2006) · Fritsch & Carlson (1980) ·
Dean (1991) · Munk & Traylor (1947) · Thibault & Gold (2000).
