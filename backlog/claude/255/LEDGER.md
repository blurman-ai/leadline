# 255 — ledger

Mode: single-model investigation by the author of the change (Claude Opus 5.6). A different model reviews it. Checks made here are
self-review.

## 2026-12-24 — conditions of the gap count, written before the run

**Question.** Is the AU5HIN01 river one case or a class: how much charted channel lies between two isobaths of one level (or two arms
of one) with deeper soundings between them, and how much of it does the #238 detector report?

**Sample.** 27 ENC cells of `data/enc/crossband` (`trench_80` is synthetic and is left out).
Closed until the detector is frozen: every third cell of the alphabetic list without AU5HIN01, chosen before any count:
AU439145, GR3CFQQK, GR5QQK08, JP34NC8G, JP54MOND, NO3B1208, NO5E1209, US5BALAD.
Other project work has seen these cells (#238, #251), so they are closed for this ticket, not blind.

**Instrument A, reaches.** For every charted level L the #119 reach search runs on the isobath edges of L plus coast, quays and land.
A reach counts when each bank consists of L edges for at least half of its length. Rules of #119 unchanged (flare 90, branch ratio 3,
fork ratio 0.5, minimum length 4 details); elongation at least 2.5 (`minCorridorElongation`).
Evidence: chart soundings strictly inside the ring, by exact side test. Deeper than L, shallower than L, equal to L (neutral).
Class: deeper only = channel, shallower only = ridge, both = mixed, none = unknown.

**Instrument B, rays, independent of A.** From every sounding cast 36 lines. The first isobath, coast or land edge on each side is taken.
The sounding lies between two isobaths of one level when on its shortest such line both hits have one level L and the sounding is
deeper than L. No triangulation, no reaches. Instrument A must contain most of these soundings, else A misses channels.

**#238 baseline.** `channel_axes_bench` on the whole chart with its default grid step. A reach is *reported* when axis length inside its
ring is at least half of the reach length, *touched* when it is above zero.

**Expected.** If AU5HIN01 is a single case, the reported share of channel length is high elsewhere. If it is a class, it is low on
several charts from different producers. Reaches full of soundings are expected to be reported more often than sparse ones.

Nested levels count the same water once per level, so totals are given per level and as the union (shallowest level only).

## 2026-12-24 — gap count, 19 open charts

Replay: `scratch/255/` (count, rays, `summ.py`, `more.py`; ignored by git). One line of library code was needed first: `ShoreEdge::bothSides`,
because #119 calls the inside of a closed line without land unknown.

| Channel reaches (deeper soundings only, elongation >= 2.5) | n | reported by #238 | length | length reported | untouched |
|---|---|---|---|---|---|
| all | 199 | 130 (65 %) | 929 km | 80 % | 51 |
| without US3EC08M | 119 | 77 (64 %) | 199 km | 75 % | 32 |
| mean width below 100 m | 48 | 20 (41 %) | 23 km | 50 % | 23 |
| 100-500 m | 72 | 52 (72 %) | 126 km | 72 % | 13 |
| 500 m and more | 79 | 58 (73 %) | 780 km | 82 % | 15 |

- The length is counted once per level, so nested levels repeat water. The union promised in the conditions was not computed.
- 12 of the 18 charts with such a reach have one that #238 does not report. AU5HIN01 is a class, but not the usual case: most charted
  channel length is already reported. The class is narrow channels, where half is missed, as the bead mechanism predicts.
- A further 279 km hold deeper and shallower soundings, 351 km only shallower ones (ridges), 138 km none.
- Instrument B did not work as the check it was meant to be. 50 % of its 8741 deep soundings lie in counted reaches, but the pictures show the rest mostly
  in open basins that happen to have the same isobath on two sides. "Between two isobaths" without a length along them is not a channel. The 50 % is no
  miss rate. B stays useful only for finding places to look at.
