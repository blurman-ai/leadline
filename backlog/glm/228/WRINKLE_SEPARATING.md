# WRINKLE_SEPARATING — #232 cheapest separating tests on the #207 x-ray

> Base commit `d4660b9`; product default stays placement law 0 and `--sched-post-loop-odt-iters` stays 0.
> Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs and temporary instrumentation: `/tmp/opencode/232wrinkle/` (not committed).
> All comparisons are variant against the mode-0 canonical + local-QP reference; no naive/off surface arm.

## 1. Frozen sites and selection rule

Sites were frozen from the baseline mode-0 x-ray logs (`iso_quality --iso ... --worst 20`, before any
variant was built or run). Per chart:

- `W1`: top unexcused break (highest |turn|).
- `W2`: next listed unexcused break at least 1 000 m from `W1` (second distinct region).
- `W3`: first listed break in a repeated cross-level cluster (same coordinate within 150 m on >= 3 levels in
  the top-20 list). GR4APP12 has the (33 573, 43 747) cluster on levels 46-49; GR3CFQQK has the
  (35 200, 49 550) cluster on levels 21-28. JP44MONC has no repeated top-20 cluster, so its fallback is the
  next listed break at least 1 000 m from `W1` and `W2` (third distinct region).
- `L1`: smallest closed loop of any support (first line of the baseline loop census).
- `C1` control: first sounding-supported closed loop at least 1 000 m from `W1`, `W2`, `W3`, `L1`
  (skipping `L1` itself and the GR3 cluster close to `W3`).

| chart | site | level (m) | world (x, y) | baseline case | baseline value |
|---|---|---:|---|---|---|
| GR4APP12 | W1 | 49 | (14630.1, 28916.6) | unexcused turn | 173.4° |
| GR4APP12 | W2 | 19 | (16506.3, 8217.3) | unexcused turn | 172.6° |
| GR4APP12 | W3 | 48 | (33573.0, 43747.4) | cluster turn (lvl 46-49) | 172.5° |
| GR4APP12 | L1 | 17 | (27678, 7848) | unsupported loop | per 5.9 m, area 2 m² |
| GR4APP12 | C1 | 36 | (15528, 4723) | sounding-supported loop | per 6.4 m, area 3 m² |
| JP44MONC | W1 | 8 | (39355.2, 25024.7) | unexcused turn | 175.7° |
| JP44MONC | W2 | 8 | (1622.7, 14305.2) | unexcused turn | 170.8° |
| JP44MONC | W3 | 14 | (799.0, 25916.4) | unexcused turn | 166.6° |
| JP44MONC | L1 | 8 | (2367, 4853) | unsupported loop | per 27.3 m, area 47 m² |
| JP44MONC | C1 | 3 | (2387, 27175) | sounding-supported loop | per 38.6 m, area 87 m² |
| GR3CFQQK | W1 | 38 | (72766.0, 32889.0) | unexcused turn | 167.7° |
| GR3CFQQK | W2 | 28 | (42855.7, 110796.5) | unexcused turn | 165.3° |
| GR3CFQQK | W3 | 22 | (35329.8, 49640.8) | cluster turn (lvl 21-28) | 162.4° |
| GR3CFQQK | L1 | 12 | (77, 63944) | sounding-supported loop | per 4.2 m, area 1 m² |
| GR3CFQQK | C1 | 28 | (26068, 12949) | sounding-supported loop | per 14.4 m, area 15 m² |

Baseline mode-0 totals reproduced the earlier #207 numbers exactly: GR4APP12 9 498 unexcused / 774 loops /
173.4° max; JP44MONC 1 477 / 177 / 175.7°; GR3CFQQK 10 817 / 1 034 / 167.7°. Site matching in the tables
below is the nearest same-level unexcused break within 300 m (offset in parentheses) or nearest same-level loop
within 400 m; `GONE` means no such break/loop in that window.

## 2. Code and commands

Opt-in only; defaults keep the frozen #216/#228 behaviour:

- `--sched-slope-weight W` (default 2.0): weight of the Fritsch-Carlson contour-normal penalty in the local
  and global QP slope term.
