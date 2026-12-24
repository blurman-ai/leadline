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
