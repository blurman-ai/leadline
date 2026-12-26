# 259 — ledger

## 2026-12-25 — first stage: licence, place, sample of 18 seconds

### Licence

| Source | URL (read 2026-12-25) | Wording |
|---|---|---|
| Charts (NOAA ENC) | https://charts.noaa.gov/ENCs/Agreement.shtml, the same text lies in every zip as `USERAGREEMENT.TXT` | "You may download, use, and redistribute them without restriction, and without payment to NOAA, except as noted herein." |
| Surveys | https://nauticalcharts.noaa.gov/data/data-licensing.html | "All data acquired by Coast Survey is formally dedicated to the public domain via the Creative Commons Zero 1.0 Universal Public Domain Dedication (CC0-1.0)" |
| Citation | https://nauticalcharts.noaa.gov/learn/faq.html (said of historical charts) | "we request the citation, 'Provided by NOAA Office of Coast Survey' be used, although this is not required" |

Verdict: a film may be published. What is "noted herein":
- Redistributed charts are not official; we say "Not for navigation".
- Who puts ENCs into another product "in a form other than as provided by NOAA" takes full liability, and copying for further distribution is "discouraged unless" the User Agreement is
  shown and accepted and the NOAA site is named. A film holds no chart. **The interactive page will ship chart data: it should link the agreement and ask to accept it.**
- "NOAA ENC" is a registered trademark: name the source, no emblem, no hint of approval.

### Place

64 more NOAA cells with rivers were taken (`https://www.charts.noaa.gov/ENCs/<CELL>.zip`, converted by `tools/enc_to_chart.py`). `demo_export` built three surfaces of each; 57 went through.
The number of edges misleads: many are short ones on a bank. Ranked by how much deeper the product is at the middle of such an edge, then looked at on maps.

| Place | Edges, all channels: plain → product | Height of the dams | Map | Survey |
|---|---|---|---|---|
| **US5VA1WE, Rappahannock River** | 1195 → 1 | 5.5 m in the bend | an S of two bends, pits and dams in turn, isobaths and soundings in one frame | H13770, 2023, multibeam |
| US5VA1VG, the next bend | 440 → 0 | 9.4 m, the deepest | a fine hairpin, but the bed on its east arm is ragged (fault 2) | H13770 |
| US5HPWCM, creek off the James River | 908 → 0 | 3.3 m | dams read best of all, but no isobath inside: poor scene 1 | old, 1947 |
| US5ME1MO, Eastern River | 1634 → 0 | 3.5 m | good, shallow | old, 1870 and 1903 |
| US5SC1LO, Cooper River | 3449 → 0 | 3.6 m | the most edges, thin creeks far apart | 1928, 1977 |
| US5BALAF, of the corpus | 110 → 2 (outermost channels) | up to 1.6 m | water 2 to 3 m deep, nothing to see | not looked for |

US5VA1WE wins: form, isobaths in the frame, and scene 8. Its soundings are of chart 12237 (`SORDAT` 200309, quality areas name surveys of 1900 to 1909), the cell was issued on 2023-05-01, and
the survey reached the archive in 2024: neither the chart nor the program has seen it.
Survey files: https://data.ngdc.noaa.gov/platforms/ocean/nos/coast/H12001-H14000/H13770/BAG/ (`H13770_MB_1m_MLLW_1of2.bag` 42 MB, `_2of2` 135 MB, 1 m, chart datum). Found only, not
downloaded; which of the two covers the bend is not checked.

### Numbers on screen

    ninja -C build/release demo_export          # needs -DLEADLINE_BUILD_LABS=ON
    build/release/demo_export US5VA1WE.chart out.txt
    naive wall_to_wall 380 all_levels 1195 ...
    off   wall_to_wall 359 all_levels 513 ...
    on    wall_to_wall 1   all_levels 1 ...

- `naive` is the plain constrained triangulation, `off` the product without beds (`--tension-no-channel-beds`), `on` the product.
- `wall_to_wall` is the count of `channel_bed_lab` (outermost channels only). `all_levels` adds the channels between deeper isobaths: here the river is dammed at 3.6 m, inside the 0 m one.
- The film goes from `naive` to `on`. The 1195 are the edges of the plain triangulation, **not** of the product before #258: that had 513.
- The last edge joins (4219, 2010) and (4187, 2025), chart metres.

Chart: `US5VA1WE.zip` sha256 `b791a15d…8754ea`, edition 1 of 2023-05-01, taken 2026-12-25; `US5VA1WE.chart` sha256 `cbf3b182…5f4996`.

### Film

    tools/demo/build.sh US5VA1WE.chart OUTDIR dark      # or: clean

Export → `prep.py` → `render.py` (Blender, EEVEE) → captions and coding by ffmpeg. About 10 minutes on the laptop GPU.

- The two surfaces have different triangles. `prep.py` overlays them, so each small face lies in one triangle of both and has the exact depths of both. The overlay covers 100.0000 % of the
  water; the build stops if it does not.