- `--sched-slope-target-mode M` (default 0): magnitude of the contour slope target: 0 steeper side (existing),
  1 harmonic mean, 2 shallow side, 3 arithmetic mean, 4 geometric mean; direction is unchanged.
- `--sched-post-loop-odt-iters N` (default 0): deterministic ODT relocation passes on free vertices only
  after the insertion loop; rebuilds the constrained CDT, keeps vertex count, originals and constraints.
- `build/release/wrinkle_lab flip <chart> <minGain> <out.iso> [alignWeight]`: runs the frozen mode-0 surface
  and applies the existing `ddtSwap` (ABN criterion, free edges only, exact convexity, sliver guard) to the
  final TIN; vertex count, constraints and depths unchanged.
- `build/release/wrinkle_lab forced <chart> <sites.tsv> <out.iso>`: runs the same mode-0 scheduler with a
  poll source that inserts one forced vertex per site. Owner face = nearest level-straddling face to the
  frozen coordinate, ties preferring the thinner face; point = grid point inside that face maximising the
  sum of `#228` narrowness weights (`obtuse excess + sharpness`) of local thin-face circumcircles containing
  it, dense barycentric lattice (n = 10), spacing = 5% of the owner face shortest edge; height = P1
  barycentric on the owner face, bracket = face corner depth range; the standard scheduler gate, local QP
  relaxation and #151 path run. The forced vertices are counted in the 4096 budget (`forced = 1` per single
  run, `forced = 5` in the combined run), so total inserted vertices stay 4 096.

Build:

```
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release -j 10
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug -j 10
```

Frozen baseline (all charts, `out.iso` per variant):

```
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 20000
```

Variant commands (append the flag to the same `leadline densify` line, or use `wrinkle_lab`):

```
--sched-slope-weight 0                      # slope_off (penalty disabled, still canonical + QP)
--sched-slope-target-mode 1|2|3|4           # slope_m1..m4
--sched-post-loop-odt-iters 1                # odt1
--sched-post-loop-height                     # order_post (one order-independent global QP relax)
build/release/wrinkle_lab flip $DATA/<chart>.chart 0.01 out.iso       # ddt001
build/release/wrinkle_lab flip $DATA/<chart>.chart 0.0  out.iso       # ddt000 (sensitivity)
build/release/wrinkle_lab forced $DATA/<chart>.chart sites.tsv out.iso # forced_all
build/release/wrinkle_lab forced $DATA/<chart>.chart one-site.tsv out.iso # forced_W1/W2/W3/L1/C1
```

## 3. Global x-ray results (mode-0 reference; all arms insert 4 096 vertices)

Every run reported `dangling_interior_ends=0 isobath_on_land=0`; all forced arms kept 4 096 vertices
(combined arms 5 forced + 4 091 synthesis; single-site arms 1 + 4 095).

