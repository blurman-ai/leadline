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
