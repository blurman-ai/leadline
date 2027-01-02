# 323 — The film material names code and defaults that the product does not use

- Stage: showcase
- Module: film tools, docs
- Complexity: quick_win
- Filed and started: 2027-01-02, from the findings of the ZCode session on #259
- Touches: `tools/film/methods.py`, `docs/PARAM_FLAG_AUDIT.md`, `tools/isobath_corners.cpp` (usage text only)

An engineer who checks the film against the code must find what the film says.

## What is wrong

1. **The sheet of methods.** The square "Edge flips, Lawson 1977" points to `LiveCdt::insert`, `legalizeEdge`. The product surface is
   built by `delaunayConstrained`: Bowyer–Watson insertion (`buildDelaunay` in `src/cdt.cpp`), then the charted lines. `LiveCdt` serves the
   scheduler and the lab relaxation.
2. **The other fourteen squares** have not been checked the same way. One is visibly old: "Smooth crossing" names the branch `t/259-kink`.
3. **The flag audit.** `docs/PARAM_FLAG_AUDIT.md` is of 2026-12-21. A note at its top lists what changed; the tables still hold the old
   defaults and lack the rows `--tension-channel-beds`, `--tension-limit-extrema`, `--tension-curved`.
4. **`isobath_corners`** accepts `--naive`, and its usage text does not say so.
5. **`build/release/leadline` in the main clone** is of 2026-12-15 and prints old defaults (`--tension-scale` 2.5; the source says 2).

## Done when

- [ ] The square shows insertion with its cavity: a new point, the circles of the triangles around it, the triangles whose circle holds the
      point, the new fan. Name and source: Bowyer 1981, Watson 1981. The circles are computed from the drawn points. References as in
      `DECISIONS.md`. Same size, colours and type as the other squares; the label fits (`methods.py` stops if not).
- [ ] For each of the fifteen squares the named file and function exist on `master` and are reached by the product with its default
      settings. The result is a table in this ticket: square, call path, verdict. A square that fails is corrected, or listed here with a
      question if the right method is not clear.
- [ ] `methods.py still` gives the sheet; it was looked at in full size. The image goes to `gates/323_methods_sheet/` (ignored by git).
- [ ] Every default and row in the flag audit equals `leadline params --json` of a fresh build, compared by a command whose output is in this
      ticket. The note at the top says what the tables now show.
- [ ] The usage text of `isobath_corners` names `--naive`; the output of a run with it on a fixture chart is in this ticket.
- [ ] `build/release` in the main clone is rebuilt without touching its sources, and prints `--tension-scale` 2.
- [ ] `scripts/check.sh` is green.

## Not in this ticket

The finished navigation film is not rendered again: the author decides that. The screenplays, the surface and its defaults are not changed.