- AU5HIN01: the unchanged #119 reach rules, given the 0 m isobaths, return the river as one reach, 2956 m long and 55 m wide, 25 soundings deeper,
  none shallower. #238 covers 16 % of the channel length on this chart.

**Why #119 did not list the river.** (1) Its reach search sees coast, quays and land only; the river runs in the middle of a wide estuary between them.
(2) Its isobath corridor pairs whole lines end to end. The two 0 m chains end at (2808, 0) and (1890, 2412) on the open coast, so the mean distance of
their ends is over a kilometre while the banks are 55 m apart, and `corridorSeparationPasses` wants the two to agree within half. A pair that is
parallel for part of its length can never pass.

**Correction to the ticket.** The river is not open at its head. The north chain runs round a closed head at x = 0 and back along the south bank to
(140, 2125). The two ends 32 m apart are a break in the south bank. The reach ends there at (168, 2128) because the break counts as a fork.

## Method

Read in full: Dakowicz & Gold 2002 (ISPRS XXXIV-5/W3); Ai 2004 (ISPRS XXXV-B4, sections 1-3). Read in part: Guilbert & Zhang 2012 (ISPRS Annals I-2,
sections 1-3.2). Abstract or citing text only: Aumann, Ebner & Tang 1991; Tang 1992; Zhang & Guilbert 2011; Cronin 2000 (PE&RS 66(9), open contours); Favalli &
Pareschi 2004; Thibault & Gold 2000; Gold & Snoeyink 2001. Through the project digests: Prasad 2005; McAllister & Snoeyink 2000; Moretti & Orlandini 2008.

- Skeleton branches that separate points of the *same* contour are ridge and valley lines; those between different contours are not (Dakowicz & Gold).
  This is the same-level rule, and it keeps slopes out by construction.
- Two adjacent isobaths "at the same depth and the area in between is deeper" are a relation of its own on nautical charts (Guilbert & Zhang, there as the
  condition for merging two shoals). It is the same configuration as ours, read for the shoals and not for the channel.
- Ai tells valley from ridge by the side of the contour, and splits it with triangles that have three neighbours. #119 does the latter.
- A gap in a sampled curve is a curve edge when a circle through its ends holds neither Voronoi vertex (Gold & Snoeyink, as described by Dakowicz & Gold).
- Favalli & Pareschi define a flat region from one contour line, as far as the abstract and the project notes tell. Two chains are not covered.

**Our adaptation:** running the reach search per level on isobaths; soundings as the proof of the side; evidence per section; joining only loose ends of
isobaths by the crust test. No source was found that reads a channel from two *open* chains of one level.

### Additions after the first count (same day)

**DEST read** ([16]-[27] and Appendix B; Appendix A was not read). The skeleton starts at a vertex between two sides of *one* contour line; its left and right branch are both
followed from there along that line until a triangle without a contour side or a triangle that reaches another height ([19], [69]). A closed line is treated in
[21]. A flat strip between two *separate* chains has no such start and is not covered. Reading a strip of that kind is our adaptation.

**Breaks.** The crust test named above was built and dropped: at the AU5HIN01 break both ends curl outward for 8 m, and the curl itself is the nearest vertex. The rule
now is the usual one for broken contours, distance and direction of the ends (Arrighi & Soille 1999; Pouderoux & Spinello 2007; both abstract or citing text
only): each end is the nearest loose end of the other, both lines point at each other within 45 degrees measured over one break length, and the link meets no
charted line. With it the AU5HIN01 river is one pair from its closed head to the sea: 3079 m, 26 deeper soundings, one constructed link of 29 m.

**The 279 km with both kinds of soundings** came from asking for soundings anywhere inside the ring. Coves behind the banks and closed isobaths inside the pair are not
its water. Asked per section on the course of the pair, 31 pairs (99 km) remain: 84.7 km deeper, 4.0 km shallower, 10.2 km contradictory.

## 2026-12-24 — walls: conditions written before the run

Requirement of the project author: coast and isobath on both sides are the typical signs of the sloping walls of a channel.

