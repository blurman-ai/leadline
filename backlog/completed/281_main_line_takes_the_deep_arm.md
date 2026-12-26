# 281 — The main line of a channel goes on into the deeper arm

- Stage: 4
- Module: GEOMORPH
- Complexity: medium
- Filed and closed: 2026-12-26 (branch `t/281-main-line-takes-the-deep-arm`), in the product by default
- Relates: #118, #255, #258, #272, #282, #283

## Defect

On US5AK1NB the line of the channel came along the south shore, turned across the basin, went up from 136 m to 18 m and round the island. No line led west to the entrance. The island is the second bank of the channel at 18.2 m, so its middle passes the island on both sides. The western basin lies between two parts of the first bank; #118 took such water for a cove, however long and deep.

## Rule

At a junction of the chordal axis (Prasad 1997) an arm between two parts of one bank is a way on if it is longer than its mouth is wide, as in #118. The main line goes on into the way with the deeper pass (Favalli & Pareschi 2004, DEST) and the others end on it (strokes, Wu, Yin & Li 2019). Ours:

- Both ways are followed for as long as the wider of the two mouths is wide. The pass is the least of the greatest depths across the water on that stretch.
- Passes that differ by less than 0.5 m + 1 % (CATZOC A1) are equal. Then:
  - where the rest of the channel has an open end the line stays in it, however long the arm is: an open end means that the channel goes on past what is known of it;
  - at the end of a channel, where the rest is no longer than wide, the line stays too: a corner is no way on;
  - otherwise the longer way is the main one, and an arm that comes to a place where the water goes on is longer than any closed way.
- An arm that does not take the main line over gets no line from this rule. It has the lines from heads of #118.

No constant is new. `channel_ways` gives the lines, `channel_middle` still gives the axis of the bed (#258): the surface is the same to the byte but for the build name in the header (5 charts).

## Result

27 charts against master:

| | before | after |
|---|---|---|
| charts with other lines | | 7 |
| channel lines | 1031 | 1052 |
| deeper arm left aside (`arm`, new check) | 15 | 14 |
| slope | 34 | 35 |
| dam | 199 | 197 |
| land, isobath, over, joins, overlap, cross | 0 | 0 |
| spot / beside | 1 / 14 | 1 / 14 |

US5AK1NB: `arm` 1 → 0, `beside` 0 → 1 where a branch comes in beside the pointed end of the arm.

The first count gave 43 channels with an arm deeper than the way taken. Channels lie inside each other, one per level: these are 34 different arms. A separate tool on the code of #118 counted them, from the deepest sounding of the arm against the median of the channel. By the rule above 9 of the 43 (6 of the 34 arms) change the line. In the others the chart tells no deeper pass over an equal length. In all 29 channels fork, those included.

`check_thalwegs.py --channels PAIRS` holds every channel line against the deeper water beside it and against the channel lines that join it. It shares no code with `src/`. Climbs of channel lines are told as a number and are no fault: 694 of 1052 go over a sill, because a channel joins pools and has no direction.

## Left

- 14 places on six charts, listed with the command in [the ledger](../claude/281/LEDGER.md). In 9 of them two channels found apart meet and the deeper one is called the branch: #283. In the other 5 there is deeper water beside the line, likely as in #272; two of the 14 were looked at on the map.
- `slope` on GR3CFQQK (69048, 96855): a line from a head now joins a nearer channel line and passes a slope, 29.0 > 20.1 m. The choice is that of #118; in #283.
- A channel line ends where one of its two banks ends. On US5AK1NB that is at (8023, 6588), about 700 m before the edge of the chart: the 18.2 m isobath of the south shore is cut off there at (8697, 6025) and that of the island turns north. The soundings of 140 m farther east have no second bank.
- On GR3CFQQK the line bends near (37700, 55470) and (57200, 98900), where it enters the pointed end of the 20 m isobath. The water is 20 m and deeper there, but the bend follows the shape of the isobath and no sounding.
- A line that ends on another channel line has rank 0 (its kind) and `joins` >= 0. A drawing that takes its width from the rank alone shows a branch as wide as the main line.
