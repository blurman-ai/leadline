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

## Isolated comparisons for visual review

Surface runs use `3c159c5e`, with the same solver, chart, contour levels and crop within each pair. Fainter strokes
encode lower exported confidence. The sampled separation is the distance from an ON segment midpoint to the nearest
OFF segment at the same depth. It describes this crop and does not measure accuracy against a survey.

| Review still | What changed | What the frame shows |
|---|---|---|
| [Mesh density](ab_mesh_density.png) | Library setting `cellsPerSpacing` 2 → 6 | 460 → 680 water triangle centers in the frame. On its offshore side (x 7550–7820, y 6450–6950 m), median edge length goes from 162.1 to 55.1 m. |
| [P1 slope control](ab_p1.png) | `--tension-fc-normal` 0 → 4 | Shape of the 5 m contour changes, with 27.4 m sampled separation. |
| [P1 contour curvature](ab_p1_navier.png) | `--tension-navier-contours` false → true | Independent second P1 comparison at the same site, 21.5 m at 5 m. |
| [P2/P10 profile](ab_p2_p10.png) | `--tension-adaptive-power` false → true | Fixed power 1 versus estimated power, 20.1 m at 5 m. |
| [P8 anisotropy](ab_p8_shallow.png) | `--tension-aniso` 0 → 1 | Shallow Lituya Bay crop, 35.0 m at 5 m. |
| [Channel bed](ab_channel_beds.png) | `--tension-channel-beds` false → true on US5LMOEE | A closed loop gives way to contours running along the reach. Changed connectivity makes a lateral shift number misleading. |
| [Expected thalweg](thalwegs_118.png) | Overlay from the Lituya `.iso.thalwegs` sidecar on the chart-only TIN | The dashed reach follows bay shape and joins the main axis. Solid strokes have chart-depth or channel support. |
| [Source-isobath curves](ab_source_curves.png) | Display the original 5.4 m source geometry or the #231 library curve | Same original vertices. Display-only experiment. The legacy CLI flag was removed in `2f4bdb1f`. |
| [Quay diagnostic](quay_264_current.png) | Current product profile through the #264 synthetic berth fixture | 1.69 / 7.09 / 10.76 m at 2 / 6 / 10 m from the wall, against the fixture's 12 m target. A completed wall comparison is pending #264. |

Reproduce the contour pairs with `leadline densify CHART OUT.iso 5 50 --uniform` (Lituya) or
`leadline densify CHART OUT.iso 0.6 9 --uniform` (US5LMOEE), adding the switch in the table, then plot with
`tools/demo/render_ab_isobaths.py`. Lituya P1 and P8 use `--box 6220 1845 350`; P2/P10 uses `--half 500` with
automatic crop selection; US5LMOEE uses `--box 4190 2088 220`. All contour runs reported I4 as 0/0.

The legacy density flag 0 → 2 gives identical contour records. The mesh probe therefore varies the library setting
directly. Both meshes preserve every sounding exactly. The same six positive contour endpoints in both meshes are
at 0 m where input contour and shore constraints meet. Record this D1 conflict separately from the mesh-density
effect. The #231 display comparison retains all positive source vertices and their levels.

**Note on Shot 3:** the translucent water plane is intentionally subtle so the seabed stays legible; if stronger
water reflection/gloss is desired during animation, increase `fres_w` / `gloss_w` weight in `render_259_stills.py`.