**Search.** At level L the walls are the shores and every isobath of level L or shallower. Water between two walls is a channel where the chart's depths on its course
are deeper than L: then both walls go down into it, whatever they are made of. Level 0 is always searched, a coast being at 0 m. The isobath of L
hides the shallower ones and the coast behind it, so these are met only where the chart draws no L line. Water between a coast and a deeper isobath is
shallower than that isobath and drops out. Two banks of different kind or level without a deeper depth between them are a slope and are not reported.
The polarity of #119 votes with DEPARE and is therefore not used.

**One channel.** A pair nested in a channel of a shallower level belongs to that channel and adds a wall to it. Counts are of outermost channels.

**Classes, by bank.** Isobath or shore when at least 90 % of the bank is that, else changing. Rows: isobath-isobath (the earlier class), shore-isobath,
any bank changing, shore-shore. The earlier table stays as it is.

**Compact water.** A channel is at least 5 times as long as its mean width, the elongation at which the shape score of #119 saturates. From 2.5 to 5 it is
reported as compact, not as a channel. The number is a choice; sensitivity is to be shown.

**Reported by others.** #238: axis length inside the ring at least half the length, as before. #119: one of its corridors or reaches holds at least half
of the course and is at most twice as wide on average.

**Expected.** Most new length is shore-isobath and changing banks in harbours and rivers; #119 reports part of shore-shore. Risk: wide straits and roads.

## 2026-12-24 — walls: result on the 19 open charts

Two rules were added after looking at pictures, before the control set was opened. (1) A depth does not speak past a loose end of an isobath: harbour lines that stop in
the water had carried the deep side round to the shallow side. (2) Pairs that meet at a junction with no third pair go on into each other and are judged as one
channel; the constructed scene with a side pool had come out as two. (2) departs from the written conditions, which judged every pair alone.

| Outermost channels | n | km | #238 n / km | #119 n / km | neither n / km |
|---|---|---|---|---|---|
| all | 105 | 757 | 63 / 665 | 45 / 101 | 26 / 73 |
| isobath-isobath | 57 | 642 | 35 / 578 | 3 / 4 | 22 / 64 |
| shore-isobath | 1 | 0.2 | 0 / 0 | 0 / 0 | 1 / 0.2 |
| a bank that changes | 13 | 40 | 8 / 30 | 8 / 21 | 3 / 9 |
| shore-shore | 34 | 76 | 20 / 58 | 34 / 76 | 0 / 0 |
| all, without US3EC08M | 79 | 211 | 44 / 152 | 45 / 101 | 19 / 39 |
| narrower than 100 m | 31 | 28 | 8 / 11 | 14 / 12 | 14 / 10 |

These numbers do not compare with the first table: nested levels are one channel here and compact water is out.
Sections of channels: 640 km observed deeper, 112 km deeper by the neighbouring depths, 0.6 km shallower, 3.8 km contradictory. Compact water: 156 groups, 333 km.

**The minimum elongation has no natural value.** Outermost groups at 3 / 4 / 5 / 6 / 8: 160 / 116 / 92 / 70 / 47. The count falls evenly, so 5 is a convention.

**Pictures.** 32 of the 105 channels, evenly spaced by length and not chosen by eye. Four are no channels: a dock (RU5NTL01 1), a harbour basin (JP54NC8H 18), a cove
(GR4APP12 51), water between separate shoals (US3EC08M 76). Three are doubtful: US5BALAF 10, RU5NTL01 34, US3EC08M 106.

**Mixed pairs.** The longest 16 were looked at. Most are channels whose contradiction comes from one depth near an end (US3EC08M 168 and 52, RU5NTL01 10, AU5HAS01 14 and 17,
JP44MONC 12 and 24). Wide water that is no channel: JP54NC8J 7 and 10, JP44MONC 13, GR4APP12 9. US3EC08M 73 cannot be decided.

## 2026-12-24 — control set opened

