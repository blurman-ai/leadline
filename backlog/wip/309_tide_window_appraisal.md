# 309 — Water level and tidal window in the route appraisal

- Stage: 5
- Module: ROUTING
- Complexity: medium
- Filed: 2026-12-29 (author)
- Started: 2026-12-29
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

- [ ] Tests: zero level reproduces today's result exactly; a higher level never turns Go into NoGo; the window of a
      synthetic curve matches the hand-computed one.
- [ ] One real chart with real public tide predictions: a table of windows for the three modes, and a place where
      the raw chart band gives no window while the surface gives one.
- [ ] A gate image of that place at two water levels with confidence visible, in `gates/`.
- [ ] `leadline params --json` and the README of the route command name the new controls.

Squat, waves and currents are out of scope: they stay inside the UKC margin the user gives.
