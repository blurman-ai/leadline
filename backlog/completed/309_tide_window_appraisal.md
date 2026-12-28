# 309 — Water level and tidal window in the route appraisal

- Stage: 5
- Module: ROUTING
- Complexity: medium
- Filed: 2026-12-29 (author)
- Started: 2026-12-29
- Closed: 2026-12-29; gate image and place accepted by the author the same day
- Relates: #173 (route appraisal), #284 (confidence in Go), #259 (film scene), [the pain](../../docs/MARKET_PAIN_AND_USERS.md)

## Why

In tidal ports the charted depth is often below what a vessel needs, yet at the right tide there is water enough.
A chart depth band cannot say when: the whole band is one value. A surface can. Today `leadline route` appraises at
chart datum only (`clearance = depth − draft − UKC`, `src/routing/passability_types.h`).

## Change needed

1. **Water level.** The appraisal and the route take a height of water above chart datum. The seabed does not move;
   only the clearance changes. All three modes (raw chart, naive, advisory) take the same level, so they can be
   compared.
2. **Tidal window.** Given a tide curve for a place (time, height) and a start and end point, report the times at
   which a route exists, apart for "Go only" and "Go or Caution", and the least clearance on it.

Decide the CLI and file formats yourself. Use a published rule for the clearance and cite it in `DECISIONS.md`.
Tide heights come from a public prediction source; its vertical datum must be the datum of the chart, and the output
names both. A made-up curve is allowed only in tests and is labelled synthetic.

## Done when

- [x] Tests: zero level reproduces today's result exactly; a higher level never turns Go into NoGo; the window of a
      synthetic curve matches the hand-computed one.
- [x] One real chart with real public tide predictions: a table of windows for the three modes, and a place where
      the raw chart band gives no window while the surface gives one.
- [x] A gate image of that place at two water levels with confidence visible, in `gates/`.
- [x] `leadline params --json` and the README of the route command name the new controls.

Squat, waves and currents are out of scope: they stay inside the UKC margin the user gives.

## Result

`leadline route` takes `--water-level`, and `--tide` with `--chart-datum`. Use, output and curve format:
[docs/ROUTE.md](../../docs/ROUTE.md). Decision and sources: DECISIONS 2026-12-29 (#309).

**The place for the film (#259): Cooper River above Charleston, chart US5SC1LO.** At (2100, 5305) m in the frame of the
chart, 32.9727 N 79.9175 W, the 9.1 m contour breaks for about 300 m. The chart says 5.4 to 9.1 m there. The surface says
7.71 m; the nearest soundings in the lane are 9.5 and 8.8 m. There is no way round inside the river.

Passage from (1022, 2707) to (2613, 6368), draught 7.5 m, margin 1 m. NOAA predictions for station 8664022, 1 to 31
January 2027, highest water 1.69 m. Chart (`SDAT` 12) and curve are both on MLLW.

| Mode | Faces allowed | Water level needed | Windows | Open in the month |
|---|---|---:|---:|---:|
| raw chart | Go only, and Go or Caution | +3.10 m | 0 | 0 h |
| naive | Go only, and Go or Caution | +3.10 m | 0 | 0 h |
| Leadline surface | Go only | no way at any level | 0 | 0 h |
| Leadline surface | Go or Caution | +0.79 m | 60 | 366 h |

A window lasts 4.6 to 7.3 h, and the least clearance beyond the margin is 0.90 m at best. First one: 1 January
05:55 to 12:13 UTC, highest water 1.36 m at 09:12, clearance 0.57 m.

The contrast holds for any draught plus margin from 7.1 to 9.4 m: the band never opens, the surface does.

**What it does not show.** Confidence at the deciding place is 0.09, so the route is Caution and never Go. The station is
down the river from the passage; the tide there may differ in time and height. The place has not been checked against a
survey, and no ship traffic was looked up.

**Looked at and left out.** Tongass Narrows, west channel (US5KTNHD): the band blocks it, but the chart gives 18.2 m
round the other side of the island. Kennebec entrance (US5ME1IO, station 8417177 1 km away): with 11.5 m needed the band
opens never and the surface 61 times, but the band misses by 0.2 m only.

## Reproduce

US5SC1LO, edition 3 of 2025-08-26, is converted with `tools/enc_to_chart.py`.

```sh
python3 tools/fetch_tide.py 8664022 20270101 20270131 data/tide309/cooper_river_2027-01.tide
for level in 0 1.36; do
  leadline route data/demo259/cand/US5SC1LO.chart data/tide309/cooper/level_$level --from 1022 2707 --to 2613 6368 \
    --draft 7.5 --ukc 1 --water-level $level --tide data/tide309/cooper_river_2027-01.tide --chart-datum MLLW
done
python3 tools/plot_tide.py --low data/tide309/cooper/level_0 --high data/tide309/cooper/level_1.36 \
  --tide data/tide309/cooper_river_2027-01.tide --chart data/demo259/cand/US5SC1LO.chart --box 750 2550 2950 6550 \
  --place "Cooper River, SC (US5SC1LO)" --out gates/309_tide_window.png
```

Tests: `tests/tide_window_test.cpp`; they fail with the sign of the level, the confidence rule or the rounding of a
window turned round.
