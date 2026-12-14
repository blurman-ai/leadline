# 207 — Product `.iso` x-ray: closed-loop and unexcused-break audit over every level

- Stage: 4 instruments / objective
- Module: VALIDATE / tools
- Size: at most one agent-day
- Depends on: #198 (shape measurer), #199 (derived near of a source break), #171 (ISO2 writer)
- Blocks: nothing directly; it is the acceptance eye for the small-defect class #203/#204 work on
- Touches: `src/validate/iso_quality.{h,cpp}`, `tools/iso_quality.cpp`, `tools/plot_product_audit.py`, `tests/iso_quality_test.cpp`
- Filed: 2026-12-14
- Closed: 2026-12-14. Promer below; gallery `gates/207/`.

## Why

`gates/stage4_headline.png` is 8 x 8 km, so small inadequate places on the promoted `tension` default
(`d2f8651`) are invisible there. A quick pass over the whole `.iso` found, on `GR4APP12`, 699 closed
rings of which 298 are shorter than 300 m and 113 shorter than 100 m (smallest: 5.9 m perimeter).
`tools/iso_quality.cpp` could measure one hidden level of a `.plot` or a chart's own rungs, and could
not see false closed rings at all.

## What it does

`iso_quality --iso <file.iso> --chart <file.chart> [--worst N] [--gallery <dir>] [--out <report>]`

1. **Parse.** `ISO` / `ISO2` headers (`<version> <scale> <originX> <originY>`), `META` kept verbatim,
   `L <level> <count>` blocks, four geometry columns plus two confidence columns for ISO2. A short row or
   an unknown keyword is a parse failure, never a silently skipped block.
2. **Breaks per level.** Every level's own segments go through the #199 field built once from ALL chart
   rungs: `IsoStrip bracketStrip(level)` + `IsoBreakField::excuse`, giving `breaks`, `excused`,
   `unexcused`, `maxUnexcusedTurnDeg` and the worst break sites.
3. **Rings per level.** Segments are snapped into a node graph (`kRingJoinTolM` = 0.05 m, 3x3 cell probe),
   split into connected components, and each component is classified by shape: a 2-regular cycle becomes an
   `IsoRing` (ordered vertices, perimeter in metres, area, bbox); a component with a degree-1 end is
   `openComponents` (an isobath stopping at the chart/TIN/land boundary); anything else is
   `pinchedComponents` (two loops touching at one vertex). Both are counted per level so nothing is dropped
   silently.
4. **Ring support.** Each ring polygon is tested against the chart in world metres (uniform 500 m bucket
   index, even-odd ray cast):
   - `contour` — an original contour segment inside the ring;
   - `sounding` — a chart `SOUNDG` inside whose depth differs from the level by more than
     `kRingLevelMatchDepthM` = 0.1 m (S-57 depth resolution: a mark closer than that to the level IS the
     level, so it cannot be evidence of terrain past it);
   - `none` — no chart data inside: the ring is fabricated by the surface. `levelMarkLoops` counts the
     sub-case the ticket named: marks inside, and every one of them sits on the level (interpolation
     overshoot around a pinned mark).
5. **Census.** Per level and in total: `closed_loops`, `unsupported`, `level_mark`, and the `<100 / <300 /
   <1000 m` perimeter censuses for all loops and for unsupported ones.
6. **Ranking.** Worst unexcused breaks by |turn| desc, worst unsupported rings by perimeter asc (a 5.9 m
   loop is the ugliest), and the smallest loops whatever their support. `--gallery <dir>` writes
   `<cell>_{levels,breaks,rings}.tsv`; `tools/plot_product_audit.py <dir>` draws each case as a 1x1 km
   window plus a 100 m zoom (chart contours, chart soundings, audited product level, neighbouring product
   levels, ring polygon filled).

Only plotting lives in Python; every number above is computed in C++.

## Промер

Default product (`tension`, interval 1.0 m, cap 50 m) on the typed crossband corpus
`data-local/crossband_typed_194`, `leadline densify <chart> <out.iso> 1.0 50`, then
`iso_quality --iso <out.iso> --chart <chart> --worst 5 --gallery gates/207/<cell>`:

| cell | levels | segments | breaks | excused | unexcused | max unexc turn | closed loops | unsupported | level_mark | <100 m | <300 m | <1000 m | unsupported <100/<300/<1000 m |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| GR4APP12 | 43 | 361791 | 8057 | 1033 | 7024 | 175.9 deg | 699 | 9 | 2 | 113 | 298 | 527 | 4 / 8 / 9 |
| JP44MONC | 25 | 38456 | 970 | 247 | 723 | 180.0 deg | 208 | 68 | 29 | 19 | 59 | 126 | 8 / 24 / 46 |
| GR3CFQQK | 42 | 590673 | 7415 | 1055 | 6360 | 175.6 deg | 989 | 42 | 5 | 40 | 146 | 515 | 2 / 9 / 18 |