- Chosen by hand: camera, light, colours, order of appearance, vertical scale × 10 (on screen). While the bed appears, a depth is a blend of the two surfaces; before and after it is one of them.
- Land is drawn flat at 0 m: the chart has no heights there. The far end fades into the background.
- Style: dark. The two stills are frame 330 without captions. On the light one the mesh and the pale shallows run together; on the dark one the red edges stand out at once.

What was wrong when the frames were looked at, and is fixed:

| Seen | Cause | Now |
|---|---|---|
| numbers slid sideways while sinking, depth was not read | a label moved with its sounding | labels stay on the water, a plumb line goes down to the sounding; curtains under the isobaths |
| the edges in the bend were all there in half a second | the distance along the river was cut short through a side creek, so the wave came from both ends | shallow creeks count three times their length, and the wave is timed over the reach in view |
| captions lay on the mesh | the model filled the left and the bottom | lens shifted, captions on the empty land to the right |
| light surface on dark ground, relief flat | pale palette, high camera, × 6 | darker shallows, camera at 26 to 30 degrees, × 10 |
| 30 s a frame | Blender of the distribution has no GPU in Cycles | EEVEE, about 1 s a frame |

### Faults of the engine seen on the way

Found while choosing the place. None is hidden by the camera on purpose: fault 4 is in the picture, fault 3 is on the chart of the film but outside the 3D frames. Nothing was fixed here.

1. **Isobaths are missing in narrow channels, with a bed or without.** US5HPWCM, chart metres (5600..6640, 300..1830), 37.13514 N 76.58116 W: a creek 100 m wide with soundings to 5.4 m.
   `leadline densify US5HPWCM.chart out.iso 0.5 10 --uniform` writes **no** segment there, with the beds and with `--tension-no-channel-beds`. Cause: `landFaceMask` closes every face that
   touches the shore (`LandSegmentIndex::overlapsTriangle`, closed intersection), and between two shores 100 m apart every face does. 8158 of the water faces of this chart are closed, 8715 on
   US5VA1WE, 17885 on US5SC1LO. So on such reaches the bed of #258 is in the surface and never reaches the isobaths. The invariant `isobath_on_land = 0` is met by leaving the water out.
2. **The bed is a slot with teeth where an isobath lies on one side only.** US5VA1VG, (3680..3950, 5630..6450), 38.15435 N 77.05637 W. The line is at 13 to 14.5 m, but the 5.4 m plateau comes
   up to it: the bed is 30 to 50 m wide between the soundings and 100 m at them. A chain of pits again, now joined by a slot.
3. **A sill stays between two pieces of the bed.** US5VA1WE, (1230..1320, 1210..1240), 38.18614 N 77.23628 W, where the 3.6 m isobath of the north bank breaks off at (1095, 1288) and starts again
   at (1322, 1265). West of it 6.7 m is charted, east of it 10.3 m; between them the surface rises, and there is a notch at (1310, 1230).
4. **Between soundings the bed is held at 9.1 m although the soundings say 11 to 13.** US5VA1WE, (1569, 2290), 38.19557 N 77.23206 W, in the middle of the film: estimate of the bed 13.4 m, surface
   9.1 m, soundings of 13.4 and 12.4 m within 170 m on both sides. The chart gives this water a depth area of 3.6 to 9.1 m and prints 13.4 m inside it; `depareClamp` believes the area, so pits stay at
   the soundings. The same on US5VA1VF at (2246, 4260). Up to 4.4 m, at the deepest tenth of the bed vertices. The film shows it as it is: darker holes in the bed.
5. **7 of 64 NOAA charts stop with "crossing constraints unsupported"** (coast against isobath): US5NYCMG, US5NYCLG, US5NYCKG, US5FAVCB, US5ME1KO, US5MD1EC, US5PSMCC. Whether the charts themselves
   cross or the conversion makes it was not looked at. First case: US5NYCMG, wall (97436022, 335193100)-(96272424, 335238739) against contour (96709422, 335208774)-(97060266, 335346152), grid.

### Scenario: proposed changes

