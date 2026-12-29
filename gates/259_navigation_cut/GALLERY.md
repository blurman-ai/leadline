# #259 Navigation Cut — Three Must-Land Stills

Rendered 2026-12-29 from real program output (`data/demo259/film4/{scene.npz,forms.npz}`, Lituya Bay,
NOAA ENC `US5AK1NB`, land from USGS 3DEP) in Blender 5.0.1 (EEVEE) at 1920×1080, vertical scale ×7 sea / ×2 land.
Classified bathymetric bands follow [CARTOGRAPHIC_RESEARCH.md](../259_film_handoff/CARTOGRAPHIC_RESEARCH.md).
Corner plates carry the BRIEF §0.5 advisory notice.

- Shot list: [SHOT_LIST.md](SHOT_LIST.md)
- Chart texture script: [render_enc_texture.py](../../tools/demo/render_enc_texture.py)
- Render script: [render_259_stills.py](../../tools/demo/render_259_stills.py)
- Overlay script: [overlay_259_stills.py](../../tools/demo/overlay_259_stills.py)

| File | Scene | What to check |
|---|---|---|
| [shot0_flat_chart.png](shot0_flat_chart.png) | Flat input chart | Authentic IHO S-52 / NOAA ENC day palette rendered directly from `US5AK1NB` (`scene.npz`): shallow darker blue, deep near-white, land paper, graticule, non-overlapping soundings and contour labels |
| [shot1_chart_rises.png](shot1_chart_rises.png) | Shot 3 — chart rises into relief | Depth-driven reveal: authentic chart paper on the shallows dissolves as depth drops (4–48 m), letting classified 3D blue bathymetric bands and 10 m isobaths emerge while dark chart numerals/contours stay crisp (`MULTIPLY`) and 692 soundings + 7 contours glow |
| [shot2_cutting_plane.png](shot2_cutting_plane.png) | Shot 5 — cutting plane | 50/50 split along bay axis: reconstructed surface with 10 m isobaths (left) vs coarse naive triangulation with wireframe (right); glowing cut line lies directly on the seabed without intersecting hills |
| [shot3_waterline_drop.png](shot3_waterline_drop.png) | Shot 7 — waterline isobath (40 m) | Glowing 40 m contour acts as shoreline directly on the relief, wrapping both main basin and isolated bank |
| [demo1_naive_vs_plate_pair.png](demo1_naive_vs_plate_pair.png) | Must-have demo — naive → elastic plate | Real `v_naive` rigid facets and kinked contours (left) vs real `leadline` tensioned biharmonic surface (right), same pinned soundings |

**Status:** PENDING author visual review before any animation.

**Note on Shot 3:** the translucent water plane is intentionally subtle so the seabed stays legible; if stronger
water reflection/gloss is desired during animation, increase `fres_w` / `gloss_w` weight in `render_259_stills.py`.