Detector frozen at commit 3834812. No rule is changed after this line on the strength of these charts. Expected: about the same share of false channels
(one in eight, up to one in five with the doubtful ones), `neither` mostly narrow isobath-isobath, no crash.

### Result on the control set

No rule was changed. All eight charts finished, no crash.

| Outermost channels | n | km | #238 n / km | #119 n / km | neither n / km |
|---|---|---|---|---|---|
| all | 293 | 1780 | 176 / 1374 | 92 / 752 | 75 / 227 |
| isobath-isobath | 206 | 1073 | 130 / 848 | 16 / 105 | 71 / 214 |
| a bank that changes | 15 | 92 | 10 / 80 | 5 / 37 | 4 / 12 |
| shore-shore | 72 | 614 | 36 / 446 | 71 / 610 | 0 / 0 |
| of these, not in the first count | 80 | 634 | 40 / 458 | 73 / 614 | 4 / 8 |
| narrower than 100 m | 62 | 58 | 20 / 13 | 15 / 5 | 31 / 43 |

By chart: NO3B1208 156, AU439145 68, NO5E1209 38, JP34NC8G 13, GR3CFQQK 7, GR5QQK08 5, US5BALAD 5, JP54MOND 1. There is no shore-isobath channel here.
NO3B1208 alone is 156 channels and 1332 km; the rows are mostly this chart. On AU439145 38 of 68 channels (82 of 220 km) are reported by neither tool.
Sections: 1417 km observed deeper, 362 km implied, none shallower or contradictory. Compact water: 351 groups, 942 km.
Outermost groups at minimum elongation 3 / 4 / 5 / 6 / 8: 424 / 308 / 246 / 203 / 132. Again no natural value.

**Pictures.** 56 of the 293: 32 from the six smaller charts, then 12 each from AU439145 and NO3B1208, evenly spaced by length. Eight are no channels: NO5E1209 216 and 223,
GR3CFQQK 61 and 85, JP34NC8G 123, NO3B1208 657, 794 and 816 (basins with arms). About six are doubtful, among them AU439145 8 and NO3B1208 1156. One in seven is false,
one in four with the doubtful ones: a little worse than expected. Judged by the author of the detector alone. The usual cause is a basin with narrow arms, whose summed
length passes the elongation test.

**Time.** Detection alone took 827 s on NO3B1208, 328 s on AU439145 and 139 s on the next slowest, with other work on the machine. The time goes into the #119 triangulation,
repeated per level and island scale. This is too slow for a default run.

### Checks

`embayment_probe` output is byte-identical before and after on AU5HIN01, GR4APP12 and RU5NTL01. `leadline densify` against base e3b3ea3 on AU5HIN01, US5BALAF and RU5NTL01
differs only in the `git_describe` stamp. `scripts/check.sh`: GREEN.

## 2026-12-24 — review by SWE 2.1: merge after fixes

- Two evidence rules had no test that needed them: removing the cut at a loose isobath end, or the closed isobaths, broke none of 770 tests. Two scenes from the
  review added; each removal now breaks exactly its own scene.
- **Known limit of the measures.** `lengthM`, `meanWidthM` and `elongation` describe the course; `ring` also holds the coves and side arms. The area of the ring is 1.14 times
  length x width in the middle of NO3B1208 and up to 2.6 times in a constructed spiral basin. A basin with arms collects bank length without the width of its
  water, so its elongation comes out too high: this is how most false channels pass.
- **Open question, not solved:** no published test without a constant parts a closed deep basin with arms from a channel; compartment kinds of #119 do not either.
- Second look at pictures, 32 channels, seed stated: 20 channels, 7 not, 5 doubtful. That is 22 % false, more than the 12 of 88 found by the author, on a small sample.
- Speed: within one level the island scales insert the same edges 7.8 times on average; building coarse to fine would save at most that. Not done.
- Missing for #118 and #258: middle line with stations, end points with their role, the source of each bank piece.