| chart | variant | segs | unexc | max turn° | loops | unsup | mark | open | pinched | deg |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GR4APP12 | base | 360 088 | 9 498 | 173.4 | 774 | 2 | 2 | 5 983 | 0 | 857 |
| GR4APP12 | ddt001 (1 139 flips) | 360 232 | 8 950 | 176.1 | 709 | 2 | 2 | 5 955 | 0 | 875 |
| GR4APP12 | ddt000 (17 258 flips) | 360 044 | 8 783 | 175.8 | 706 | 2 | 2 | 5 944 | 0 | 873 |
| GR4APP12 | odt1 | 360 077 | 9 491 | 173.4 | 774 | 2 | 2 | 5 983 | 0 | 857 |
| GR4APP12 | forced_all | 360 174 | 9 488 | 175.5 | 774 | 2 | 2 | 5 983 | 0 | 857 |
| GR4APP12 | slope_off | 360 088 | 9 494 | 173.4 | 774 | 2 | 2 | 5 983 | 0 | 857 |
| GR4APP12 | slope_m1 | 360 088 | 9 495 | 173.4 | 774 | 2 | 2 | 5 983 | 0 | 857 |
| GR4APP12 | slope_m2 | 360 088 | 9 493 | 173.4 | 774 | 2 | 2 | 5 983 | 0 | 857 |
| GR4APP12 | slope_m3 | 360 088 | 9 493 | 173.4 | 774 | 2 | 2 | 5 983 | 0 | 857 |
| GR4APP12 | slope_m4 | 360 088 | 9 493 | 173.4 | 774 | 2 | 2 | 5 983 | 0 | 857 |
| GR4APP12 | order_post | 360 088 | 9 492 | 173.4 | 774 | 2 | 2 | 5 983 | 0 | 857 |
| JP44MONC | base | 24 607 | 1 477 | 175.7 | 177 | 28 | 19 | 218 | 1 | 791 |
| JP44MONC | ddt001 (10 flips) | 24 604 | 1 475 | 175.7 | 177 | 28 | 19 | 218 | 1 | 791 |
| JP44MONC | ddt000 (11 150 flips) | 24 604 | 1 314 | 173.5 | 168 | 28 | 19 | 216 | 1 | 806 |
| JP44MONC | odt1 | 24 112 | 1 485 | 174.6 | 175 | 27 | 19 | 224 | 1 | 754 |
| JP44MONC | forced_all | 24 598 | 1 458 | 164.3 | 175 | 27 | 19 | 218 | 1 | 791 |
| JP44MONC | slope_off | 24 458 | 1 421 | 170.8 | 174 | 24 | 19 | 217 | 1 | 772 |
| JP44MONC | slope_m1 | 24 443 | 1 422 | 172.3 | 173 | 24 | 19 | 217 | 1 | 778 |
| JP44MONC | slope_m2 | 24 409 | 1 407 | 174.7 | 173 | 24 | 19 | 218 | 1 | 779 |
| JP44MONC | slope_m3 | 24 226 | 1 425 | 170.8 | 173 | 25 | 19 | 215 | 1 | 759 |
| JP44MONC | slope_m4 | 24 178 | 1 446 | 170.8 | 172 | 24 | 19 | 217 | 1 | 756 |
| JP44MONC | order_post | 24 184 | 1 460 | 170.8 | 170 | 22 | 20 | 216 | 1 | 762 |
| GR3CFQQK | base | 584 260 | 10 817 | 167.7 | 1 034 | 47 | 3 | 6 319 | 3 | 3 102 |
| GR3CFQQK | ddt001 (550 flips) | 584 014 | 10 108 | 167.7 | 1 018 | 38 | 3 | 6 324 | 3 | 3 107 |
| GR3CFQQK | ddt000 (25 001 flips) | 583 489 | 9 610 | 166.8 | 1 048 | 38 | 3 | 6 348 | 3 | 3 122 |
| GR3CFQQK | odt1 | 583 110 | 10 703 | 165.6 | 1 034 | 38 | 3 | 6 355 | 3 | 2 962 |
| GR3CFQQK | forced_all | 584 373 | 10 773 | 177.5 | 1 043 | 48 | 3 | 6 319 | 3 | 3 107 |
| GR3CFQQK | slope_off | 582 783 | 10 619 | 174.2 | 1 010 | 28 | 3 | 6 318 | 2 | 3 074 |
| GR3CFQQK | slope_m1 | 582 462 | 10 715 | 165.3 | 1 014 | 29 | 3 | 6 319 | 2 | 3 061 |
| GR3CFQQK | slope_m2 | 582 340 | 10 686 | 175.5 | 1 010 | 26 | 3 | 6 320 | 2 | 3 039 |
| GR3CFQQK | slope_m3 | 583 488 | 10 739 | 171.5 | 1 020 | 35 | 3 | 6 314 | 3 | 3 062 |
| GR3CFQQK | slope_m4 | 582 673 | 10 670 | 174.2 | 1 012 | 29 | 3 | 6 318 | 2 | 3 061 |
| GR3CFQQK | order_post | 583 358 | 10 744 | 170.7 | 1 033 | 39 | 3 | 6 314 | 3 | 3 072 |

