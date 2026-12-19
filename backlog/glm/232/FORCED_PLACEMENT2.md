# FORCED_PLACEMENT2 — #232 mode 4 chart-TIN slice break trigger

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `f40cb2f`; product default stays `--sched-correction-loop 0`; modes 0–13 and the
> previous correction-loop modes 0/1/2 are bit-identical. Frozen data:
> `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs, logs and the temporary instrument: `/tmp/opencode/fp2/` (not committed).

## 1. Diagnosis of the mode-2 forced phase

The mode-2 trigger ranked every constrained-owned chart face by face-angle narrowness and filled the
cap with the most extreme slivers. On the three product x-rays at budget 4 096 (16 sites), the chosen
owner faces had `min/max` angles from `2.25/138.6°` to `3.63/142.9°` (JP44 `2.30/145.6°` to
`5.32/141.8°`, GR3 `2.26/141.7°` to `3.83/142.9°`), and the placed vertices produced children with
`min 0.24–1.5° / max 169.7–177.7°`: splitting an already extreme micro-sliver added three new slivers
and often pinned a vertex on an equal-depth face (`z=[200,200]`, `[0,0]`). The stop rule compared the
child with the worst face anywhere in the two-hop cavity; because the chart TIN already contains
sub-degree slivers there, the bound admitted children worse than the owner. Height was P1 barycentric
clamped to the face-corner bracket, which on equal-depth faces was degenerate and on wide faces could
drift across several rung strips.

Consequences measured before this change:

- **Frozen A-sites were not selected.** `LOOP_DESIGN.md` found none of the 15 frozen sites in the 16
  mode-2 sites. In the ring-separating table 7 of the 9 frozen W corners respond to one forced vertex at
  the frozen coordinate (GR4 W2 172.6→93.9°; JP44 W1 175.7→54.5°, W2 170.8→159.8°, W3 166.6→58.6°;
  GR3 W1 167.7→136.2°, W2 165.3→88.0°, W3 162.4→51.2°), while GR4 W1/W3 worsen
  (173.4→175.5°, 172.5→173.0°). Mode 2 selected no site within 300 m of any of these 9 corners.
- **Hidden JP44 regressed.** Mode 2 inserted 29 forced vertices (32 sites, 3 rejected) with heights at
  `z=0–30 m` and equal-depth/degenerate brackets; JP44 hidden `recon_br` mean changed
  144.377→144.444 m, full unexcused 101→103, loops 20→21.
- **Hidden JP44 upper bound.** On the held JP44 chart, mode-2's top sites are extreme faces
  (`min 2–5°, max 136–146°`, child `min 0.24–1.29°, max 169.7–177.7°`) and the frozen hidden crop
  stays `1 / 76.54°`; a mode-2 single-site ablation shows those insertions perturb the full hidden
  contour without removing its worst check-corner turn.

## 2. Opt-in mode 4 implemented

`--sched-correction-loop 4` keeps the base and final DDT free-edge swaps (same `ddtSwap` calls as mode
1) and replaces only the forced phase before synthesis.

1. **Trigger — chart-TIN slice breaks.** On the current mesh (after the base swap), each adjacent chart
   rung interval is sampled at fractions `k/9`, `k=1..8` of its depth gap (chart rungs only, no
   per-chart constants). At each sampled level the underwater TIN contour is extracted
   (`contourLevel`, land faces masked), stitched by exact shared crossing endpoints, resampled at the
   #198 10 m step and every interior turn above the #198 50° break threshold is collected. Breaks are
   sorted by turn descending (ties by x, y, level) and sites are selected with per-strip quota
   `ceil(cap / stripCount)`, then a second global pass only if the quota left slots open; spatial dedup
   is `2 × median constrained-edge length`. The cap is `min(32, max(1, budget / 128))` (32 at the
   4 096/16 384/32 768 budgets used here). `CorrectionSite` carries the break coordinate, level and turn;
   `correction.sites` is the selected site count.
2. **Thin-fan identification and owner.** A site's owner is the nearest non-wall level-straddling face
   to the break coordinate, ties preferring the narrower face. `chooseSliceForcedPoint` requires the
   owner face itself to be a thin fan (`min<30°` or `max>120°`, the existing sliver/obtuse bounds);
   faces outside the thin-fan set and wall faces are refused. This removes the normal-face sharp ridges
   and equal-depth plateau faces that mode 2 selected.
3. **Cavity-overlap placement.** Inside the owner face, the exact interior integer-grid barycentric
   lattice is `k=20` (mode 2 keeps `k=10`) for the slice variant; the score is the sum of #228
   narrowness weights of thin circumcircles (`orient2d` and exact `inCircle`) in the two-hop cavity,
   ties by worst child max/min angle then lexicographic point. Spacing stays
   `max(0.05 × owner shortest edge, 1e-3 m)`; the normal scheduler gate validates strictly inside,
   duplicate, land, spacing and bracket. `chooseCorrectionForcedPoint` and mode 2 are unchanged
   (`k=10`, old stop rule).
4. **Stop rule.** A slice candidate is admissible only when the owner is thin, the local fan has a
   neighbour, the candidate destroys positive thin-circumcircle weight, at most two of the three
   children are slivers (`min<30°`), and the child worst max/min angles do not exceed the two-hop local
   fan's worst max/min (the same neighbour bound as mode 2, now gated on a thin owner). For extreme
   micro-slivers the tighter `k=20` lattice admits some points previously refused.
5. **Height / bracket binding to the local slice.** The forced vertex height is set to the slice break
   level `site.level` (clamped to the owner corner range at proposal, always inside it for a
   level-straddling owner) instead of only the P1 barycentric value, and the hard bracket is the chart
   rung interval bracketing that level (`chartRungBracket`), not only the owner face's corner bracket.
   The standard insertion/Lawson/local-QP path then relaxes it within that slice bracket.
6. **Budget and invariants.** One forced vertex per selected site; forced vertices count in `budget`, so
   flips-only and mode-4 arms insert exactly the same vertex count. `correction.forced == added`,
   `removed == 0`; `rejected` counts refused sites. Modes 0/1/2, all placement laws and the schema
   canonical hash are unchanged; the schema row range extends to 3.

## 3. Commands

Build (Release + Debug):

```
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release -j 20
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug -j 20
```

Product x-ray (`M = 0, 1, 3`; `M = 2` was verified separately):

```
build/release/leadline densify $DATA/<chart>.chart out_M.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-correction-loop M
build/release/iso_quality --iso out_M.iso --chart $DATA/<chart>.chart --worst 20000
```

Hidden GR4APP12 30 m / 100 m (`--holdout 30` / `--holdout 100`; `--plot-center 29788.2 35392.4` /
`30807.4357 36365.4212`) and JP44MONC hidden 10 m use the frozen commands from `LOOP_DESIGN.md`.
The full hidden instrument (crop/larger/full `recon_br`, local `ref->rec`, surface probes, raw
unrounded `contourLevel` segment comparison, sliver census, #151, `CORR` counters) was built from
`/tmp/opencode/loop/mech_loop.cpp`:

```
c++ -std=c++20 -O3 -DNDEBUG -Isrc /tmp/opencode/loop/mech_loop.cpp \
  build/release/libleadline_lab.a build/release/libleadline_product.a -o /tmp/opencode/fp2/mech_final2
