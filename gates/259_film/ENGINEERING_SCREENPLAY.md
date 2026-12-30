# Between the Lines — Engineering

**English screenplay, about 1:45, in metres; Chinese subtitles.** Gate 1 of [the film rules](../../docs/FILM.md);
premise in [PREMISE.md](PREMISE.md). The film stays with one faulty section and the two matched model states of
[#303](../../backlog/completed/303_channel_surface_remaining_folds.md). Question: can the mesh follow a channel while
every charted point and depth stays exact?

**Numbers.** At one position on the channel of US5LMOEE: 3.6 m on the first triangulation, 5.1 m on the reconstructed
surface. Both are read from the two exports by the shot script.

**The marker.** One gold marker at that position, in every scene, on the section, the plan and the relief.

## 1 · 00:00–00:17 · Open on the defect

**Picture.** `SECTION` through the channel: a shelf where the bed should be, the marker on it. A small `PLAN` inset
carries the same marker. Move to `CLOSE` on the first triangulation at the marker and stop. The few long edges that
bridge the channel light up.

**Voice.**

> This shelf should not be here. It appears in a first reconstruction of a charted channel. Our engine takes charted
> depths and contours and builds a seabed. Joining the charted points is only where it starts.

**On screen.** NOAA ENC US5LMOEE · first triangulation · 3.6 m at the marker.

## 2 · 00:17–00:43 · What the engine may change

**Picture.** `PLAN` at the marker. The charted edges and points turn gold before the voice names them. New vertices
appear one at a time; after each, only the faces around it are redrawn. Use the real intermediate states. The gold
does not move. Then `CLOSE` on one inserted vertex that lies almost on a gold edge: an inset shows the orientation
test for that vertex and that edge with their real coordinates and its exact sign.

**Voice.**

> The gold edges and points come from the chart. They never move. The engine adds vertices between them, one at a
> time. After each, it rebuilds only the nearby triangles. Which side of an edge a point lies on is computed exactly.
> No rounding decides the topology.

**On screen.** Chart constraint · added vertex · exact orientation, Shewchuk (1997).

## 3 · 00:43–01:05 · Geometry first, then depths

**Picture.** Five seconds of the accepted four-point shot as a labelled inset: four gold points fixed, the surface
between them settling. Back to the `SECTION` of scene 1 on the same camera. The channel sides light up; the free
vertices settle into the bed. The first profile stays as a thin line. The marker lights before the number appears.

**Voice.**

> A new vertex is a place where the shape can change. Its depth comes from a solve under the chart's constraints. The
> channel's sides tell the solve which way the bed runs. At the same marker the depth is now five point one metres.

**On screen.** Same section, same position · 5.1 m. Tensioned surface: Smith & Wessel (1990).

## 4 · 01:05–01:26 · From the surface to a contour

**Picture.** From the section to `OBLIQUE` on the reconstructed bed, stop. A level plane passes through it and leaves
its trace. Tilt to `PLAN` with the trace kept: the computed contour lies between the charted ones, in its own line
style.

**Voice.**

> Cut the surface with a level plane. The cut is a contour at that depth. In plan it lies between the charted
> contours. Follow it back into the section to see where it came from.

**On screen.** Charted contour · computed contour.

## 5 · 01:26–01:45 · The same frame again

**Picture.** The `SECTION` of scene 1, camera locked, both profiles, the gold anchors. Only the model state
switches, twice. Credits over the last state.

**Voice.**

> Same chart, same camera, same marker. Three point six metres before, five point one after. The charted depths did
> not move. The surface between them did.

**Credits.** [NOAA ENC](https://www.charts.noaa.gov/ENCs/ENCs.shtml) US5LMOEE · matched exports of #303 ·
[Shewchuk (1997)](https://people.eecs.berkeley.edu/~jrs/jrspapers.html) ·
[Smith & Wessel (1990)](https://doi.org/10.1190/1.1442837) · advisory reconstruction, not for navigation.
