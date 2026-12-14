# #207 gallery — whole-`.iso` x-ray of the product default (`tension`, d2f8651)

Images are gitignored (`.gitignore`: `/gates/**/*.png`); the case lists and the raw promer output next to
them are tracked. Regenerate with:

```sh
T=/home/localadm/projects/leadline/data-local/crossband_typed_194
for c in GR4APP12 JP44MONC GR3CFQQK; do
  ./build/debug/leadline densify $T/$c.chart /tmp/$c.iso 1.0 50
  ./build/lab/iso_quality --iso /tmp/$c.iso --chart $T/$c.chart --worst 5 \
      --gallery gates/207/$c --out gates/207/$c/promer.txt
  python3 tools/plot_product_audit.py gates/207/$c 500 50
done
```

(`iso_quality` is a lab executable: configure with `-DLEADLINE_BUILD_LABS=ON`.)

Each PNG is two panels of the same case: a 1x1 km window (what the 8x8 km headline hides) and a 100 m
zoom. Grey = the chart's own contours (labelled by level), dots with numbers = chart soundings, red = the
audited product level, thin dark grey = the product levels either side of it, filled red = an unsupported
ring. Case rows come from `<cell>_rings.tsv` / `<cell>_breaks.tsv`.

## Counts (default product, interval 1.0 m, cap 50 m)

| cell | levels | segments | unexcused breaks | max unexc turn | closed loops | unsupported | level_mark | <100 m | <300 m | <1000 m |
|---|---|---|---|---|---|---|---|---|---|---|
| GR4APP12 | 43 | 361791 | 7024 / 8057 | 175.9 deg | 699 | 9 | 2 | 113 | 298 | 527 |
| JP44MONC | 25 | 38456 | 723 / 970 | 180.0 deg | 208 | 68 | 29 | 19 | 59 | 126 |
| GR3CFQQK | 42 | 590673 | 6360 / 7415 | 175.6 deg | 989 | 42 | 5 | 40 | 146 | 515 |

Unsupported-loop census (`<100 / <300 / <1000 m`): GR4APP12 4 / 8 / 9, JP44MONC 8 / 24 / 46,
GR3CFQQK 2 / 9 / 18.

## What the pictures show

Rings — the surface drawing a closed isobath where the chart records nothing:

- `GR4APP12/ring_unsupported_l17_27678_7848.png` — 5.9 m perimeter, 2 m2, at 17 m around a 16.9 m mark that
  sits 1 m inside it and 18 m from the charted 20 m contour. The level line has to leave and re-enter to
  close this loop; the chart says nothing beyond one depth quantum. This is the smallest form of the
  overshoot class the ticket named.
- `GR4APP12/ring_unsupported_l47_34716_53661.png` — 64 m perimeter, 272 m2, invented mid-slope 47 m
  inside the charted 50 m contour; nearest mark 257 m away (39 m; then 54 and 62 m). Nothing in the chart
  puts depth past 47 m inside this diamond.
- `GR4APP12/ring_unsupported_l8_33850_50560.png` — 153 m perimeter, 1484 m2, level 8, no chart content
  inside; the nearest charted 10 m contour passes 99 m outside it.
- `JP44MONC/ring_unsupported_l13_41076_24822.png` — 47 m perimeter, 132 m2, level 13 in an empty corner of
  the cell: the 10 m contour is 478 m away and the marks (12.3 / 12.6 / 12.8) are 306 / 459 / 474 m away,
  all outside.
- `GR4APP12/ring_smallest_l36_15528_4723.png` and `ring_smallest_l37_15528_4723.png` — one 35 m mark at
  the centre of four concentric rings at 36, 37, 38 and 39 m, of 6.4 / 12.8 / 19.3 / 25.7 m perimeter and
  3 / 12 / 28 / 50 m2: 4 m of relief stacked inside a 26 m box. Each ring is "supported" by the mark (its
  depth is 1-4 m away from the level), which is why the size census and the support verdict must be read
  together.
- `GR3CFQQK/ring_unsupported_l14_40327_55454.png` — 6.3 m perimeter, 3 m2, level 14 around a 13.9 m mark
  0.3 m away: the same overshoot at the small end on a third cell.

Breaks — turns of the measured line that no source break explains:

- `GR4APP12/break_worst_l19_16506_8217.png` — 174.0 deg at 76 m from a 66.6 m source reach: the 19 m line
  folds into a needle and comes back. Unresolved by the #199 rule even at its generous side.
- `GR3CFQQK/break_worst_l44_86820_98278.png` — 175.6 deg foldback of the 44 m line into a 40 m needle that
  doubles back on itself, 2 km from any 37/50 m source site (reach 37 m). A sliver, not an inherited
  corner.
- `JP44MONC/break_worst_l8_3204_15235.png` — 180.0 deg, the measured line reversing direction exactly;
  nearest 2/10 m source break 5.8 km away (reach 1550 m).

## How to read a verdict

`support=contour` — the chart draws a contour inside the loop, so the loop sits on charted relief; the
question of whether that relief is on the right side of the level belongs to the bracket invariant, not
here. `support=sounding` — a mark inside differs from the level by more than the chart's 0.1 m depth
resolution. `support=none` — no chart data inside at all, or every mark inside sits on the level
(`level_mark=1`): the loop is the surface's own invention.