DDT global reading: the default `minGain=0.01`, `alignWeight=0` pass lowers unexcused breaks on all three
charts (−548 / −2 / −709) and lowers loops on GR4 and GR3 (−65 / −16); aggressive `minGain=0` lowers
unexcused further (−715 / −163 / −1 207) but on JP44/GR3 raises open components (218→216? JP44 open
218→216, pinched unchanged; degenerate segments 791→806; GR3 degenerate 3 102→3 122) and on GR3 increases
loops (1 034→1 048). ODT is mixed (−7 / +8 / −114). Forced_all lowers unexcused on JP44 and GR4
(−19 / −10) and GR3 (−44), improves JP44 max turn (175.7→164.3°), but worsens global max turn on GR4
(173.4→175.5°) and GR3 (167.7→177.5°, a new 177.5° corner at (42 429.5, 111 196.9) next to the forced W2
site), and raises GR3 loops (+9) and unsupported loops (+1). Slope variants move global counts by
−4…−2 on GR4, +70…−6 on JP44 (all modes lower unexcused vs base), +22…−198 on GR3, but change max turn and
create new worst sites; they are not a clean removal of the frozen wrinkles.

## 4. Per-site separating table

Cell = nearest same-level unexcused break turn (offset from frozen site) or loop `perimeter/area/support`
(offset); `GONE` = not present within 300 m (400 m for loops). `forced` single-site and `forced_all` agree
at every site (forced sites are far apart); the table shows `forced_all`, with single-site values identical.

| chart | site | base | ddt001 | ddt000 | odt1 | forced | slope_off | slope_m1 | slope_m2 | slope_m3 | slope_m4 | order_post |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| GR4APP12 | W1 | 173.4(0) | 173.2(1) | 173.2(1) | 173.4(0) | **175.5(0)** | 173.4(0) | 173.4(0) | 173.4(0) | 173.4(0) | 173.4(0) | 173.4(0) |
| GR4APP12 | W2 | 172.6(0) | 172.6(0) | 172.7(0) | 172.6(0) | **93.9(1)** | 172.6(0) | 172.6(0) | 172.6(0) | 172.6(0) | 172.6(0) | 172.6(0) |
| GR4APP12 | W3 | 172.5(0) | 168.6(1) | 169.1(1) | 172.5(0) | 173.0(0) | 172.5(0) | 172.5(0) | 172.5(0) | 172.5(0) | 172.5(0) | 172.5(0) |
| GR4APP12 | L1 | 5.9/2/n(0) | 5.9/2/n(0) | 7.6/4/n(1) | 5.9/2/n(0) | 7.5/3/n(0) | 5.9/2/n(0) | 5.9/2/n(0) | 5.9/2/n(0) | 5.9/2/n(0) | 5.9/2/n(0) | 5.9/2/n(0) |
| GR4APP12 | C1 | 6.4/3/s(0) | 6.4/3/s(0) | 6.4/3/s(0) | 6.4/3/s(0) | 10.3/6/s(1) | 6.4/3/s(0) | 6.4/3/s(0) | 6.4/3/s(0) | 6.4/3/s(0) | 6.4/3/s(0) | 6.4/3/s(0) |
| JP44MONC | W1 | 175.7(0) | 175.7(0) | 173.5(0) | 174.6(48) | **54.5(210)** | 169.7(59) | 169.7(15) | 174.7(23) | 168.1(10) | 149.5(12) | 169.1(24) |
| JP44MONC | W2 | 170.8(0) | 170.8(0) | 168.4(0) | 170.8(0) | **159.8(171)** | 170.8(0) | 170.8(0) | 170.8(0) | 170.8(0) | 170.8(0) | 170.8(0) |
| JP44MONC | W3 | 166.6(0) | 166.6(0) | 158.7(2) | 166.6(0) | **58.6(223)** | 166.6(0) | 166.6(0) | 166.6(0) | 166.6(0) | 166.6(0) | 166.6(0) |
| JP44MONC | L1 | 27.3/47/n(0) | 27.3/47/n(0) | 27.3/47/n(0) | 35.4/78/n(58) | **GONE** | GONE | GONE | GONE | GONE | GONE | GONE |
| JP44MONC | C1 | 38.6/87/s(0) | 38.6/87/s(0) | 45.3/125/s(2) | 44.5/123/s(2) | 35.5/75/s(1) | 38.6/87/s(0) | 38.6/87/s(0) | 38.6/87/s(0) | 38.6/87/s(0) | 38.6/87/s(0) | 38.6/87/s(0) |
| GR3CFQQK | W1 | 167.7(0) | 167.7(0) | 166.8(1) | 162.3(53) | **136.2(121)** | 171.4(69) | 62.5(187) | 60.7(187) | 171.5(76) | 174.2(180) | 53.2(57) |
| GR3CFQQK | W2 | 165.3(0) | 165.3(0) | 165.3(0) | 165.3(0) | **88.0(172)** | 165.3(0) | 165.3(0) | 165.3(0) | 165.3(0) | 165.3(0) | 165.3(0) |
| GR3CFQQK | W3 | 162.4(0) | 162.4(0) | 162.4(0) | 162.4(0) | **51.2(192)** | 162.4(0) | 162.4(0) | 162.4(0) | 162.4(0) | 162.4(0) | 162.4(0) |
| GR3CFQQK | L1 | 4.2/1/s(0) | 4.2/1/s(0) | 4.2/1/s(0) | 4.2/1/s(0) | 38.0/14/s(9) | 4.2/1/s(0) | 4.2/1/s(0) | 4.2/1/s(0) | 4.2/1/s(0) | 4.2/1/s(0) | 4.2/1/s(0) |
| GR3CFQQK | C1 | 14.4/15/s(0) | 14.4/15/s(0) | 14.4/15/s(0) | 14.4/15/s(0) | 16.8/18/s(1) | 14.4/15/s(0) | 14.4/15/s(0) | 14.4/15/s(0) | 14.4/15/s(0) | 14.4/15/s(0) | 14.4/15/s(0) |

