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
6. `storyboard.sh`: `shot.py` (Blender 5.0.1, the official build: the distribution package has no GPU support), `section.py` for the sections and
   the tide, `elastic_export.cpp`, `elastic_mesh.py` and `elastic.py` for the four-point sheet, `card.py` for charted numbers, titles and the sheet.
7. `<name>.p1|p2|l6.surface.glb`, `lituyap8`: the same export by a scratch build with `rule_switch.patch` and
   `FILM_RULE_OFF=p1|p2|p8|l6`. Make them again whenever the engine changes, `<name>.surface.glb` with them. `lmoeenaive`, `lituyanaive`: `leadline export --surface naive`.
8. `must_have.py navigation|engineering SCREENPLAY.md` checks a screenplay against `gates/259_film/MUST_HAVE.md`; `card.py` runs the
   same check before it builds the sheet.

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
`move=0.5` on the command line of `elastic.py` draws the right model half way: heights go in a straight line from the
first state to the second.
