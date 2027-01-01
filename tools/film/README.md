# Film shots

## Navigation film of 2027-01-01: one world

`world.py` is the scene for every seabed view: the flat chart and the relief are one mesh, and the isobaths are cut from it in
every frame. Run everything from one directory (used: `data/film259_world/`, ignored by git) that holds `in/` and `port/`, the program runs
of the steps below, and the maps.

1. `flat_map.py in/v317/lmoee.chart lmoee_map.png 0 7271 1200 8349 7271`, the same for `lituya_map.png` (`0 8697 1800 8349`);
   `flat_map.py port/cooperport.chart port_map.png -600 5600 0 11600 6200 7.4824 2571 7721 2282 5345`;
   `flat_map.py in/v317/favorite.chart strait_map.png 0 24000 8300 33300 8000 9.144 9780 25615`.
   The last numbers are the depth needed in metres and points in the depth areas that close the way.
2. `lmoee.thalwegs`: the program's deep axis of `lmoee.chart` (`leadline densify` writes it beside its output); `lituya.axis.json`: the lines of
   `lituya.thalwegs` by rank. `enc_to_chart.py` needs `geopandas` besides `pyogrio`: without it every layer reads as absent. `methods.py still met.png`: the sheet of methods.
3. `blender -b -P shot_river.py -- river_w 0 2220 1`, `shot_bay.py -- bay_w 0 1620 1`, `shot_strait.py -- strait 0 375 1`,
   `shot_sheet.py -- sheet 0 390 1`, `shot_port.py -- SCENE DIR 0 9999 1` for `hand`, `tide`, `ukcA`, `ukcB`, `duoA`, `duoB`, `four0` to `four3`,
   `open` into `open2`, `ship` into `ship3`. `tide_window.py` writes the hours for the panel of `tide`.
   Sections: the same seconds once more with `CUT=1` into `river_c` and `bay_c`, then `dissolve.py river_w river_c river3 ...` and
   `dissolve.py bay_w bay_c bay3 ...` with the times of `SHOWN` in the shot script. The plane of a section never moves.
   Finished frames are skipped, so a run may be split or resumed. `at 1.5 20` in place of the range gives stills. Up to four processes fill 8 GB.
4. `film_navigation.py clip NAME ...`, then `film_navigation.py film OUT.mp4`. `peek.py` puts chosen frames on one sheet.

The steps below make the program runs and the older cuts.

`style.py` holds the look the author approved on 2026-12-31 ([the film rules](../../docs/FILM.md)); the shot scripts hold no
colour or font. Run them in one working directory (used: `data/film259_style/`, ignored by git).