Note on shapes: many worst sites lie on the untouched original chart TIN. The baseline diagnostic found no
free vertex within 600 m at GR4APP12 W1/W2/W3/L1 and C1 had 9, JP44MONC W2 had 0 (W1/W3/L1/C1 had
26/20/72/64), GR3CFQQK W2/W3/C1 had 0 (W1 1, L1 5). The original faces there include very thin triangles
(GR4 W1 min 12.1° / max 147.6°, W2 30.9°/77.1°, W3 8.5°/87.4°; JP44 W1 min 18.2° / max 107.4°;
GR3 W2 min 29.5° / max 106.1°; GR3 C1 min 15.0° / max 83.6°). C1 supported loops and most `L1` loops stay
(small supported loops are real chart features, not wrinkles): GR4 C1/L1 unchanged or worsened; JP44 C1
persists; GR3 C1 persists; forced worsens GR3 L1 from 4.2 m to a 38 m loop. JP44 L1 is the exception:
its unsupported 27 m loop sits in a free-vertex region and disappears under forced insertion as well as
under every slope and order arm; ODT makes it larger (35 m).

### Forced single-vertex placement and outcome

Each forced candidate was admitted by the normal gate (reason `none`), strictly inside its level-straddling
owner face. `destroyed` is the sum of thin-face circumcircle narrowness weights; `face` is the owner face
shape before insertion.

