# 272 — The axis of a wide channel runs beside the trough

**Status:** parked 2026-12-26 as a debt; nothing is in the product. Branch `t/272-axis-follows-the-trough`. Measurements: `backlog/claude/272/LEDGER.md`.

## What is wrong

The axis of a channel is the middle between its banks. In a wide channel with several soundings across, a run of soundings off the middle can agree on deeper water. On US3EC08M near (23709,153222) the axis
is at 12–14 m and the soundings 2–3 km to the east say 28–35 m. The surface shows separate holes there instead of one trough.

## Limits

- A narrow channel with few soundings stays as it is, with its bed in the middle (user's decision, #265 is deferred).
- No constant per chart. Depths are computed, never held fixed. The axis does not cross an isobath to shallower water.

## Done when

- One stray deep sounding does not move the axis; a run that agrees does. The line is continuous, has no teeth, and does not jump between two troughs.
- Soundings hidden in pieces along the channel, from before the axis is chosen, are told no worse. The control with sides drawn at random is reported beside the result.
- The surface along the trough is continuous between soundings; maps before and after.
- On survey H13685 the share of places that are too deep does not grow.
- The bed (#258) and the lines of #118 use the same axis.

## Result, 2026-12-26

- **The fault is real.** On US3EC08M a run of deep soundings lies beside the axis along 79 km of 596 (28 km by chance).
- **Tried:** the axis as a least-cost path in channel coordinates, one for nested channels, moved only where mirrored sections do not explain the gain (5 % false ones between channels), the bed no deeper than the lesser of its two neighbours.
- **Without the last two rules** hidden soundings beside the axis are told better (US3EC08M 7.33 -> 5.24 m), but the surface is too deep there more often (14 -> 36 %).
- **With them** the share does not grow for certain, and nor is the gain certain (8.08 -> 7.50 m, interval of the change -1.46 to +0.17). Survey H13685: no axis moves, the surface is the same.
- **Why:** between two soundings of a trough the bottom varies by many metres. Their straight line is too deep at 47 % of the hidden places on US3EC08M. The chart does not hold what is missing.

## Reopen when

A denser source tells the bottom between the soundings, or the axis is wanted for the lines of #118 alone. That needs the path and the test of significance in C++, several minutes on a large chart as written, and `ChannelNet` and the bed
would then follow different axes.