1. `<name>.chart`, `<name>.surface.glb` and `<name>.route/` come from `enc_to_chart.py`, `leadline export --format glb` and
   `leadline route`; cells, points and draught are in [#312](../../backlog/new/312_strait_closed_by_a_wide_band.md).
2. Land: USGS 3DEP `exportImage` tiles as `dl/<name>_t*.tif`, EPSG:4326, at most about 1500 px a side.
3. `geo.py favorite 30 27000 9000 33300`; `geo.py rudyerd 23500 35700 100 13500`.
4. Real ship tracks: `ais_fetch.sh <zip>` for each file (2017 June to August zones 8 and 9; 2019-07-16 to 20), then
   `ais_tracks.py` from `ais/`; `AIS_RAW` names the folder for raw rows. Source: MarineCadastre AIS, NOAA Office for
   Coastal Management.
5. `cooper_track.py` for the cargo ship at the Cooper River bend.
6. `storyboard.sh` (`clear.sh` and `notes.py` for the headland, the shore pair and the water drop, `methods.sh` for the methods sheet): `shot.py` (Blender 5.0.1, the official build: the distribution package has no GPU support), `section.py` for the sections and
   the tide, `elastic_export.cpp`, `elastic_mesh.py` and `elastic.py` for the four-point sheet, `card.py` for charted numbers, titles and the sheet.
7. `<name>.p1|p2|l6.surface.glb`, `lituyap8`: the same export by a scratch build with `rule_switch.patch` and
   `FILM_RULE_OFF=p1|p2|p8|l6`. Make them again whenever the engine changes, `<name>.surface.glb` with them. `lmoeenaive`, `lituyanaive`: `leadline export --surface naive`.
8. `must_have.py navigation|engineering SCREENPLAY.md` checks a screenplay against `gates/259_film/MUST_HAVE.md`; `card.py` runs the
   same check before it builds the sheet.
9. The way out of the port (`cooperport`, rows PORT and GO): `join_cells.py cooperport.chart US5SC1LO.000 US5SC1MO.000` joins the cell
   of the berth; `leadline export cooperport.chart cooperport.surface --format glb`; `geo.py cooperport -2700 6900 -1200 11600`; the tide of
   2024-07-16 from CO-OPS station 8664022 (predictions, MLLW, metric, json) as `cooperport_tide.json`;
   `go_area.py cooperport 7.6 .9144 cooperport_tide.json 19:40`; then `storyboard.sh port`. `shot.py` needs `cooperport.route/` from
   `leadline route` for its check of the track.
   `go_area.py` joins, measures and writes every number to `cooperport.go.json`: by the chart the go area is the whole depth areas (DEPARE, DRGARE)
   deep enough, by the rebuilt seabed the TIN cut exactly at the depth needed; the lane is tested by shrinking the area by half its width.
   Holes without a shallow face in them are left out of that test: they are slits up to 0.08 m2 between faces rounded to 1 cm, and shrinking opens them wide.
   The frames end at the head of the dredged reach (Range F): from there on the ENC has no 30 ft isobath on the west side for about 510 m (#318).
   The chart side does not use `faces_raw.csv`: `leadline route` marks faces of dredged areas on this chart as refused with depth 0.
   The go area starts 187 m off the berth: the berth itself lies in a charted 12 to 18 ft area (3.6 to 5.4 m) and the ship lay there at 24.9 ft.

What is display only: land heights under water are lowered so that they do not pierce the seabed; the line is
a real cruise ship's AIS track, F0040 of 2019-07-18 and R0012 of 2017-06-04 (the way in only), the reports joined point to point with
nothing smoothed. None of it lies in refused faces of the
rebuilt surface; on the closed frame 128 of 466 and 52 of 304 of its points do, and there it is drawn on top of the red. The program is not a route planner. It is drawn at
one level, the shallowest bed under it, without a shadow: at water level it seemed to slide over the land, and on the
bed itself a straight leg looked bent. The seabed is the program's TIN and the
isobaths are cut from it. Sea and land have different vertical scales, kept in `style.py`. Confidence is `_SUPPORT` of
the export (#315), untouched.

The four-point sheet: depths of 26 and 131 ft (8 and 40 m) at the corners of a square of 1 km. The engine solves it with
24 cells to the spacing of the soundings instead of 6, because with 23 nodes the rim and the threads show corners. The
middle of the fold lies at 8.0 m on the triangles and at 23.7 m on the sheet (6 cells: 22.2 m; 48 cells: 24.0 m).
`elastic.py sequence=…` reads independently solved meshes and checks the four corner depths
against the approved fixture before drawing each state.

The animatic: `voice.py gates/259_film/NAVIGATION_SCREENPLAY.md data/film259_style/animatic/voice 1.0` (Python 3.12, `kokoro`,
`torch==2.11.0` for CPU; torch 2.16 breaks `curated_transformers`), then `animatic.py`. `VOICE_SHOTS="f0 k1"` voices only those shots.

For the product cards, run `storyboard.sh product` from the render directory. The plan
shows the computed isobaths on the same plane and camera as the original chart. The
oblique shares the no-go and confidence camera. Run `card.py --plates` to make the
25-frame sheet and the untitled transition plates. `voice.py` renders the product
name with the metal pronunciation of “lead” while the screenplay keeps its spelling.

### Motion edit

The navigation film uses the `v317/` run made at
`333c5480662d8c656c095a2b2ce01824f87d147a`. Its engine tree is the same as
the #317 fix at `4cd6c7ee41f4f2c8f9cbcab86248fc1074f9be85`. Keep the film on
this revision. If a surface or the fixture library needs rebuilding, archive that
revision into the render scratch directory and build there. Pass its source and
build directories to `motion_assets.py --engine-source … --engine-build …`.

Copy the completed animatic work directory with its cards, untitled plates,
bridges, timeline and narration into a render scratch directory. The layer plates read the same v317 run inputs.
The sheet uses the approved four-point fixture and interpolates its vertex heights with
`move`. The water drop is retained as encoded video. Each port and strait track uses a
single cream raster, revealed along the AIS positions. The directional white symbol
is a separate overlay.

For the viewer shot, the native Inland S-57 cell comes from the **master** engine at
`233e5d0ed5efa7c3a5fe0dbd4960c5e4d177f481`. The other shots use v317.
NOAA US5SC1LO, through update 003, is the chart used in both captures. Run
`tools/enc_to_chart.py` on its original base file with those updates beside it, then
`leadline export US5SC1LO.chart SC1LO 0.9144 --format s57`. The engine uses the requested
3 ft interval within the charted brackets. The direct cell is `0TASC1LO.000` and its
SHA-256 is `912717fedfa82400173b8838b82e7b05b3a02d5ee94f75ddcc3e6775a334f0e5`.

OpenCPN 5.12.4 shows both states at 32.972° N, 79.925° W, 0.48 pixels per
projected metre (1:6,600 in OpenCPN), with quilted ENC, depths in feet and
the canvas’s Show Depth Units setting off.
Use a 1,920 × 900 display for the full chart window and reserve the upper 180 pixels
of the film for the editorial title. Use the same ENC category, camera and scale with
both registered cell sets. The film uses those two [native captures](../../gates/259_film/opencpn/).
S-101 is also an export format. The viewer shot demonstrates S-57.
See [the OpenCPN controls](../../gates/320_s57_GALLERY.md) for the viewer setup.

```sh
repo=$(git rev-parse --show-toplevel)
animatic="$repo/data/film259_style/animatic"
motion=$(mktemp -d /tmp/claude-1000/leadline-motion.XXXXXX)
cp -a "$animatic" "$motion/animatic"
git show 233e5d0e:gates/259_film/film_navigation.mp4 > "$motion/previous.mp4"
git show 233e5d0e:gates/259_film/MOTION_CUES.md > "$motion/previous-cues.md"
cp "$repo/gates/259_film/opencpn/off.png" "$motion/animatic/titled/sb/open-off.png"
cp "$repo/gates/259_film/opencpn/on.png" "$motion/animatic/titled/sb/open-on.png"
(cd "$motion/animatic/titled" && uv run -q --no-project --with pillow   python "$repo/tools/film/card.py" --plates)
```

Generate only `open.wav` with `VOICE_SHOTS=open` and the animatic voice command.
Use local Whisper with JSON token output on `open.wav` and the original `p1.wav`,
`f3a.wav` and `cut.wav`. Put the readbacks in `$motion/voice` as `<shot>-asr.json`,
alongside `open.wav`. Keep the original animatic PCM for the other shots.

```sh
uv run -q --no-project --with pillow python tools/film/navigation_revision.py   "$motion" "$animatic" "$motion/previous-cues.md" "$motion/voice"
nice -n 12 uv run -q --no-project --with numpy --with pillow python tools/film/navigation_plates.py   "$motion" draft port-before port-breaks pair-breaks pair-open bend-plain strait-chart   strait-band strait-open delta-flat bend-closed hand-chart el
nice -n 12 uv run -q --no-project --with numpy --with pillow python tools/film/navigation_edit.py   "$motion/animatic" "$motion" "$motion/previous.mp4" draft
```

Check the half-size strips before substituting `final` in the two render commands.
The resulting film is `$motion/final.mp4`. Review the cuts and the ending states in
4 fps strips, with images 800 px wide. Blender uses the shared `v317/gpu.lock` and
four threads. The edit resumes from complete plates and encoded takes.

```sh
uv run -q --no-project --with numpy --with pillow python tools/film/navigation_audit.py   "$motion/animatic" "$motion" gates/259_film/MOTION_MATCH.md   gates/259_film/storyboard_navigation.jpg
```

To reproduce the follow-up review cut, use the film and cue sheet from `d20297e9`
as `previous.mp4` and `previous-cues.md`. Generate the new timeline using
`navigation_revision.py "$motion" --review "$motion/previous-cues.md"`.
Render `port-before port-breaks pair-muted pair-breaks pair-open bend-plain
strait-chart strait-band strait-open bend-chart` for the revised takes. Pass
`--copy-audio` to the edit and `--reviewed-video "$motion/previous.mp4"` to the
endpoint audit. The unchanged takes and narration use the reviewed packets.