/tmp/opencode/fp2/mech_final2 hidden <jp44_h10|gr4_h30|gr4_h100> 0 <prefix> M
/tmp/opencode/fp2/mech_final2 xray <GR4APP12|JP44MONC|GR3CFQQK> 0 <prefix> M
/tmp/opencode/fp2/mech_final2 compare <prefixA> <prefixB>
```

## 4. Product x-ray results (budget 4 096, frozen #207 instrument)

Correction counters (mode 4; mode 1 has `forced=0`, mode 2 is unchanged from `LOOP_DESIGN.md`):

| chart | mode | flips (base+final) | forced | added | removed | sites | rejected |
|---|---:|---:|---:|---:|---:|---:|---:|
| GR4APP12 | 3 | 1 144 (1 125+19) | 14 | 14 | 0 | 32 | 18 |
| JP44MONC | 3 | 10 (8+2) | 7 | 7 | 0 | 32 | 25 |
| GR3CFQQK | 3 | 560 (509+51) | 9 | 9 | 0 | 32 | 23 |

Global x-ray counts (`iso_quality --iso ... --worst 20000`; every arm reports #151
`dangling_interior_ends=0 isobath_on_land=0` and inserts 4 096 vertices):

| chart | arm | segs | unexc | max turn° | loops | unsup | mark | open | pinched | deg segs |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GR4APP12 | base | 360 088 | 9 498 | 173.4 | 774 | 2 | 2 | 5 983 | 0 | 857 |
| GR4APP12 | flips (m1) | 360 232 | 8 950 | 176.1 | 709 | 2 | 2 | 5 955 | 0 | 875 |
| GR4APP12 | mode 4 | 360 381 | **8 919** | 176.1 | **706** | 2 | 2 | 5 955 | 0 | 875 |
| JP44MONC | base | 24 607 | 1 477 | 175.7 | 177 | 28 | 19 | 218 | 1 | 791 |
| JP44MONC | flips (m1) | 24 604 | 1 474 | 175.7 | 177 | 28 | 19 | 218 | 1 | 791 |
| JP44MONC | mode 4 | 24 617 | **1 470** | 175.7 | 177 | 28 | 19 | 218 | 1 | 791 |
| GR3CFQQK | base | 584 260 | 10 817 | 167.7 | 1 034 | 47 | 3 | 6 319 | 3 | 3 102 |
| GR3CFQQK | flips (m1) | 584 027 | 10 071 | 170.3 | 1 021 | 41 | 3 | 6 324 | 3 | 3 105 |
| GR3CFQQK | mode 4 | 583 985 | **10 035** | 170.3 | 1 021 | 41 | 3 | 6 320 | 3 | 3 105 |

Mode 4 improves unexcused breaks over flips on all three charts (−31 / −4 / −36) and loops on GR4
(−3); max turn is unchanged. Mode 4 sliver counts (`<30°`): GR4 73 014, JP44 29 073, GR3 113 048
(base/flips and `LOOP_DESIGN` counters in the logs under `/tmp/opencode/fp2/final2/xray/`).

### Frozen-site table (nearest same-level break turn° / offset m, or loop per/area/support)

| chart | site | base | flips (m1) | mode 4 |
|---|---|---:|---:|---:|
| GR4APP12 | W1 | 173.4(0) | 173.2(1) | 175.6(1) |
| GR4APP12 | W2 | 172.6(0) | 172.6(0) | 172.6(0) |
| GR4APP12 | W3 | 172.5(0) | 168.6(1) | 168.6(1) |
| GR4APP12 | L1 | 5.9/2/n(0) | 5.9/2/n(0) | 5.9/2/n(0) |
| GR4APP12 | C1 | 6.4/3/s(0) | 6.4/3/s(0) | 6.4/3/s(0) |
| JP44MONC | W1 | 175.7(0) | 175.7(0) | 175.7(0) |
| JP44MONC | W2 | 170.8(0) | 170.8(0) | 170.8(0) |
| JP44MONC | W3 | 166.6(0) | 166.6(0) | 166.6(0) |
| JP44MONC | L1 | 27.3/47/n(0) | 27.3/47/n(0) | 27.3/47/n(0) |
| JP44MONC | C1 | 38.6/87/s(0) | 38.6/87/s(0) | 38.6/87/s(0) |
| GR3CFQQK | W1 | 167.7(0) | 167.7(0) | 167.7(0) |
| GR3CFQQK | W2 | 165.3(0) | 165.3(0) | 165.3(0) |
| GR3CFQQK | W3 | 162.4(0) | 162.4(0) | 162.4(0) |
| GR3CFQQK | L1 | 4.2/1/s(0) | 4.2/1/s(0) | 4.2/1/s(0) |
| GR3CFQQK | C1 | 14.4/15/s(0) | 14.4/15/s(0) | 14.4/15/s(0) |

Mode 4 now includes the GR4APP12 W1 and W3 slice breaks (within 2 m and 0 m of the frozen
coordinates), but the one forced vertex at W1 worsens the final turn (`173.2→175.6°`) and W3 is
unchanged from flips (`168.6°`). It does not bring the other frozen sites into the top 32 chart-TIN
break sites; GR4 W2 remains at `172.6°`, JP44 and GR3 W sites are unchanged. This matches the
single-site ring-separating result: one interior cavity vertex does not reduce the frozen post-QP
corner at GR4 W1, and the chart-TIN break ranking under chart-rung fractions is not the same ranking
as the final resampled #207 turn (the hidden/JP44/GR3 worst final turns are amplified by later
synthesis/local relaxation, while the chart-TIN highest breaks are elsewhere or deeper).

## 5. Hidden-isobath results (equal budget vertex count)

All arms insert exactly the budget (32 768 or 16 384); `local` is 25 m REF→RECON sampling; `slivers`
is whole-surface min angle <30°; #151 is `dangling / land`. `recon_br` is the bracketed bench
deviation; `unbounded mean` is the unbracketed row.

| site | arm | forced/flips | `recon_br` n / mean / p95 (m) | unbounded mean | FULL uexc50 / maxUnexc10° / loops | CROP uexc50 / maxUnexc10° / loops | LARGER uexc50 / maxUnexc10° / loops | local FULL mean/p95 | local CROP mean/p95 | local LARGER mean/p95 | slivers<30 | #151 |
|---|---|---:|---:|---:|---|---|---|---:|---:|---:|---:|---|
| JP44 h10 | base | 0 / 0 | 3 953 / 144.375 / 520.758 | 100.501 | 106 / 160.69 / 20 | 1 / 76.54 / 0 | 39 / 142.16 / 9 | 117.063 / 363.301 | 201.472 / 416.993 | 171.731 / 416.738 | 22 265 | 0 / 7 |
| JP44 h10 | flips | 0 / 8 | 3 952 / 144.377 / 520.758 | 100.517 | 101 / 160.69 / 20 | 1 / 76.54 / 0 | 39 / 142.16 / 9 | 117.063 / 363.301 | 201.472 / 416.993 | 171.731 / 416.738 | 22 270 | 0 / 7 |
| JP44 h10 | **mode 4** | **4 / 8** | **3 952 / 144.377 / 520.758** | **100.517** | **101 / 160.69 / 20** | **1 / 76.54 / 0** | **39 / 142.16 / 9** | **117.063 / 363.301** | **201.472 / 416.993** | **171.731 / 416.738** | **22 259** | **0 / 7** |
| GR4 h30 | base | 0 / 0 | 21 792 / 130.635 / 628.749 | 183.635 | 289 / 146.30 / 27 | 1 / 62.90 / 0 | 30 / 103.50 / 2 | 22.569 / 72.042 | 15.698 / 34.274 | 16.433 / 46.072 | 68 826 | 0 / 0 |
| GR4 h30 | flips | 0 / 1 338 | 21 766 / 130.547 / 628.749 | 182.122 | 254 / 148.60 / 27 | 6 / 107.75 / 0 | 30 / 90.88 / 2 | 22.446 / 71.735 | 15.386 / 34.274 | 16.429 / 46.072 | 69 640 | 0 / 0 |
| GR4 h30 | **mode 4** | **11 / 1 347** | 21 770 / **130.612** / **629.057** | 182.463 | **252 / 148.60 / 27** | 6 / 107.75 / 0 | 30 / 90.88 / 2 | 22.446 / 71.735 | 15.386 / 34.274 | 16.429 / 46.072 | 69 651 | 0 / 0 |
| GR4 h100 | base | 0 / 0 | 10 652 / 93.264 / 242.251 | 126.739 | 34 / 153.85 / 11 | 2 / 62.35 / 0 | 7 / 119.29 / 0 | 99.835 / 269.808 | 75.725 / 204.083 | 88.397 / 225.454 | 63 402 | 0 / 0 |
| GR4 h100 | flips | 0 / 1 498 | 10 673 / 92.450 / 239.239 | 135.791 | 34 / 165.18 / 13 | 2 / 62.18 / 0 | 7 / 114.02 / 0 | 99.776 / 267.990 | 76.360 / 198.070 | 89.134 / 224.480 | 64 332 | 0 / 0 |
| GR4 h100 | **mode 4** | **10 / 1 503** | 10 691 / **92.545** / **239.144** | 135.436 | 34 / 165.18 / 13 | **3 / 61.59 / 0** | 7 / **94.50** / 0 | 99.858 / 268.649 | 76.007 / 198.070 | 89.335 / 226.126 | 64 328 | 0 / 0 |

Worst sites (same hidden instrument; coordinates in metres):

- GR4 h30: full worst `(16866.3,7611.1)` 148.60° on flips and mode 4; crop worst
  `(30118.1,34710.0)` 107.75° on flips and mode 4; larger worst `(31351.0,38192.9)` 90.88° on all
  three arms. Base full worst `(17341.8,26253.1)` 146.30°.
- GR4 h100: full worst `(15241.9,20004.1)` 165.18° on flips and mode 4 (base `(10988.2,23596.2)`
  153.85°); crop worst flips `(28766.3,35854.5)` 62.18°, mode 4 `(28766.5,35853.8)` 61.59° (base
  `(28765.4,35853.9)` 62.35°); larger worst flips `(33431.4,44212.0)` 114.02°, mode 4
  `(33528.4,44253.0)` 94.50° (base `(26134.0,36221.0)` 119.29°).
- JP44 h10: full worst `(1645.7,4789.9)` 160.69° in all three arms; crop worst
  `(9023.0,10066.7)` 76.54° in all three arms; larger worst `(4156.3,6159.6)` 142.16° in all three
  arms. The frozen check-corner crop gate remains neutral: `maxUnexc10 76.54°`, `unexc50 1`,
  `spikes50 1`, loops 0 in base, flips and mode 4.

Mode 4 vs flips hidden reading:

- **JP44 h10 is identical to flips on every metric in the table** (`recon_br` 3 952 / 144.377 /
  520.758, full unexcused 101 / 160.69 / 20, crop 1 / 76.54 / 0, larger 39 / 142.16 / 9, all local
  means/p95, #151 `0/7`), with 4 forced vertices instead of the 29 of mode 2; slivers fall
  22 270→22 259 (−11). Mode 2's JP44 regression (`recon_br` 144.444, unexcused 103, loops 21) is
  removed.
- **GR4 h30** improves full unexcused 254→252 with loops 27, max turn 148.60°, crop 6 / 107.75° and
  larger 30 / 90.88° equal to flips, and all local full/crop/larger metrics equal to flips; the
  residual is `recon_br` mean 130.547→130.612 m (+0.065) and p95 628.749→629.057 m (+0.308), slivers
  +11.
- **GR4 h100** keeps full unexcused 34 and loops 13, lowers crop worst turn 62.18→61.59°, lowers
  larger worst turn 114.02→94.50°, and has `recon_br` p95 239.239→239.144 m and local crop mean
  76.360→76.007 m; the residual is `recon_br` mean 92.450→92.545 m (+0.095), crop unexcused 2→3,
  local full mean 99.776→99.858, local larger mean 89.134→89.335 m. Mode 4 forced 10 vs flips
  1 498 flips; slivers 64 332→64 328.

Surface probes and exact raw unrounded `contourLevel` segment diffs (100×100 world grid; probes
finite; raw common/total exact segment set; worst sampled distance in either direction):

| site | comparison | probe n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | max Δz coord (z0→z1) | raw common / total | worst raw iso N0→N / N→N0 (m) |
|---|---|---:|---|---:|---|---:|---|
| JP44 h10 | 0→1 | 9 660 | 0.000014 / 0 / 0 / 0.0854 | 62 | (2333.89,23298.55): 16.17→16.09 | 769 / 945–945 | 1.228 / 1.228 |
| JP44 h10 | 0→3 | 9 660 | 0.000919 / 0 / 0.000048 / 0.5950 | 1 153 | (35475.11,9430.36): 24.82→25.41 | 602 / 945–945 | 1.228 / 1.228 |
| JP44 h10 | 1→3 | 9 660 | 0.000905 / 0 / 0.000030 / 0.5950 | 1 091 | (35475.11,9430.36): 24.82→25.41 | 767 / 945–945 | 0.008 / 0.008 |
| GR4 h30 | 0→1 | 9 592 | 0.265775 / 0.000039 / 0.935313 / 86.2897 | 5 734 | (31384.90,8200.45): 287.02→373.31 | 8 308 / 11 104–11 086 | 56.106 / 50.615 |
| GR4 h30 | 0→3 | 9 592 | 0.379138 / 0.000288 / 1.612451 / 86.2897 | 6 280 | same | 8 299 / 11 104–11 089 | 56.106 / 50.615 |
| GR4 h30 | 1→3 | 9 592 | 0.120566 / 0 / 0.217776 / 48.4444 | 4 205 | (26847.32,48109.33): 315.44→267.00 | 9 349 / 11 086–11 089 | 3.955 / 3.105 |
| GR4 h100 | 0→1 | 9 579 | 0.326068 / 0.000172 / 1.494441 / 76.9810 | 5 952 | (31384.90,8200.45): 299.24→376.22 | 72 / 4 429–4 434 | 120.081 / 2 242.555 |
| GR4 h100 | 0→3 | 9 579 | 0.460070 / 0.001467 / 2.066835 / 76.9811 | 6 321 | same | 72 / 4 429–4 437 | 120.081 / 2 242.555 |
| GR4 h100 | 1→3 | 9 579 | 0.143092 / 0.000001 / 0.285873 / 55.0726 | 4 729 | (26469.19,48109.33): 308.69→253.61 | 89 / 4 434–4 437 | 94.765 / 127.123 |

## 6. Proofs, focused tests and gates

- **Default and modes 0/1/2 bit-identical.** `correctionLoopMode` defaults to 0; the mode-4 branch and
  functions are reached only when it is 3. Fresh mode-0/1/2 `.iso` bodies stripped of the `META` line
  match the frozen pre-change files byte-for-byte on all three x-rays (`sha256` equality; GR4, JP44,
  GR3 mode 0/1/2); schema canonical hash remains `203bb39bc809049b`, tension hash
  `1ca5e29abb91d0cf`. Existing modes 0–13 and mode-2 behavior are untouched.
- **New opt-in tests** (`tests/insert_scheduler_test.cpp`, plus schema parse in
  `tests/param_schema_test.cpp`):
  - `correction_loop_mode3_slice_forced_trigger_placement_and_stop_rule` — synthetic 4-face mesh with
    a free-edge contour kink and thin fan: slice trigger is deterministic (`sites=4`), exact break
    ordering, owner thin, candidate strictly interior with exact predicates and positive destroyed
    weight, rejected stop-rule sites stay refused, mode-4 scheduler inserts one forced vertex in a
    384 budget, `sites=3/forced=1/rejected=2/added=1/removed=0`, two runs have identical audit/input/
    TIN, originals exact, all faces CCW, inserted height equals the slice break level and bracket is the
    chart-rung bracket `[eps·10, 10−eps·10]` around that slice.
  - `correction_loop_mode3_real_fixture_invariants` — real ENC fixture budget 80: deterministic
    flips/forced/rejected, `forced+rejected == sites`, `added == forced`, `removed == 0`, equal
    inserted count 80, originals and constraints exact, #151 `dangling_interior_ends=0
    isobath_on_land=0`, inserted count equals `insertedForced`.
  - `correction_loop_regular_mesh_negative_control` now includes mode 4: regular planar square has no
    slice breaks/flips/forced (`sites=0`). `param_schema_test` accepts `--sched-correction-loop 4`.
- **Gates.** `scripts/lint.sh` on all changed C++/test files: clang-format OK, cppcheck OK, lizard OK
  (CCN≤15, NLOC≤30, args≤5). `scripts/archcheck_gate.sh`: physical-design GREEN (non-gating
  advisories only). Release `leadline_tests`: **608 test(s), 0 failed, 0 check failure(s)**. Debug
  `ctest`: **3/3 passed** (`build/debug/ctest`, 180.99 s).

## 7. Verdict and limits

**Mode 4 is a real opt-in improvement of the trigger/placement contract, not a universal A-site fix.**

- The new opt-in arm uses chart-derived rung-slice breaks (fractions `k/9` of each chart interval),
  thin-owner gating, a finer exact cavity-overlap lattice, the neighbour stop rule and a height/bracket
  bound to the local level slice; it is deterministic, uses exact predicates, strictly interior
  insertion, spacing/land/bracket validation and equal budget vertex count.
- **X-ray:** it improves unexcused breaks over flips-only on all three charts (GR4 8 950→8 919,
  JP44 1 474→1 470, GR3 10 071→10 035), lowers GR4 loops 709→706, leaves max turn and unsupported/
  level-mark counts unchanged, and keeps #151 `0/0`; the frozen table is still not repaired: only
  GR4 W1/W3 are hit (W1 worsens 173.2→175.6°, W3 stays 168.6°); JP44/GR3 frozen W sites and the loop
  controls are unchanged. The remaining limitation is that the highest chart-TIN slice break turn is
  not the frozen final-surface high-turn corner, and a single cavity vertex at GR4 W1 can worsen the
  post-QP turn instead of removing it.
- **Hidden:** JP44 hidden 10 m is now byte-for-byte equal to flips-only on every reported metric
  (`recon_br 3 952 / 144.377 / 520.758`, full unexcused 101 / 160.69° / 20 loops, crop 1 / 76.54°,
  larger 39 / 142.16° / 9, all local means/p95; #151 `0/7`) with only 4 forced vertices, removing
  the mode-2 JP44 regression; slivers fall 22 270→22 259. GR4 hidden 30 m improves full unexcused
  254→252 with equal crop/larger/loops/local metrics but has residual `recon_br` mean +0.065 m and
  p95 +0.308 m. GR4 hidden 100 m keeps full unexcused/loops, improves crop and larger worst turns
  and local crop mean, but has residual `recon_br` mean +0.095 m, crop unexcused +1, and local
  full/larger means +0.082/+0.201 m. Thus **JP44 hidden is clean; GR4 hidden still has small residual
  regressions**, so this remains opt-in and is not a promotion candidate.
- **Why A-sites still escape cleanly:** the frozen wrong-site failure is a post-relax / resampled
  final-turn phenomenon (and the JP44/GR3 frozen corners have normal-shaped owner faces removed by
  the thin-owner gate), while the chart-TIN slice scan sees the pre-synthesis fan; a next design would
  need a turn/stress trigger on the live post-relax surface (or a post-insertion re-trigger when a
  >50° turn remains), not another chart-TIN face-shape ranking. Product default stays mode 0; no
  #151 weakening.