- **Order of 3 and 4.** The bed line and the rebuilt bottom are one event on the screen: one scene. Side valleys and lit banks and pits (#118) go out until they are in the product.
- **Scene 2 shows the plain triangulation, not our old product.** It is what everyone gets, and needs no explanation.
- **Scene 6 (predicates) belongs to the page**, not to the film: a different place and scale, it breaks the one flight.
- **Scene 5 needs a survey under it**, else a designed channel is cut into an estimated bottom. Scene 8 before scene 5.
- **End on scene 8**: the 2023 survey wiped over the bed. It is the only scene that can prove us wrong, so it convinces most. Scene 7 goes on the same view: colour by confidence, then the error.

### What the next scene needs

Scene 8: the BAG tiles, datum and position checked against the chart, depth of the survey sampled at the mesh (truth only, never an input). Look at the numbers before the film is planned around
them. From the engine: faults 2 to 4 (fault 4 will show at once against a survey), and the confidence per face (#257) if the honest view is to be shown.

## Check against the survey H13770 (2026-12-25, engine at f79f75f, before #261 and #262)

One command, about a minute; it builds the exporter, writes `report.txt` and three pictures into OUTDIR:

    tools/demo/survey_check.sh US5VA1WE.chart H13770_MB_1m_MLLW_1of2.bag OUTDIR \
      known_fault:1500,2290,1760,2290 most_lost:3750,1210,4110,1690 north_bend:2230,7300,2490,7300

Survey: `H13770_MB_1m_MLLW_1of2.bag`, sha256 `78998ee0…f8e7e58b`, from
<https://data.ngdc.noaa.gov/platforms/ocean/nos/coast/H12001-H14000/H13770/BAG/>, report in `DR/H13770_DR.pdf`. Tile 2 of 2 ends
south of the chart and is not used. The survey is used for the check only: no rule of the engine is tuned to it.

What was checked before the numbers:
- Zero: MLLW on both sides (chart `DSPM_SDAT` 12; the vertical system of the BAG). Metres on both. The BAG stores elevation,
  negative down; depth = minus elevation. Row 0 is the south row (the other order puts 13 thousand nodes on the frame instead of
  1.14 million). The corners of the metadata are edges of cells, so nodes sit half a cell inside.
- Position: chart metres -> degrees -> UTM 18N, NAD83(2011) taken as WGS 84. The 3.6 m isobath of the chart lies 17.8 m on
  average from that of the survey; the best common shift (-10 m east, -12 m north) brings it only to 15.1 m, and the two halves of the
  chart ask for different shifts. So no common shift is established, and none is applied. The survey does not reach the shore, so the
  shoreline gives no estimate; 4.25 % of its nodes fall on charted land. Moving the survey by 10 and 20 m each way leaves the gain in the
  channel between +0.58 and +0.92 m.
- The survey is strips with gaps: 47 % of the channel, 10 % of the other water, 23 % of all. Nothing is said about the rest.

Error = surface minus survey, m; plus = too deep. Channel = depth areas from 3.6 m and the dredged areas, by the chart alone.

| water | surface | median abs | 90 % abs | mean abs | bias |
|---|---|---|---|---|---|
| channel, 803 047 nodes | plain triangulation | 1.93 | 6.26 | 2.68 | -2.53 |
| | product without beds | 1.67 | 5.79 | 2.46 | -2.27 |
| | product | 1.25 | 4.45 | 1.83 | -1.51 |
| other, 317 934 nodes | plain triangulation | 1.45 | 4.62 | 1.97 | -1.89 |
| | product without beds | 1.47 | 4.62 | 1.96 | -1.89 |
| | product | 1.46 | 4.62 | 1.97 | -1.89 |
| 34 charted soundings (of 116) | the chart itself | 0.50 | 2.26 | 0.76 | -0.03 |

- **The product wins in the channel**: mean error less by 0.85 m (95 % 0.71..1.00, resampling 152 blocks of 200 m), 0.63 m of it from
  the beds of #258. Better by more than 0.3 m on 51.9 % of the channel, worse on 7.3 %.
- **Elsewhere there is no difference** (0.00 m, 95 % -0.01..+0.01).
- **It loses on the dangerous side**: deeper than the survey by more than 1 m on 6.2 % of the channel, plain triangulation 2.4 %, product
  without beds 3.3 %. (This table was added after the first run; the other rules were fixed before it.)
- Worst blocks: (3899, 1523) mean error 1.09 -> 1.67; (212, 5250), (360, 1446), (2953, 2622), (5092, 743), (419, 5059). On the section at the
  first of them the channel of the survey lies several tens of metres south-west of the charted one; whether the river moved or the chart
  is coarse is not known.
- All surfaces are still too shallow in the bends: at `north_bend` 9.1 m against 13.2 m of the survey. The bed stops at the 9.1 m limit of the
  depth area, as in fault 4 above.
- The soundings show almost no common offset (-0.03 m), so the shallow bias is mostly the surface between the soundings, not a different
  zero. 34 points only.
- Sections: `known_fault` is fault 4, `most_lost` the worst block, `north_bend` an ordinary bend picked by eye from the maps.

### Isobaths in plan (added 2026-12-25)

Same command, now about 100 s. Rules in `tools/demo/survey_isobaths.py`, written before the first run: from each point of an isobath of
the survey to the nearest isobath of the surface at the same level, cut at 100 m ("none"). Levels: each whole metre from 2 to 13.

| levels the chart does not draw | median, m | within 10 m | no such isobath |
|---|---|---|---|
| plain triangulation | 46.5 | 14 % | 25 % |
| product without beds | 42.0 | 15 % | 23 % |
| product | 21.8 | 28 % | 12 % |
| the chart's own 3.6 m isobath (floor) | 20.4 | | |

- The product is nearer by 19.1 m on average (95 % 16.6..21.7, 161 blocks). From 4 to 9 m it is much better (5 m: 45.9 -> 9.4); from 10 m
  down there is no gain, because the bed stops at 9.1 m (fault 4).
- The reverse measure (an isobath of the surface where the survey has none within 10 m) is 80..85 % for all three, and 85 % for the
  chart's own isobath: 10 m is finer than the chart itself, so this number does not tell the surfaces apart.
- The first run gave three different numbers for the chart's own 3.6 m line. Cause: the bottom of the plain triangulation lies exactly on
  3.6 m, so slicing found no crossing. Levels of the chart are now taken from the chart. Its 1.8 m line has only 0.6 km in the survey.
- **The product does not draw these isobaths**: `leadline densify` on this chart writes levels 1 and 3 only. `densifiedLevels` fills
  between charted levels and nothing below the deepest one, so the deeper isobaths here are sliced by the check from the surface.

## 2026-12-25 — survey H13770 again, engine of #262

Engine 7e8543f8 (`src` equal to 1606a8ce). Same chart, survey, rules and nodes as before; the plain surface gives the old numbers. The first three surfaces are the kept export of engine f79f75f.
These numbers are for the check only and do not go to the author of #262.

| Surface (channel, 803047 nodes) | median error, m | deeper by > 1 m | shallower by > 1 m | isobath distance, median, m |
|---|---:|---:|---:|---:|
| plain triangulation | 1.93 | 2.4 % | 67.4 % | 46.5 |
| product before #258 | 1.67 | 3.3 % | 63.4 % | 42.0 |
| product of the last report | 1.25 | 6.2 % | 51.9 % | 21.8 |
| #262 | 1.19 | 8.0 % | 48.6 % | 16.8 |

Isobaths: levels the chart does not draw, all covered water. Mean error of #262 less than of the last product by 0.155 m, 95 % 0.088..0.234. Where #262 lowered the bottom it came closer to the survey on 80 % of the nodes.

Too deep by more than 1 m: 64144 nodes, of them 14398 new and 49746 old. The survey is shallower than the depth area of the chart on 53 % of all, 20 % of the new. The survey has the depth within 50 m on 37 % of all, 77 % of the
new. The rest, 10 % and 3 %, has no such depth within 50 m; the survey is in strips, so that depth may lie between them. Across the bed at the same distance (58 % of the new surveyed there) the surface is too shallow on 80 %.

- (1679, 2109), with (1581, 2176): 43 % of the new nodes lie in the window 1400..1950, 1850..2500. The bed runs in the middle, the river runs at the outer bank, about 65 m to the west on the section. The soundings that
  #262 now obeys are deeper than the survey too: 12.4 against 10.1, 11.5 against 9.0. Median error in the window 2.94 -> 3.20 m: worse here.
- (292, 7928): 12 % of the new. The same shift of the bed to the inner bank; median in the window 2.77 -> 2.51 m.
- (3922, 1528), (3061, 2546), (248, 5248): old places. A shoal of the survey, 3 m, inside the charted 3.6 m area.
- (5082, 715): old. The same shoal, and a sounding of 5.1 where the survey has 2.8.

Commands: `tools/demo/survey_check.sh` as before into `H13770/check262`; then, with the same `uv` packages, `tools/demo/survey_compare.py CHART SURVEY.bag check262 'plain=check/export.txt:naive' 'before #258=check/export.txt:off'
'product 1.25=check/export.txt:on' '#262=check262/export.txt:on'` and `tools/demo/survey_places.py CHART SURVEY.bag check262/export.txt check262 1_bend:1400,1850,1950,2500:1500,2050,1850,2150` (one argument for each picture).

### The same check on #267 (749e6d50)

Same scripts and settings, output in `H13770/check267`. Channel: median error 1.19 m, deeper by more than 1 m 8.0 %, shallower by more than 1 m 48.6 %, median distance of isobaths 16.8 m: the same as #262.
The product surface (`on`) is identical to that of `check262/export.txt`; only 14 vertices of `off`, all by the shore near (5070, 290), differ. Not for the author of #262 and #267.

### The same check on #265 (7489bc4a, on #262, without #267)

Built in a temporary copy (`git archive 7489bc4a`, plus `tools/demo_export.cpp` of this branch), not merged here. Output in `H13770/check265`. The base is fair: `naive` and `off` are identical to
those of `check262`, and `on` of #262 is identical to `on` of #267. Channel: median error 1.15 m, deeper by more than 1 m 7.8 %, shallower by more than 1 m 47.2 %, median distance of isobaths 17.2 m.
Mean error less than of #262 by 0.031 m, 95 % 0.008..0.057. Too deep by more than 1 m: 62652 nodes, 3668 new, 5160 gone.

The two bends, median error, deeper, shallower, #262 -> #265 (windows 1400..1950, 1850..2500 and 100..600, 7600..8250):
- (1679, 2109): 3.20 -> 3.31 m, 37.8 -> 37.1 %, 50.4 -> 50.7 %. The bed of the 3.6 m channel did not move there; the deepest water of the survey is about 30 m to the west. The deepest sounding votes west, the steeper
  bank east; from y = 2155 on the outer bank votes west too, and one vote of difference is not enough. No dredged area. At (1853, 1806)..(1805, 1880), beside it, the bed moved 4..12 m east on the votes of the steeper and the outer bank; the river is about 25 m to the west.
- (292, 7928): 2.51 -> 2.53 m, 16.0 -> 16.1 %, 60.4 -> 60.9 %. The bed moved 1 m or less. The deepest water of the survey is about 30 m to the outer bank, south-west. Only the outer bank votes so; the deepest
  sounding and the steeper bank vote for the inner side. No dredged area.

The votes were read by printing them from the temporary copy; the surface of that build is identical to the clean one. `check265/probe.txt` holds them. Not for the author of #265.

## Three places without a river (2026-12-26, engine at `origin/master` 73e99559)

The demo shows no river any more. Looked for: strong relief, islands, many soundings, a public survey that the chart does not already hold.

| Place, cell | Chart | Deepest | Bank to bank: plain → product | Pits > 0.5 m not on a sounding: plain → product | Pits on soundings: plain → product (> 5 m) | Sharp corners of isobaths per km |
|---|---|---:|---:|---:|---:|---:|
| Lituya Bay, US5AK1NB | 692 soundings, sources to 2014 | 143 m | 92 → 0 | 1 → 2 | 18 → 52 (0 → 19) | 1.15 → 0.76 |
| Valdez Narrows, US5VDZGF | 842 soundings, 822 of them from the survey | 247 m | 25 → 0 | 0 → 0 | 18 → 152 (8 → 20) | 1.03 → 0.72 |
| Tongass Narrows, US5KTNHD | 2410 soundings, sources to 2020 | 210 m | 243 → 1 | 3 → 11 | 120 → 136 (36 → 31) | 3.34 → 2.69 |
| Metlakatla, US5KTNFD (spare) | 1666 soundings, sources to 2015 | 269 m | 276 → 5 | 2 → 17 | not counted | 4.59 → 2.98 |

Bank to bank is `all_levels` of `demo_export`. #118 writes its lines to `<out>.thalwegs` and leaves the surface alone: the exports before and after it are the same file for Lituya Bay, the counts are the same on all four.
At Tongass Narrows two of the 11 pits come with the channel beds (absent in `off`): (1867, 7488), 16.1 m, and (5959, 1497), 13.5 m. Not looked into.

### Surveys (BAG, https://data.ngdc.noaa.gov/platforms/ocean/nos/coast/)

| Place | Survey | Seen by the chart? | Covers of the water | Median absolute error, m: plain → product |
|---|---|---|---:|---:|
| Lituya Bay | H14228, 2025 | no, cell of 2024-07-12 | 63 % | 1.93 → 1.92 |
| Tongass Narrows | E01002, 2024, an outside source: read its terms before use | no | 32 % | 1.31 → 1.21 |
| Valdez Narrows | H14136, 2025, 4 m and 8 m grids | **yes**, 822 soundings | see below | see below |
| Metlakatla | H14299, 2026 | no | 79 % | 4.77 → 4.92 |

Valdez Narrows: the 8 m grid (deep water) covers 69 % of the water, plain 1.77 m → product **2.60 m, worse**; the 4 m grid covers 19 %, 5.87 → 5.60 m. On the deep floor the product is too shallow
(bias -2.43 m against -1.66 m).

So the product looks much better than the plain triangulation, but on these places it is not measurably closer to the survey. Scene 8 must not promise more.

### Fault of the engine that shows in the frame

**A sharp cone under a deep sounding on a flat floor.** The sounding is met exactly, and the surface comes back up within 50 m.
- US5AK1NB (5875, 6526): 137.1 m charted, 115 to 123 m at 43 to 56 m from it; cone 16.6 m. Also (6888, 6200), (7230, 6397), (6511, 5858).
- US5VDZGF (3472, 3795): 238 m charted, 206 to 231 m at 38 to 49 m; cone 19.0 m. The highest is at (1121, 1225), 80 m, a basin between two isobaths rather than a cone; not looked at closer.
- US5KTNHD (7919, 2371): 29.9 m high, slopes gently: no cone there.
The surfaces `off` and `on` agree there, so the channel beds of #258 do not make it. The cause was not looked for.
At Lituya Bay the 40 new pits under the survey: 40 to 90 m from them the product is 1.8 m too shallow, the plain triangulation 1.1 m too deep.

### Commands

`sites_check.py`, `dimples.py`, `around.py` (measures), `stills.sh` with `render_still.py` (pairs of stills, Blender, EEVEE). Chosen by hand: camera, light, colours, vertical scale.
Both surfaces are shaded flat, alike. The land is flat, the chart has no heights. Not taken: Carmel Canyon (US4CA1OH, 1595 m), no BAG in the NOAA index there; the held-out surveys stay unopened.

## Lituya Bay: bottom lines, camera, land (2026-12-26)

**Lines of #118** (`leadline densify US5AK1NB.chart out 5 10 --uniform` -> `out.thalwegs`, 21 lines, drawn by `render_still.py` with `"lines"` in the camera file). Not fit for scene 3 yet:
- Line 0 runs from (8023, 6588) along the foot of the south wall, turns north across the basin, climbs its slope and passes north of the island to (7633, 8029). On the product surface it goes
  from 136 m to 18 m and climbs 179 m in all. All of it has source 0, middle of a channel: it is the middle of the ring of water round the island.
- The deep way from the basin west to the mouth has no line.
- The 18 lines from heads are short, at the shore. Good ones: (4840, 7844) to (5474, 7286), 5 to 37 m, and (6752, 5408) to (6879, 5890), 18 to 124 m.

**Camera.** `stills/lituya_wide.json` looks from the east to the mouth: mouth, ocean and island are in the frame, the cut of the chart lies under the camera. The chart ends at 137.55 W; the head of the
bay is on US5AK1NC and US5AK1OC, 37 and 111 soundings, not joined.

**Land, found only, not downloaded.** USGS 3DEP, IfSAR 5 m terrain, 2012, one GeoTIFF of 411.8 MB, its box covers the whole chart:
https://prd-tnm.s3.amazonaws.com/StagedProducts/Elevation/OPR/Projects/Copper_River_and_Glacier_Bay_AK_Mid_Accuracy_DEM/AK_IFSAR-GB-337_2012/TIFF/USGS_AK5M_Copper_River_and_Glacier_Bay_AK_Mid_Accuracy_DEM_20.tif
Spare: 1/3 arc second (10 m), `USGS_13_n59w138_20220103.tif`, 209.8 MB. Lidar of 2019 exists as point clouds only, 245 files. Terms: public domain, credit asked for
(https://www.usgs.gov/faqs/are-there-any-costs-or-restrictions-usage-data-downloaded-national-map, read through a search summary, the site refuses automatic reading: open it by hand before publishing).
Heights are not on the datum of the chart (MLLW): the shore will need care.

## Lituya Bay after #280 and #281 (2026-12-26, b16d36e1 merged)

Export and lines in `sites/lituya/run281/`, frames in `still/out281/`; same cameras, light and colours as before. The old export stays in `run/`.
`render_still.py` now takes the thickness of a line from `joins`: a channel line (rank 0) that ends on no other is main, all the rest are branches.

| US5AK1NB | plain | before (73e99559) | now |
|---|---:|---:|---:|
| edges from bank to bank | 92 | 0 | 0 |
| pits on soundings, over 5 m | 18, 0 | 52, 19 | 16, 0 |
| sharp corners of isobaths per km | 1.15 | 0.76 | 0.58 |
| H14228, 10 m grid: median error, m | 1.95 | 1.93 | 1.95 |
| the same, 90 % of errors under, m | 8.9 | 9.0 | 9.2 |
| where #280 moved the bottom by > 0.5 m: median error, m | 5.22 | 4.42 | 5.06 |
| the same, bias (surface minus survey), m | -0.52 | -2.60 | +0.11 |
| the same, 90 % of errors under, m | 16.5 | 20.4 | 15.9 |

The plain surface is the same as before. The error table of the older entry had another grid, so 1.93 there is 1.95 here. Two more pits "without a sounding", (5725, 7666) and (6375, 6020), are flat
places at the depth of a sounding 65 and 96 m away, not new holes.

What still looks wrong (x, y of the chart):
- Main line ends at (8023, 6588), 761 m from the deep edge of the chart: seen in the frame as a line that stops in open water.
- East edge, x 8500..8680, y 6970..8310: a bright saw-toothed strip and isobaths bent back. One charted edge between the soundings 102.4 m and 140.8 m on the rim, the floor beside it is deeper. In the plain surface too.
- (6666, 5285): a flat terrace of about 21 m at the south shore with facets on its slope, and facets along the south and north shores, e.g. (6938, 5604): the charted triangles. In the plain surface too.
- (6148, 5202): a closed 50 m isobath, new. Soundings 49.3, 51.2 and 47.5 m within 150 m: an honest shallow hollow, but it draws the eye.
- (7000..7200, 6200): the dark patch with a toothed edge in the wide frame is the shadow of the island: it goes when shadows are off. My light, not the bottom.

### Light and crop (2026-12-26)

- `"cast_shadows": false` in both camera files: the sun still shades the slopes, but the island throws no shadow. Lituya frames: `still/out281/lituya281_{on,wide}_soft.png`.
- `lituya.json`: the point looked at moved 500 m west, (5450, 6850) -> (4965, 6730). The toothed strip at the east border of the chart is now outside the frame. It stays a known flaw (list above), in the plain surface too.
- The plain frame has not been rendered again: it needs the same light and camera before it stands beside `on`.
- Words of the film: never "more accurate than triangulation" (median error against H14228 1.95 m, plain 1.95 m).
  "No false pits" and "isobaths without corners" are not literal by `sites_check.py`: 4 pits not on a sounding (plain 1; two are flats by a sounding, two at (1608, 0), 63.6 m, on the chart border, and (4887, 2455), 1.2 m)
  and 0.58 sharp corners per km (plain 1.15).

## Film of Lituya Bay: drafts (2026-12-26, dfc81a6c merged)

**DRAFTS. No full render before the surface of #288.** The user's condition: the isobaths of the film have no sharp corners. The lines are cut from the triangles as they are and are not smoothed; the corners still show.

- **#257 and #263 do not change the bay**: `export.txt` and `out.thalwegs` are byte for byte those of b16d36e1 (`cmp`), so all numbers of the section above hold. Now in `sites/lituya/run287/`.
- **Relief.** The GeoTIFF named above, 411,814,664 bytes, sha256 399b2caa9088cc052d2035d07dd451855b44a664f6c8b08d844810ece85054a9, 17821 x 15490, float32, 5 m, Albers, no-data -999999; in `land_usgs/`, read only by `python -I`.
  Terms are in its own metadata (`land_usgs/meta.xml`, from the folder `metadata/` beside `TIFF/`): access "None" (no restriction); "Acknowledgement of the originating agencies would be appreciated";
  "Any user who modifies the data is obligated to describe the types of modifications they perform"; not to imply that USGS approved the changes. The caption therefore names the change. The FAQ page on usgs.gov refuses automatic reading (405): open by hand before publishing.
- **Shore.** The zero levels differ and are not converted. Water is where the chart has it. On land only, heights go down to 0 over 150 m to the charted shore (smoothstep), and charted land has a floor of 1.5 m (reached 30 m inland). No depth is touched.
  The relief is resampled to 15 m near the bay, 45 and 120 m farther out. Water outside the chart is a closed sheet: nothing is known there. The wall in the water is the border of the chart.
- **Scales**: sea x 7, land x 2, both in the caption. **Chosen by hand**: camera, sun, sky, haze, colour of the land by height and slope (not imagery), refraction 1.5 for the water so that it is seen. No cast shadows. In the wipe the new surface
  lies 1 m lower for the renderer (two equal faces cannot share one place); the offset ends with the wipe.
- **Order**: 0 chart, 4.6 rises, 8 plain triangulation, 13 mesh rebuilt, 19 seabed, 24 main line, 31 survey, 37..40 s end. A still is a frame of this clock.
- **Captions**: 692 soundings, all vertices with their charted depth in both surfaces; 16,923 and 41,568 wet triangles (`f_naive`, `f_on` printed by `film_prep.py`); medians by `sites_check.py` at 10 m. To be measured again on the surface of #288.
- The 92 edges from bank to bank are on the open coast and in the mouth, 43 to 206 m long, behind the hills in these views: not claimed on screen.
- The end of the main line, (8023, 6588), is out of the frame in its scene. It stays a known flaw. The toothed strip at the east border of the chart is seen again in scenes 2 to 4, right of the island: this view needs the whole bay.

**Facets along the shores: both causes.** `film.py` shades every triangle flat, on purpose, for both surfaces alike; with `SMOOTH=1` (averaged normals) the small facets go, the lumps and corners stay. They are in the surface too.
Angle between neighbouring triangles, 90 % of the edge length is under (`facets.py`, product; in brackets plain):

| from the shore | true scale | at x 7 |
|---|---:|---:|
| 0..50 m | 5.9 (6.2) | 25.4 (27.9) |
| 50..150 m | 4.9 (5.9) | 18.8 (23.4) |
| 150..400 m | 2.5 (4.9) | 11.1 (21.7) |
| over 400 m | 1.2 (4.3) | 6.2 (20.0) |

By the shore the product is almost as faceted as the plain triangulation; far from it, 3.5 times smoother. Edges are as long there as elsewhere (30 to 50 m). Why the engine smooths less there was not looked for.

Commands, in `data/demo259/film2` (W = `tools/demo`):

    uv run --with numpy --with scipy --with rasterio --with shapely python -I $W/film_prep.py US5AK1NB.chart export.txt out.thalwegs ifsar.tif H14228_MB_VR_MLLW_1of1.bag scene.npz
    blender -b -P $W/film.py -- scene.npz stills 3,11,15.3,23,29,33.6 100 64
    blender -b -P $W/film.py -- scene.npz fly 0:40:150 34 16
    uv run --with numpy --with pillow python -I $W/captions.py fly fly_c 0:40:150

About 1.5 s a frame at 1920x1080: 40 s at 30 frames a second is about half an hour.

## New scenario: classification, smooth bottom, confidence (2026-12-26)

**DRAFTS, on the surface of dfc81a6c. No full render before #289 and #288.** Decided by the author: accuracy does not come into the film. Out: survey scene, medians, plain triangulation as a rival. Clock of `film.py`: 0 chart, 8 rises, 11 channels, 17 banks
and pits, 24 all forms, 28 mesh, 42 seabed, 58 confidence, 69..78 s end. Not made: the route scene. Seen at full size: 15, 22, 26.5 and 66 s; the other scenes only as small trial frames.

- **Everything about forms is read from files** by `film_forms.py`; after #289 run the commands again. Its one rule: sure = a sounding tells the height AND a charted isobath goes round it; the rest is weak (thin, dashed, "?"). Suppressed forms are left out.
  This is stricter than the probe, whose state "Anchored" does not ask for an isobath: it makes all 5 pits weak.
- Channel: rings of `isobath_channel_probe` that belong to a channel; solid line: rank 0 of `out.thalwegs` (middle of a channel); dashed: the other lines, mostly told by the shape of the water only.
- The sheet of scene 2 is the triangulated chart in chart colours, half lit, **with averaged normals**, so its triangles do not show. It is a picture of the chart and not a surface of the engine. The seabed itself is still shaded flat.
- Pins, labels and colours are chosen by hand; a label that would cover another is left out, its pin stays. Weak pins are shorter.
- Confidence: `_CONFIDENCE` of the vertices of `leadline export --format glb` (its vertices are those of the scene, checked). A third of the colour does not depend on the light. By area of water: measured 3 %, bounded 50 %, assumed 47 %.
- In the product the surface does not use banks and pits yet (S7 is open), so no caption says that the surface is built from them.

**The 12 anchored forms on the chart, for #289.** x, y in chart metres.

| form | verdict |
|---|---|
| pits (6066, 7913) 40.2 m; (6527, 7965) 40.2 m; (6994, 7953) 34.7 m; (7214, 8057) 32.9 m | not pits: the floor of one channel, the northern arm, with the 18.2 m isobath along both sides and no isobath round any of them. The middle line passes 7 to 67 m from them |
| pit (6399, 6114) 140.8 m | not a pit: flat floor of the main basin, the same 140.8 m at two more soundings within 500 m, no isobath |
| banks (2765, 5936) 4.1 m and (4067, 4961) 3.2 m | rings 10 and 9 m across, 26 and 54 m from the shore: single rocks rather than banks |
| bank (6445, 5075) 8.6 m | a real ring of 80 m, but only 0.5 m above its 9.1 m isobath and at the end of a spur of the shore |
| banks (1798, 5233), (2056, 5234), (2238, 5145), (6763, 5462) | good: a closed isobath and the shallowest sounding in it |

The 3 candidates (962, 4559), (2128, 5170), (6841, 5374) each hold a sounding equal to the level of their ring (18.2, 9.1, 18.2 m), and the probe says "no extremum". By I2 such a sounding is on the shoal side.
Not found, open isobath (S3): the spur (6560, 5250) with 12.8 and 11.4 m in a bend of the 18.2 m isobath; the pocket (6740, 5135) with 20.1 m between two spurs, open to the north.

Commands, in `data/demo259/film3` (P = `build/release` with the probes, W = `tools/demo`):

    $P/landform_object_probe --gate --chart US5AK1NB.chart > forms.txt
    $P/isobath_channel_probe --chart US5AK1NB.chart --out pairs.txt
    $P/leadline export US5AK1NB.chart conf --format glb
    uv run --with numpy --with shapely python -I $W/film_forms.py US5AK1NB.chart scene.npz forms.txt pairs.txt out.thalwegs conf.surface.glb forms.npz
    blender -b -P $W/film.py -- scene.npz forms.npz raw 15,22,26.5,66 100 32
    uv run --with numpy --with pillow python -I $W/captions.py raw out 15,22,26.5,66

**After review:** the soundings and isobaths of the chart stay drawn on the sheet through scene 2 (soundings at 65 % once the forms light up); they lie a little over the slope towards the camera so as not to sink into it. The bottom goes back to blue
at 69..73 s for the end frame. Seen at 10.8, 15, 26.5 and 76 s. Flaws left: soundings overlap in the mouth of the bay, a few on steep slopes are cut. Corners of the main line are the engine's and are not touched here.

**Charted data in two colours (author, 2026-12-26).** Scene 1 is dim water and land with the soundings (yellow points) and then the charted isobaths (pink, depth on the line). Both stay to the end of the film, thinner; the computed isobaths are thin and pale. The sheet of scene 2 is
dark now, without bands of depth. Counts in the caption are read from the chart: 692 soundings, 7 levels (0, the shore side, to 73.1 m).
Every sounding has its point. Numbers are chosen for the picture only: shallowest first, then what fits; none on another number, a point or an isobath: 147 in scene 1, of them 133 stay in scene 2, where they were chosen to be free in 8 views of it.
In the narrow mouth and close to the shore none fits. Seen: 2.2, 7, 14.5, 35, 50, 66 s.
