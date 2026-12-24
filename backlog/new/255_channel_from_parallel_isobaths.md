# 255 — A channel drawn by two parallel isobaths: detect it and give it one continuous bed

- Stage: 4 product surface (geomorph / surface)
- Module: GEOMORPH / INTERPOLATE
- Complexity: hard (split below)
- Depends on: #118 (axis inside isobath-bounded water), #254 (line rule, edge swaps)
- Relates: #238 (source-supported axes), #119 (reaches), #251 (rejected river pits, `weakSoundings`), #252

## Question

Two isobaths of one level that run beside each other with deeper soundings between them are a charted channel. Why does
the project not report it as one, and how should its bed be rebuilt between the soundings?

## Evidence (AU5HIN01, measured 2026-12-24; coordinates = chart grid / META scale)

- Two separate 0 m chains follow the river from about (140..170, 2120) to the sea (851 and 1375 vertices). They are not joined at the
  head: their ends (169.31, 2120.43) and (140.34, 2125.22) are about 30 m apart.
- `channel_axes_bench` (#238) on the whole chart reports only (1627,1542) -> (1694,1594) inside the river; with a 5 m grid nothing in the tiled run.
- Cause: #238 looks for troughs in the depths of the plain TIN. Between two soundings the triangles join bank to bank and lie at
  exactly 0 m. Along the channel centre 50 % of 499 samples are exactly 0 m, and the bed falls into 12 separate pools. The detector sees beads,
  not a channel. The pair of isobaths is not used as evidence on its own.
- #251 met the same beads as a string of false pits. The product draws them as separate closed isobaths.

## Work split

1. Published methods first: channel or valley from paired contours, flat region between two chains of one level (Favalli & Pareschi 2004
   define a flat region by one contour line; say how the case of two chains is covered, or mark it as our adaptation).
2. Detection on the TIN, no raster: water between two chains of the same level (or two arms of one chain) with deeper evidence between them. Shallower evidence
   means a ridge, none means unknown. Reuse the isobath-bounded water of #118.
3. Bed between soundings: the axis passes the soundings, its depths run along the length from one to the next. No new extremum; the
   bed between two soundings stays between their depths.
4. Hide every second sounding of real channels and compare; count separate closed isobaths along the channel before and after.
5. Feed #238 or its successor contract (#253) so that one object describes the channel.

## Definition of Done

- [ ] The AU5HIN01 river is one channel object from its head to the sea, with evidence class per section.
- [ ] Constructed scenes: straight and curved pair, pair open at the head, nested levels, side pool, ridge between two isobaths, open slope with two
  parallel isobaths of different level (must not be a channel).
- [ ] Bed between soundings measured on hidden soundings against the product and a control with the same points; worst places looked at.
- [ ] No default change without #161. `scripts/check.sh` green.

## Do NOT

No depth outside the range of the two neighbouring soundings, no per-chart constants, no DRGARE/FAIRWY as truth.