Ring assembly totals: `open` 5976 / 217 / 6310 and `pinched` 1 / 1 / 0; `degenerate_segs` (both endpoints
inside one snap cell, contracted) 693 / 582 / 1909. Audit wall time 1.97 s / 0.24 s / 3.18 s, peak RSS
39 / 12 / 62 MB.

The 113 / 298 loop counts on `GR4APP12` reproduce the numbers the ticket was filed with. The
`unsupported` column is the sharper axis and it splits in two: JP44MONC has 29 loops drawn around marks
that sit exactly on the level, GR4APP12 has almost none but 113 loops under 100 m that enclose a mark
0.1-0.3 m away from the level — geometrically consistent with the mark, still 1 m of relief squeezed into
a few metres of perimeter.

What the gallery shows (`gates/207/GALLERY.md`):

- `GR4APP12 ring_unsupported l17 per 5.9 m`: a 2 m2 triangle around a 16.9 m mark, 1 m from it and 18 m
  from the charted 20 m contour, audited at 17 m — the overshoot class in its smallest form.
- `GR4APP12 ring_unsupported l47 per 64 m`: a 272 m2 diamond invented in the middle of a broad slope,
  257 m from the nearest mark (39 m; the next are 54 and 62 m) and 47 m inside the charted 50 m contour.
- `JP44MONC ring_unsupported l13 per 47 m`: an isolated 132 m2 ring at 13 m; its 1x1 km window holds the
  10 m contour 478 m away and the marks 12.3 / 12.6 / 12.8 at 306 / 459 / 474 m outside the ring.
- `GR3CFQQK break l44 turn 175.6 deg`: the 44 m line folds into a 40 m needle that doubles back on itself,
  2 km from any 37/50 m source break — a sliver, not an inherited corner.
- `GR4APP12 break l19 turn 174 deg`: the same fold shape at 76 m from a 66 m source reach, so unexcused
  even by the generous side of the #199 rule.

## Decisions taken here (DECISIONS 2026-12-14)

- Support margin = the chart's depth resolution (0.1 m), not a level fraction: the question a ring answers
  is "does the chart put depth on the other side of L inside this loop", and 0.1 m is the finest the chart
  can say. A larger margin would silently excuse the 0.1-0.3 m overshoot rings that are the common case.
- A ring is `supported` by ANY original contour inside it, whatever its level: the chart records relief
  there. Whether that relief is on the correct side of L is the bracket invariant's job (#151/#199), not
  this x-ray's.
- `pinched`/`open`/`degenerate` are counted, not dropped: a check that silently discards the components it
  cannot classify would report `0` where the data says otherwise.

## Limits / open questions

- The `unexcused` share is 87 % on GR4APP12 (7024/8057). That is the #199 field speaking for the whole
  ladder at once, not a new finding: the rule excuses only breaks of the two rungs bracketing the level, and
  most measured breaks sit far from them. Judged level by level, the gate's population is unchanged.
- `GR4APP12` has only 9 unsupported loops but 113 under 100 m. The size census and the support verdict are
  two axes; neither alone is the acceptance bar. A 5.9 m ring around a mark 1.0 m away from the level is
  "supported" by the rule and still 1 m of relief in 2 m2 of water.
- Pinched components (one on GR4APP12, one on JP44MONC) are not decomposed into their two loops: the count
  says they exist, the geometry is not attributed.
- Support is read from `DEPCNT` and `SOUNDG` only, as the ticket specifies. A `DEPARE` depth area that
  brackets the level and holds no contour inside a ring would be evidence too; it is not consulted, so on a
  DEPARE-only cell the `unsupported` column would overstate. None of the three measured cells needs it
  (all carry `DEPCNT`).

## Tests

`tests/iso_quality_test.cpp`: ISO/ISO2 header+row parsing (v1 four columns, v2 six, short row rejected),
per-axis grid→world conversion, ring assembly (square closes, chain and tailed ring are `open`, figure-eight
is `pinched`), classification (sounding inside / mark exactly on the level / contour inside / nothing
inside / evidence outside ignored), and an end-to-end audit whose ring census, unsupported count and size
census are asserted.

## Files

- `src/validate/iso_quality.{h,cpp}` — `readIsoFile`, `isoWorldLevels`, `isoClosedRings`,
  `ChartWorldEvidence`, `auditProductIso`.
- `tools/iso_quality.cpp` — the `--iso` mode and the gallery TSVs.
- `tools/plot_product_audit.py` — plotting only.
- `tests/iso_quality_test.cpp` — four new cases.
