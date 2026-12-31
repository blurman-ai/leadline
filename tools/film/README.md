# Film shots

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
24-frame sheet and the untitled transition plates. `voice.py` renders the product
name with the metal pronunciation of “lead” while the screenplay keeps its spelling.

### Motion edit

The navigation film uses the `v317/` run made at
`333c5480662d8c656c095a2b2ce01824f87d147a`. Its engine tree is the same as
the #317 fix at `4cd6c7ee41f4f2c8f9cbcab86248fc1074f9be85`. Keep the film on
this revision. If a surface or the fixture library needs rebuilding, archive that
revision into the render scratch directory and build there. Pass its source and
build directories to `motion_assets.py --engine-source … --engine-build …`.

Use the completed animatic work directory with its cards, untitled plates,
bridges, timeline and narration. The layer plates read the same v317 run inputs.
The sheet uses the approved four-point fixture and interpolates its vertex heights
with the `move` parameter. The cuts for the water drop and the methods sequence
use the retained takes from the previous edit, along with the sources card.

```sh
animatic=data/film259_style/animatic
motion=$(mktemp -d /tmp/claude-1000/leadline-motion.XXXXXX)
git show c35814aa:gates/259_film/film_navigation.mp4 > "$motion/previous.mp4"
ffmpeg -nostdin -i "$motion/previous.mp4" -vn -ac 1 -ar 16000 "$motion/voice.wav"
whisper-cli -ng -t 2 -l en -m /path/to/ggml-small.bin -f "$motion/voice.wav" -ojf -of "$motion/words"
python3 tools/film/navigation_cues.py "$motion/words.json" "$animatic" "$motion"
nice -n 12 uv run -q --no-project --with numpy --with pillow \
  python tools/film/navigation_plates.py "$motion" draft
nice -n 12 uv run -q --no-project --with numpy --with pillow \
  python tools/film/navigation_edit.py "$animatic" "$motion" "$motion/previous.mp4" draft
```

Review the half-size strips before repeating the two render commands with `final`.
Compare the stakes and the edges in the sheet throughout its bend. Check each
shot in frame strips sampled at 4 fps and 800 px wide. The Blender processes use
`v317/gpu.lock` and four threads. Completed plates and shot files are saved
atomically. Remove a shot file before rebuilding it after a cue or layer change.
The edit is in `$motion/final.mp4`. Remove the transient PNGs after review.
