# 263: shape of the channel section and its shift in a bend — ledger

Question: (a) is a channel a trough where the product draws a wedge, (b) does the deepest place move to the outer bank of a bend.
It came from three sections of one river (H13770, ledger of 259). It is checked here on other places; the engine is not touched.

## Data and split (written 2026-12-25, before any of the new surveys was downloaded)

A place is taken when the soundings of the current ENC inside the survey do not come from this survey (`SORIND`, `SORDAT` of SOUNDG).
The isobaths of the ENC carry no source, so for them only the soundings beside them speak.
Left out for this reason, the chart is made from the survey: H12748, H13387, H13795, H13838, H13839, H14211, F00889. Left out: F00840 (no
soundings on the chart), H13532 (chart only to 1.8 m), H13803 (mixed recent sources), H14206 (18 GB), Mississippi H13188..96 (variable
resolution files, not read yet; a gap, because it is the textbook alluvial river).

| group | survey | place | chart, its soundings | role |
|---|---|---|---|---|
| tidal river | H13685, 2022-23 | Chester River, MD | US4MD1EE, 1999-2006 | working |
| tidal river | H13770, 2022-23 | Rappahannock River, VA | US5VA1WE, 2003 | **held out, but its error has been seen already** |
| tidal river | H13772, 2023 | Pamunkey and Mattaponi, VA | US4VA1DC, 2001 | held out |
| tidal river | H13780, 2023 | Savannah River and Delegal Creek, GA | US5GA1II, US5GA1JI, 2003 | working |
| tidal river | H13962, 2024 | Nanticoke and Wicomico, MD | US4MD1BE, US4MD1BF, 1993-2017 | held out |
| sand river, kept channel | H14216, 2025-26 | Columbia, Pigeon Bluff to Puget Island | US5PDXOK, OL, OM, 2013-2020 | working |
| sand river, kept channel | H14218, 2025-26 | Columbia, Abernathy to Coffin Rock | US5PDXNQ, NR, MS, MT, 2006-2019 | held out |
| dredged | F00880, 2023 | Neches River, TX | US5BPTBB, 2003 and 3 soundings of 2024 (DD-42471, origin unknown) | working |
| dredged | H13794, 2023 | Elk River, MD | US5BALFJ, EI, FI, 1999-2024 | held out |
| dredged | H14202, 2025 | Cooper River, SC | US5SC1LO, MO, 2001 and DD-42120 of 2025 | working |

Rule of the split: within a group sorted by number, in turn working and held out; H13770 is outside the turn. The held-out surveys are not
downloaded until the rule of 263 is in the engine.

## Rules of the measurement (written before the download)

- Walls: the two lines where the survey itself crosses a level L, the levels being those of the chart. For a place the level is the one that
  gives most sections; ties go to the deeper one. A section counts only if the survey reaches L on both sides and misses at most 5 %.
- Axis: longest path of the skeleton of the water deeper than L, smoothed over one width. Sections across it every half width.
- x = share of the width, h = (depth - L) / (greatest depth - L). Deepest place = middle of the part with h >= 0.9 (one highest node of a flat
  bottom means nothing). Fullness = mean of h: wedge 0.50, parabola 0.67, rectangle 1.
- Bend: radius R of the circle through three points of the axis 11 widths apart end to end (Merwade: 10..14 widths, one wavelength); the same with
  5 widths as a second look. Bend = R/W < 10.
- Compared with the greatest depth GIVEN from the survey, so only the shape is judged: wedge in the middle (what the product draws), wedge at
  the place of Merwade, parabola in the middle, Deutsch and Wang at the place of Merwade, beta section of Merwade, trapezoid 1:3.
- Merwade's formula is in metres for a river 60 m wide. Used as r = 60 R/W; this scaling is ours, not his.
- Error of a section: mean |h - model| and the share where the model is deeper than the survey by more than 1 m. Interval: resampling
  pieces of the river 10 widths long.
