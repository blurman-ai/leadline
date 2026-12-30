# 259 — gates

The order and the meaning of the gates: [docs/FILM.md](../../docs/FILM.md). A gate is passed when the author's yes
stands here with its date.

| # | Gate | File | State |
|---|---|---|---|
| 0 | Premise | [PREMISE.md](PREMISE.md) | Rewritten 2026-12-30 on the author's direction: problems and answers; what moves an isobath. Waits for the author. |
| 1 | Screenplay | [Navigation](NAVIGATION_SCREENPLAY.md), [Engineering](ENGINEERING_SCREENPLAY.md) | Revised 2026-12-30. Waits for gate 0, then for the author. |
| 2 | Style frame | `favorite-*-titled.png`, `rudyerd-*-titled.png` (ignored by git), scripts in [tools/film](../../tools/film/README.md) | Draft shown 2026-12-30: Favorite Channel and Rudyerd Bay, closed and open. 2026-12-31: the author finds the quality normal and asked for the route on the seabed, then for straight legs as ships sail; both done. The program is not a route planner, so the drawn line gave way to real cruise ship tracks from AIS, as the author asked; on the author's yes the same track also crosses the closed frame. Waits for the yes. |
| 3 | Style module | `tools/film/style.py` | Not started. |
| 4 | Storyboard | `storyboard_navigation.jpg`, `storyboard_engineering.jpg` | Not started. |
| 5 | Animatic | — | Not started. |
| 6 | Motion and final render | — | Not started. |

## What exists from before the gates

Renders and scripts in `data/film259_*` and the stills in `gates/259_navigation_cut/` are material. The cut of
2026-12-29 in `data/film259_directors_cut/*.mp4` follows the earlier eleven-scene script. Its shots use five places and
several palettes written into each script, so none of them is a style frame.

## Open before gate 2

- Chapter 2 is Favorite Channel, US4AK5RJ. Before its still, check the US5 cells that cover part of the route:
  [#312](../../backlog/new/312_strait_closed_by_a_wide_band.md).
- The terminal shot (`data/film259_cinematic/port`, run `nexans`, own `track.json`) and the tide shot
  (run `cooper_18ft`) use different runs. One run must feed both. Check that the end of the `cooper_18ft` passage,
  (2613, 6368), is the terminal the label names; otherwise rerun to the terminal or change the label.
- "Ships go here every day" is not checked for this place (#259, the tide scene). The screenplay does not say it.
- Chapter 1 needs computed contours every metre at the bend and the no-go drawn from the surface. Check that the
  surface there is clean enough to show; if not, say so before the style frame.
- The engineering film needs one frame where as many of the eleven controls as possible visibly move the line:
  [#310](../../backlog/new/310_frame_where_controls_move_the_isobath.md).