| chart | site | forced point (x, y) | z (m) | bracket | spacing (m) | destroyed | owner min/max angle° | nearest break after |
|---|---|---|---:|---|---:|---:|---|---|
| GR4APP12 | W1 | (14631.8, 28913.5) | 29.000 | [20,50] | 0.21 | 1.587 | 13.4 / 97.1 | 175.5° at 0 m |
| GR4APP12 | W2 | (16506.2, 8219.3) | 18.000 | [10,20] | 0.38 | 4.874 | 8.1 / 153.5 | 93.9° at 1 m |
| GR4APP12 | W3 | (33579.7, 43737.5) | 32.001 | [30,50] | 0.15 | 4.193 | 10.5 / 101.3 | 173.0° at 0 m |
| GR4APP12 | L1 | (27689.9, 7855.7) | 18.760 | [16.9,20] | 1.00 | 1.499 | 44.0 / 73.6 | loop 7.5/3/n |
| GR4APP12 | C1 | (15530.6, 4722.9) | 38.000 | [35,50] | 0.50 | 2.116 | 37.2 / 72.8 | loop 10.3/6/s |
| JP44MONC | W1 | (39392.2, 24845.1) | 8.310 | [7.8,9.7] | 20.58 | 10.696 | 55.1 / 65.3 | 54.5° at 210 m |
| JP44MONC | W2 | (1526.3, 14307.8) | 7.550 | [6,8.2] | 13.09 | 2.016 | 34.5 / 80.9 | 159.8° at 171 m |
| JP44MONC | W3 | (806.3, 25882.8) | 14.120 | [13.5,15.5] | 8.83 | 7.427 | 27.7 / 99.8 | 58.6° at 223 m |
| JP44MONC | L1 | (2316.4, 5139.0) | 6.980 | [5.1,10] | 6.79 | 8.790 | 29.0 / 80.9 | loop GONE |
| JP44MONC | C1 | (2395.4, 27215.3) | 4.540 | [2.7,5] | 2.91 | 3.586 | 36.0 / 104.6 | loop 35.5/75/s |
| GR3CFQQK | W1 | (72912.2, 32751.5) | 39.400 | [10,50] | 24.91 | 16.386 | 23.5 / 85.4 | 136.2° at 121 m |
| GR3CFQQK | W2 | (42847.3, 110631.6) | 25.500 | [20,29] | 30.03 | 11.758 | 29.5 / 106.1 | 88.0° at 172 m |
| GR3CFQQK | W3 | (35299.8, 49597.3) | 25.400 | [20,50] | 12.48 | 6.440 | 33.4 / 100.4 | 51.2° at 192 m |
| GR3CFQQK | L1 | (93.3, 63938.2) | 17.540 | [11.8,20] | 1.30 | 4.964 | 31.4 / 85.4 | loop 38.0/14/s |
| GR3CFQQK | C1 | (26062.0, 12927.3) | 36.200 | [27,50] | 0.62 | 9.124 | 12.1 / 93.4 | loop 16.8/18/s |

Forced single-site results are deterministic (JP44 W1 repeated runs gave equal ISO SHA-256
`3c45943b...e11ca8598`). The combined forced run produced the same per-site outcomes as the single-site
runs (distant sites do not interact).

## 5. Order test for D and stress-field test

