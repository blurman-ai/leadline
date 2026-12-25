# 257 — Confidence layer on the resulting map, green to red; flat bays always shown as uncertain

- Stage: 4
- Module: GEOMORPH / EXPORT / web client
- Complexity: medium
- Filed: 2026-12-24 (author)
- Started: 2026-12-25
- Relates: #171, #208 (confidence field), #253 (model layers), #254 (flat bays), #255 (channels), #118

## Author decisions (2026-12-24)

1. Computed depths are never held fixed, not on valley lines either. Only charted soundings and isobaths are fixed.
2. The resulting map gets a confidence layer of its own, from green (sure) to red (not sure).
3. Flat bays are shown as uncertain in any case, whatever method filled them.

## Why

In a bay without soundings the chart gives only the limits of the depth area. A monotone descent to the first sounding is an assumption, as much as a pit or a sill
would be. GR4APP12 bay 190 shows it: a line descending evenly to the 14.6 m sounding leaves a mean error of 4.3 m, because the real bottom drops to 10 m close to the
shore and stays there. The map has to say where it guesses.

## What exists

- `ConfidenceField` (`src/geomorph/confidence.h`): distance to charted data, strip width, ambiguity, departure from the plain TIN. In `.iso` v2 per segment
  and per vertex as `_CONFIDENCE`. The viewer shows it as opacity and hatching on the depth colours; there is no coloured layer.
- Suspected gap, to be measured first: the field is 1 on every charted line, coast included. Between two shores close together, or in a river between two 0 m isobaths,
  every point is near a line, so confidence may be high where no depth is known. And a surface that stays on the plain TIN (the false flat floor) is not lowered by
  the departure term at all.

## Work

1. Measure first: confidence of today in flat pockets (`isFlatFace`, compartments of #119), in the AU5HIN01 river between soundings, and in ordinary strips. Picture for each.
2. Literature before formulas: uncertainty of interpolated bathymetry (Amante & Eakins 2016 is cited already), zones of confidence in charting (CATZOC, S-57/S-101),
   display of uncertainty. Mark what is ours.
3. Tell the cases apart by their evidence, and keep the class with the number:
   - measured: at a sounding or a charted isobath;
   - bounded: between two charted isobaths of different level;
   - assumed: only limits known (flat pocket, bay without soundings, between the soundings of a channel, side branch of a valley line).
   "Near the coast" proves the coastline, not the depth beside it. Assumed areas never reach green.
4. Layer in the web client: switchable, own legend, green to red, on top of or instead of the depth colours; works together with isobaths. Red and green alone are not
   readable for everyone: vary lightness as well and keep the hatching for low values. Synthetic isobaths in assumed areas get their own line style.
5. Same values in the exports, so that the layer is not only a picture.

## Definition of Done

- [x] Flat pockets and bays without soundings are never green on any chart of the corpus (test on the class, not on a picture).
- [ ] Hidden soundings: the error grows from the green to the red class on charts not used for tuning. Red against the rest: yes. Green against amber: no (blind, 2026-12-26). Hiding by the corrected rule of #254 (no scored point
  left in the chart).
- [x] Constructed scenes: empty bay, bay with one sounding, narrow river between two 0 m isobaths, ordinary strip, sounding beside the coast.
- [ ] Pictures of GR4APP12 bay 190, AU5HIN01 river and one ordinary slope, looked at by the author.
- [x] No depth, vertex or isobath changes: geometry byte-identical with the layer on and off.
- [ ] `scripts/check.sh` green.

## Result (2026-12-26, awaiting review)

Decision: DECISIONS 2026-12-26 (#257). Measurements and commands: top section of `backlog/claude/257/LEDGER.md`. Names and columns in the outputs: `docs/CONFIDENCE_FORMATS.md`.
Red stands apart from the rest on hidden soundings of unseen charts; green and amber do not. Open for the author: two colours instead of three, and a map that is mostly red.

## Do NOT

No constant per chart. No claim of navigational accuracy: the colour says how well the chart supports the depth, not how safe the place is.
