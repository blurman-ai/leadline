# #259 Navigation Cut — Shot List

- Cut: **Navigation cut**, 2:30–2:50 (English), 1920×1080, 30 fps.
- Primary place: **Lituya Bay, Alaska (NOAA ENC US5AK1NB)**, land from USGS 3DEP.
  Existing scene data: `data/demo259/film4/{scene.npz,forms.npz}`.
- Tide cut-in (author-accepted 2026-12-29, [#309](../../backlog/completed/309_tide_window_appraisal.md)):
  **Cooper River above Charleston, SC (US5SC1LO)**, 32.9727 N 79.9175 W, NOAA station 8664022.
- Vertical scale: **sea ×7, land ×2** (slopes stay readable, never ×30).
- Depth colour: **classified bands** bounded by isobaths, evaluated per surface location
  (not interpolated vertex RGB), per [CARTOGRAPHIC_RESEARCH.md](../259_film_handoff/CARTOGRAPHIC_RESEARCH.md).
  No plotting-library charts or working notes in the frame.
- Corner plate on every depth-bearing frame (BRIEF §0.5):
  `Advisory reconstruction — not authoritative navigation depth`.
- Narration rule: sentences of 8–10 words. Caveat spoken once, in Scene 6 (Confidence).

## Shot list

| # | Time | Scene | Duration | Camera | On screen | Must-land? | Narration (8–10 words) |
|---|---|---|---|---|---|---|---|
| 1 | 0:00–0:20 | The refusal | 20 s | Top-down slowly drifting over the bay | Flat chart, DEPARE band painted red as a whole, route check refuses. Vessel 12.5 m draught vs 10–20 m band. | Hook | The chart says no. Ships go here every day. |
| 2 | 0:20–0:40 | What the chart knows | 20 s | High oblique tilt down from top-down | Soundings (692) and charted contours (7 levels) light up across the sheet; everything between them is blank. | — | Only these points and lines are measured. |
| 3 | 0:40–0:52 | Chart rises into relief | 12 s | Smooth dolly-in, 3/4 bay view (`el 34°`) | Flat sheet drops to seabed depths and land rises; **charted soundings and contours stay pinned at exact positions and glow**. | **YES (#1)** | The chart rises. Every measured point stays fixed. |
| 4 | 0:52–1:04 | The mesh and elastic surface | 12 s | Close-up over a clean bay interior | Show node insertion first, then hold the same refined mesh and camera through the elastic solve. Chart points and lines stay pinned as the seabed takes shape between them. Reuse the solve shot in the Engine cut with fixed and free nodes labelled. | — | The seabed takes shape between the fixed chart points. |
| 5 | 1:04–1:24 | Geomorphology principles | 20 s | Slow arc along headland → bay → slope break | Four visual rules ([GEOMORPH_PRINCIPLES.md](../../docs/GEOMORPH_PRINCIPLES.md)) shown directly on the seabed as clean normal/profile glyphs, no formulas: **(P1)** monotone slope across shelf break (no overshoot trough), **(P2/P10)** concave-down coastal profile (steeper shallow, gentler deep), **(P3)** steeper off headlands vs gentler in bays, **(P8)** smooth along contours/channels rather than bleeding across them. | **YES (principles)** | It is not blind smoothing. Four seabed rules guide it. |
| 6 | 1:24–1:44 | Shelf to channel | 20 s | Steady oblique push along the main reach | **A glowing cutting plane travels through the relief: flat naive shelf turns into the reconstructed channel in one frame.** Classified bands appear behind the plane. | **YES (#2)** | One plane sweeps through. Flat shelf becomes a channel. |
| 7 | 1:44–2:00 | Landforms & bay thalwegs | 16 s | Slight orbit across the bay | Channel, bank and pit labelled directly on the surface (P5/P6/P7). **In evidence-empty bays, expected thalwegs (#118, `<out>.iso.thalwegs`) trace the skeleton across flat triangles/edges down to confirmed depths** — dashed to stay distinct from source-supported axes (Thibault & Gold 2000; Moretti & Orlandini 2008). | — | Flat triangles reveal the hidden valley axis in bays. |
| 8 | 2:00–2:18 | Waterline isobath | 18 s | Low 3/4 angle looking down the basin | **Water level drops to 40 m. The water–seabed intersection draws the isobath as a glowing shoreline on the surface itself.** | **YES (#3)** | Drop the water. The shoreline is the isobath. |
| 9 | 2:18–2:32 | Known and assumed | 14 s | Pull back to full bay | Confidence layer wipes across the surface: near data vs assumed between contours. Caveat spoken once. | — | Green sits near data. Grey is only assumed. |
| 10 | 2:32–2:48 | The answer + tide | 16 s | Lituya resolves → cut to Cooper River (US5SC1LO) | Band resolved into passable and shallow water. Tide cut-in: 1 Jan 2027, 05:55–12:13 UTC, high water 1.36 m at 09:12; route is **Caution** (confidence 0.09). Do not call passage safe. | #309 | Water rises. A caution window opens for six hours. |
| 11 | 2:48–2:58 | Close | 10 s | Slow pull-back over Lituya Bay | Full bay with land and advisory plate. Credits: C++, public NOAA/USGS data, code written with AI agents. | — | Built in C++ on public charts, with AI agents. |

## Three still renders for author approval (before any animation)

1. `shot1_chart_rises.png` — Shot 3: chart risen into relief, 692 soundings and 7 charted contour levels glowing on top of classified bathymetric bands.
2. `shot2_cutting_plane.png` — Shot 5: glowing cutting plane mid-sweep dividing naive triangulation (flat shelf, visible coarse wireframe) from reconstructed surface (shaped channel, classified bands, 10 m computed isobaths).
3. `shot3_waterline_drop.png` — Shot 7: water lowered to 40 m depth; translucent water surface meets the seabed along a glowing shoreline contour drawn directly on the relief.

All three are rendered from real program output (`data/demo259/film4/scene.npz` and `forms.npz`) in Blender 5.0.1 (EEVEE) at 1920×1080.

## Mandatory Before/After Visual Demos (Author, 2026-12-29)

Every technique below is shown as a **matched `WITHOUT → WITH` pair** (same place, same camera, same depth scale),
with an on-screen source chip and one short line naming what changed:

| # | Technique | Without | With (what changes on screen) | Source |
|---|---|---|---|---|
| 1 | **Elastic plate (shared with the Engine cut)** | Inserted vertices on the refined TIN at their starting depths | The same vertices at their solved depths, with chart points pinned in both views | Smith & Wessel 1990 |
| 2 | **Anisotropic field (P8)** | Isotropic smoothing bleeds across channel rims and crests | Ellipses align along contour/channel strike; cross-slope edges stay crisp | Merwade et al. 2006 |
| 3 | **Thalwegs & channel beds (#118, #255, #258)** | Flat shelf / artificial sill in bays and between walls | Expected thalweg draws through flat triangles; bed drops along the channel axis | Thibault & Gold 2000; Guilbert & Zhang 2012 |
| 4 | **Source-isobath corner smoothing** *(experimental, display-only)* | Angular generalized polylines from chart encoding | Catmull–Rom curves through the original vertices (#231 library) | Yuksel, Schaefer & Keyser 2011 |
| 5 | **Final computed-isobath smoothness** | Angular / kinked contours on naive or unguided surface | Smooth contours after P1 (no overshoot) + P8 + elastic relaxation | Fritsch & Carlson 1980; Merwade 2006 |
| 6 | **Vertical quay walls (P4, #264, open)** | Current product has a shallow ramp at the quay | Intended hard break-edge with two depths; product pair pending #264 | IHO S-4 / S-57 (`SLCONS`/`COALNE`) |

The [review stills](GALLERY.md#isolated-comparisons-for-visual-review) include individual P1, P2/P10, P8 and
channel-bed toggles. The final START → FINAL reveal covers the complete pipeline.

## Known limits carried forward

- Side channel of #304 is not framed in the hero shots until repaired.
- Cooper River tide scene uses draught 7.5 m, margin 1 m (not the 12.5 m hook). "Ships go here every day" is not verified for Cooper River.
- Confidence at the deciding point in Cooper River is 0.09 (Caution, never Go).