**Order test.** Replaying the final `CanonicalSurface` node/depth/constraint set into a fresh `LiveCdt` in
the recorded insertion order reproduces the exact final triangle set and node set on all three x-rays:
GR4APP12 101 082/101 082 triangles, JP44MONC 43 618/43 618, GR3CFQQK 148 396/148 396; all 4 096 audit
insertions replayed with `bad=0`. (A direct one-shot `delaunayConstrained` rebuild of the final node set
differs by 2/6/13 faces because of degeneracy/constraint-order handling, so the insertion-order replay is the
relevant rebuild; this matches ORDER_QP's rebuild finding.) Running one order-independent global QP relax
on the final vertex set (`--sched-post-loop-height`, `order_post`) changes the x-ray metrics by only
−6 / −17 / −73 unexcused breaks and leaves loops 774 / 170 / 1 033 and max turn 173.4 / 170.8 / 170.7°;
frozen worst turns mostly stay at the same coordinates (GR4 W1 173.4°, W2 172.6°, W3 172.5°; JP44 W2
170.8°, W3 166.6°, W1 169.1°; GR3 W2 165.3°, W3 162.4°, W1 shifted to a new nearby 170.7° corner).
ORDER_QP already showed forward vs reverse local QP sweeps differ by 0.40 m mean / 1.30 m p95 / 133 m max
on GR4 h100 and 0.013 / 0.056 / 4.0 m on JP44 h10, so height accumulation is real, but it does not explain
the frozen worst high-angle x-ray wrinkles.

**Stress field.** A temporary per-call log in `local_relax_qp.cpp` (fields: seed world x/y, unknowns,
active bracket count lo/hi, max active bracket multiplier |lambda|, max free multiplier, max and RMS cotan
row residual; reverted before commit; raw `qpmap_*.tsv`) covered 4 096/4 048/4 096 local QP calls on
GR4/JP44/GR3. Active bracket constraints occur in 1 288/4 096 (31.4%) GR4, 1 706/4 048 (42.1%) JP44,
1 643/4 096 (40.1%) GR3 calls, with large global multiplier tails (p95 max active |lambda| 2 108 / 299.7 /
899.3; max free |lambda| p95 1.37e-5 / 5.19e-9 / 1.22e-8; max row residual p95 1 018 / 29.1 / 187.6).
The frozen wrinkle sites do not sit on a stress peak: GR4 W1/W2/W3 nearest seeds are 759/1 017/2 841 m
away with zero active brackets (no call within 1 km for W2/W3); JP44 W2 nearest seed is 1 739 m (no call
within 1 km), W1 nearest seed 168 m has active=0 (max free |lambda| 4.0e-13), W3 nearest seed 460 m has
active=6 with max active |lambda| 335.6 but the wrinkle is in the original mesh (a nearby active clamp is
not the turn); GR3 W1 nearest seed 598 m active=0, W2 nearest 4 768 m, W3 nearest 1 465 m; GR3 L1
nearest seed 309 m active=0. Controls with free vertices nearby (JP44 L1/C1, GR4 C1, GR3 L1) have
calls at 2-394 m with active counts 0-6. The large bracket multipliers are distributed over free-vertex
saturation regions and do not map onto the x-ray worst wrinkles.

## 6. Verdict on A/B/C/D and next loop design

**A (missing vertex): real but localized.** One forced vertex by the #228 cavity-overlap criterion removed
or strongly reduced a subset of frozen wrinkles: GR4 W2 172.6→93.9° (1 m offset); JP44 W1
175.7→54.5° (210 m), W3 166.6→58.6° (223 m), W2 170.8→159.8° (171 m); GR3 W3 162.4→51.2° (192 m),
W2 165.3→88.0° (172 m), W1 167.7→136.2° (121 m); JP44 L1 unsupported loop removed. These are sites
where no free node or DDT/slope/order change removes the turn, and where the free-vertex-set path cannot
reach the original thin fan. It is not sufficient alone: GR4 W1 (173.4→175.5°), GR4 W3 (172.5→173.0°),
and the controls are unchanged or worsened; JP44/GR3 W turns still end above 50° at nearby offsets, and
the combined arm creates a new 177.5° corner on GR3 at (42429.5,111196.9) next to the forced W2 site.
Thus forced insertion is needed at some non-plateau wrinkles, but one vertex per site with this cavity
criterion is not a general cure; the trigger and placement/height (and a second vertex or a local
isobath edge split) need to be driven by the relaxer's residual/post-relax turn.

**B (bad element shape): the largest aggregate explanation and the cheapest correction.** The existing
DDT ABN flip pass (default `minGain=0.01`: 1 139/10/550 flips) cuts unexcused breaks
548/2/709 on GR4/JP44/GR3 and lowers loops on GR4 (774→709) and GR3 (1 034→1 018; JP44 stays 177) at
exactly the same vertex count, with no original/constraint/depth change and
#151 0/0. Aggressive minGain=0 cuts unexcused further (−715/−163/−1207) but increases degenerate segments
and GR3 loops. DDT leaves the frozen worst high-angle turns mostly unchanged (original thin faces adjacent
to constrained source edges, or flips blocked by the exact criterion/guard), so B explains the bulk of the
x-ray wrinkle population (many lower-angle/level breaks and unsupported loops) while A is needed for the
stubborn worst sites.

**C (wrong relaxation target): no.** Changing the slope target magnitude (all four alternatives) or
turning the penalty off changes global counts by small amounts and creates new worst sites: GR4 frozen
sites are untouched; JP44 W2/W3 stay 170.8°/166.6° in every slope arm, W1 shifts among 149.5-174.7° at
10-59 m; GR3 W1 moves/creates a new 170.7-175.5° worst in several modes while W2/W3 stay unchanged.
JP44 L1 disappears under every slope and order arm, showing that this small unsupported loop is a
height-history/target artefact rather than a mesh-shape defect, but no target fixes the frozen turns.
The steeper-side target is not the cause of the A/B wrinkles.

**D (order dependence): real in heights, not the explanation of the frozen wrinkles.** Forward/reverse
local QP order shifts heights (ORDER_QP) and one order-independent global QP changes x-ray unexcused by
only −6/−17/−73 with worst turns/coordinates largely persistent; the insertion-order rebuild is exact
(identical triangles), and the post-loop relax does not remove GR4 W1/W2/W3 or JP44 W2/W3 or GR3 W2/W3.
Accumulated height error is a secondary count-level effect, not the cause of the frozen high-angle turns.

**Next loop design (do not promote from this report; default stays mode 0).** Use a two-stage correction
inside the insertion loop, triggered by the relaxer finding thin/obtuse free-edge families or by the
post-insertion local exact turn over 50° at a level crossing:
1. First apply the cheap local DDT-style free-edge swap (default ABN criterion, sliver guard) where the
   edge is free and not constrained; this removes the bulk of shape wrinkles at zero vertex cost and
   reproduces the global −548/−709 counts without changing originals.
2. Only where a thin fan remains on a **constrained/source-adjacent** face and the local post-relax turn
   exceeds the #207 break threshold (and not an excused source break), request one forced vertex using
   the cavity-overlap point **at the level crossing** (height/bracket anchored to the local slice, not
   only the face corner bracket), and allow a repeat trigger if the forced vertex leaves a >50° turn.
   Keep synthesis insertion separate and account the forced vertices in the same budget.
3. Do not use slope-target changes or global post-loop relaxation as cheap wrinkle fixes; keep the
   order-independent post-loop solve for height quality only. Keep the plateau-corner mode-12 trigger
   as the exact-level special case; this test shows forced insertion is also needed at non-plateau
   original-TIN fans, but one cavity vertex is not yet a general replacement for the DDT correction.

## 7. Proofs and gates

- Defaults/modes 0-13 unchanged: `git diff` adds only off-by-default fields/branches
  (`slopeWeight=2.0`, `slopeTargetMode=0`, `postLoopOdtIters=0`); pre-change and post-change mode-0
  `.iso` geometry filtered of the META line is byte-identical on all three x-rays (0 diff lines). The
  canonical schema hash moves only because three declared fields were added:
  `fd3d759cf45d9854 -> 836ce9eeb95e5442`; tension hash stays `1ca5e29abb91d0cf`.
- New focused tests added: `insert_scheduler_post_loop_odt_relocation_same_count_and_invariants`
  (vertex count/originals/constraints/determinism/#151), `insert_scheduler_slope_target_flags_change_settled_heights`
  (mode/weight reach QP, originals/brackets/invariants), `local_relax_qp_slope_target_modes_keep_direction_and_scale_magnitude`
  (mode ordering/direction map), `tension_odt_relocate_free_vertices_deterministic_originals_fixed`
  (ODT move/originals/legality/determinism), plus param-schema parsing for the three flags. Existing DDT
  tests cover constrained edges, CCW, sliver guard, originals and idempotence.
- All x-ray arms: `dangling_interior_ends=0 isobath_on_land=0`; forced arms insert 4 096 total vertices
  (equal count), ODT/DDT keep the mode-0 vertex count; all runs use the same #207 instrument.
- Gates: `scripts/lint.sh` on changed src/tests files: clang-format OK, cppcheck OK, lizard OK;
  clang-format on `tools/wrinkle_lab.cpp` OK. Release `leadline_tests`: **599 test(s), 0 failed,
  0 check failure(s)**. Debug `ctest`: **3/3 passed** (165.1 s).
