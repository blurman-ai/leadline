# Style frame, draft

Draft scripts for gate 2 of [the film rules](../../docs/FILM.md). They become `style.py` after the author approves a
frame. Run them in one working directory (used: `data/film259_style/`, ignored by git).

1. `<name>.chart`, `<name>.surface.glb` and `<name>.route/` come from `enc_to_chart.py`, `leadline export --format glb` and
   `leadline route`; cells, points and draught are in [#312](../../backlog/new/312_strait_closed_by_a_wide_band.md).
2. Land: USGS 3DEP `exportImage` tiles as `dl/<name>_t*.tif`, EPSG:4326, at most about 1500 px a side.
3. `geo.py favorite 30 27000 9000 33300`; `geo.py rudyerd 23500 35700 100 13500`.
4. Legs, saved as `<name>.legs<CA>_<margin>.npy`, then copied to `<name>.legs.npy`:
   `G=240 CA=3 legs.py favorite 1500 185`; `CA=3 legs.py rudyerd 300 60`.
5. `blender -b -P scene.py -- <name> before|after <out.png> 100 128`. Needs the official Blender 5.0.1 build: the
   distribution package has no GPU support.
6. `label.py <name> before|after`.

What is display only: land heights under water are lowered so that they do not pierce the seabed; the route line is
straight legs with rounded turns from `legs.py`, over the program's own faces, and **not yet the program's route**
([#313](../../backlog/new/313_route_in_straight_legs.md)). 0 of its checked points are in refused faces. It is drawn at
one level, the shallowest bed under it, without a shadow: at water level it seemed to slide over the land, and on the
bed itself a straight leg looked bent. The seabed is the program's TIN and the
isobaths are cut from it. Sea and land have different vertical scales, printed on the frame.
