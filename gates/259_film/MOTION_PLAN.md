# #259 — motion plan for the navigation film

Gate 6 plan for the reordered [screenplay](NAVIGATION_SCREENPLAY.md). The durations in
“Animatic” come from the delivered voice and edit. The motion times below mark the actions within
those shots. Use the gold chart data, fixed camera comparisons and recorded track throughout.
Gate 5 used individual timing stills and still-based bridges. Gate 6 uses the same 24 rest images.

## Render measurements

Blender 5.0.1, Cycles with OptiX on the RTX 4060 Laptop GPU, 1920×1080, 96 samples,
four Blender threads, `nice -n 12`. These are wall times from one process per still,
including scene setup and file writing. The timer starts after acquisition of the shared GPU lock.

| Single frame | Renderer and input | Wall time |
|---|---|---:|
| `f2b` | `shot.py favorite bed OBLIQUE`, track and isobaths | 33.38 s |
| `f3b` | `shot.py lmoee bed OBLIQUE`, isobaths | 21.94 s |
| `head` | `shot.py lituya bed SHORE`, two measured profiles | 22.51 s |
| `f4` | `shot.py cooper confidence OBLIQUE`, bend marker | 22.41 s |
| `el` | `elastic.py`, full bend on the right, 24-cell four-point fixture | 22.68 s |
| `wat` | `shot.py lituya bed DROP drop=120 post=4450:6540` | 21.02 s |
| Water bridge at datum | `shot.py lituya bed DROP drop=0` | 57.88 s |
| Cooper River product plan | `shot.py cooper plan-bed PLAN lines` | 27.65 s |
| Cooper River product relief | `shot.py cooper bed OBLIQUE` | 25.39 s |

The full water plane took longer than the 120 ft slice. They were measured under different
host loads, so use the full observed span for production planning. The Louisiana section
projection took 5.53 s without rendering pixels. Render logs are in the animatic work folder.

## Shots

“Plate” below is a cached still composited in the edit. “Proxy” means a measured still with
similar scene work used for budgeting. Pillow and FFmpeg compositing, section drawing and cards
use the CPU. The times in the right column are per GPU still where a new plate or frame is needed.

| # / still | Animatic (s) | Gate 6 action and duration | Script and inputs | GPU basis |
|---|---:|---|---|---|
| 01 `f0` | 10.17 | Over 4.25 s, follow the AIS departure from the berth to the start of the first break. The moving marker stops beside the first sign. | `motion_navigation.py`, Cooper PLAN, AIS and chart break coordinates | Port plate. Cooper proxy 22.41 s |
| 02 `k1` | 10.13 | Over 1.07 s, push toward the marked bend and settle on its plan. The bend stays registered during the change of view. | `shot.py cooperport gochart PLAN` without lettering, `motion_navigation.py`, accepted bend card | Cooper proxy 22.41 s |
| 03 `lead` | 12.87 | On “layer”, wipe the computed half in from the right over 1.25 s. Hold the original chart, the gold data across the divider and both fixed labels. | `shot.py cooper plan-bed PLAN lines`, `card.py`, `motion_navigation.py` | 27.65 s for the added plan |
| 04 `f2a` | 11.03 | Over 1.55 s, highlight the recorded cruise ship track across the red band on the fixed camera. | `motion_navigation.py`, Favorite Channel OBLIQUE and AIS reports | Favorite proxy 33.38 s |
| 05 `f2b` | 11.67 | When the voice names the deep water, dissolve to the rebuilt relief in 1.07 s, on the same camera and track. | `shot.py favorite bed OBLIQUE`, `motion_navigation.py` | 33.38 s |
| 06 `el` | 14.27 | In 2.57 s, switch from the flat fixture to the first solved sheet, then bend through the independently solved tension states. The corner depths and left sheet stay fixed. | `elastic_export.cpp`, `elastic_mesh.py`, `elastic.py sequence=…` | 22.68 s |
| 07 `p1` | 10.20 | Trace the white profile for 1.80 s as the bed keeps going down. Hold both profiles and the charted depths. | `section.py rule` and `motion_navigation.py` | CPU |
| 08 `l6` | 4.97 | In 2.30 s, trace the bottom over the unsupported red pit, between the same gold depths. | `section.py rule` and `motion_navigation.py` | CPU |
| 09 `p2` | 4.77 | Over 3.60 s, trace the computed profile from the steep shore into its gentler offshore part. | `section.py rule`, Lituya TIN cuts and `motion_navigation.py` | CPU |
| 10 `head` | 6.73 | Over 3.38 s, trace each equal-length transect in turn, from shore to the measured depth. | `shot.py lituya bed SHORE cut=…` and `motion_navigation.py` | 22.51 s |
| 11 `p8` | 6.40 | Over 2.20 s, emphasize the unsupported loop as the voice names it. Hold both halves for the comparison. | `shot.py`, `strike_pair.py` and `motion_navigation.py` | Lituya proxy 22.51 s per plate |
| 12 `bay` | 5.90 | Trace the deep axis for 1.45 s. The callouts for the bank and pit stay in place. | `shot.py lituya bed BAY axis=lituya`, `card.py` and `motion_navigation.py` | Lituya proxy 22.51 s |
| 13 `wat` | 10.83 | On “lower”, drop the water plane from chart datum to 120 ft below it over 2 s. The new shoreline is the TIN intersection. Hold the measured endpoint and ruler. | `shot.py water-sequence=…`, `notes.py` and `motion_navigation.py` | 21.02–57.88 s at the measured endpoints |
| 14 `f3a` | 7.57 | Hold the flat-triangle break. Over 1.12 s, emphasize the shallow join between the banks. | `shot.py lmoeenaive bed OBLIQUE` and `motion_navigation.py` | Louisiana proxy 21.94 s |
| 15 `f3b` | 4.40 | Dissolve in 1.07 s to the rebuilt channel as the voice names the deep water. The camera stays locked. | `shot.py lmoee bed OBLIQUE` and `motion_navigation.py` | 21.94 s |
| 16 `cut` | 6.37 | Introduce the actual cross-section trace on the channel plan before cutting to the section. Trace the deeper bed for 1.65 s between the charted crossings. | `shot.py project-only`, `section.py rule`, `motion_navigation.py` | CPU section; 5.53 s one-time projection |
| 17 `met` | 8.27 | Reveal the fifteen method tiles in order over 4.35 s. Hold the title, method names and sources. | `methods.py frames`, `methods.sh` and `motion_navigation.py` | CPU |
| 18 `f1` | 13.73 | Return to the Cooper bend. Over 2.10 s, reveal the computed contours and the smaller red area, with charted marks fixed. | `shot.py cooper nogo OBLIQUE need=7.4824 lines`, `motion_navigation.py` | Cooper proxy 22.41 s per plate |
| 19 `f4` | 10.50 | On “trust”, dissolve over 1.07 s to the continuous support field. Hold the bend ring and confidence scale. | `shot.py cooper confidence OBLIQUE`, `card.py` and `motion_navigation.py` | 22.41 s |
| 20 `f5b` | 7.33 | Over 4.10 s, emphasize the red crosses as the officer crosses out the shallows, then emphasize the deeper hops on the same plan. | `shot.py cooperport chart BEND`, `port.py` and `motion_navigation.py` | Port plate. Cooper proxy 22.41 s |
| 21 `f5` | 8.77 | Over 2 s, raise both waterlines and both bows together on one scale from chart datum to the departure tide. Hold the seabed, band and chart datum in place. | `port.py f5-sequence` and `motion_navigation.py` | CPU |
| 22 `f6` | 9.50 | Over 3 s, trace the same recorded departure through both chart breaks on the rebuilt half. Hold both at the same scale and tide. | `go_area.py`, `port.py f6`, AIS and `motion_navigation.py` | Two port plates. Cooper proxy 22.41 s each |
| 23 `get` | 12.57 | Reveal the four same-bend pictures individually in 0.34 s each, on “contours”, “seabed”, “how far” and “where”. The caption for each holds in place. | `card.py` and `motion_navigation.py` | Added relief 25.39 s. Other plates reused |
| 24 `cr` | 5.20 | Hold the sources while the closing sentence is read. | `card.py` over the cached bay plate | Cached plate |

## Transitions

The two views of Lituya Bay use different cameras. The cut into `wat` lands at datum
on the locked DROP camera. The water starts down when the voice names the movement.

| From → to | Edit / seconds | What carries through |
|---|---|---|
| 01 → 02 | Push into the bend, then blend to its plan / 1.07 | The Cooper River bend becomes the marked place where the first question is tested. |
| 02 → 03 | Locked wipe from the right / 1.25 | The bend and the charted marks stay fixed as the computed contours enter the right half. |
| 03 → 04 | Dissolve / 1.07 | The added contours raise the question of why depth between charted lines matters. The wide Alaska band provides the case. |
| 04 → 05 | Locked dissolve / 1.07 | The island, soundings and recorded cruise ship track stay fixed in the chart. The red gives way to the rebuilt depths. |
| 05 → 06 | Cut / 0 | The deep soundings that open the band become the fixed points that the surface has to pass through. |
| 06 → 07 | Cut / 0 | The fold and the gold constraints carry into a real bay section. |
| 07 → 08 | Cut / 0 | A false red trough becomes a second test of a hollow without chart support. |
| 08 → 09 | Cut / 0 | The gold marks and the difference between red and white stay the reading device. The question becomes how the shore slopes. |
| 09 → 10 | Cut / 0 | The shore-to-offshore profile becomes two equal-distance profiles. |
| 10 → 11 | Cut / 0 | The Lituya shore and its white contours carry into the alongshore comparison. |
| 11 → 12 | Cut / 0 | Those contours go from the close comparison to the same bay and its deep axis. |
| 12 → 13 | Cut to datum on DROP, then moving TIN cut / 2.00 | The bay’s shore becomes the fixed reference while the waterline changes. |
| 13 → 14 | Cut / 0 | The line that describes one depth leads to where a channel loses depth between charted marks. |
| 14 → 15 | Locked dissolve / 1.07 | Both banks, the charted marks and the same Louisiana camera locate the change in the middle. |
| 15 → 16 | Reveal the trace, then cut to section / 1.07 | The trace uses easting 3600 m, northings 4500–5350 m, from the actual section command and projected onto that TIN. |
| 16 → 17 | Dissolve / 1.07 | The channel bed and red/white comparisons reappear among the published methods. |
| 17 → 18 | Dissolve / 1.07 | The methods return to the bend ring from frame 02. |
| 18 → 19 | Locked dissolve / 1.07 | The ring, chart points and contour geometry stay while the question changes from depth to support. |
| 19 → 20 | Cut / 0 | The nearby charted depths become the points an officer checks individually at the same bend. |
| 20 → 21 | Cut / 0 | The hand check’s tide-adjusted depth test becomes visible as clearance under one hull. |
| 21 → 22 | Cut / 0 | The chart/rebuilt split and one tide carry into the opening river reach and the two chart breaks. The close uses two strips of the PAIR camera. |
| 22 → 23 | Cut / 0 | The tide and ship clearance lead into the four views of the same bend. |
| 23 → 24 | Cut / 0 | The four outputs lead to the charts, tide, tracks and literature that support them. |

## Calculated states and resumption

- The sheet sequence uses the same four chart points and the 24-cell fixture. The flat
  triangles and the first solved surface are two finished states, joined on the fixed camera.
  The bending then uses a fresh solve at each tension setting, through the original rest
  solution at scale 2. The geometry stays fixed during the blend into each resting plate.
- The water mesh is clipped to the original Lituya TIN. At each level the renderer intersects
  the TIN faces with the plane to draw the new shoreline. The endpoint uses the approved
  120 ft card, including its measured ruler and charted numbers.
- The bow diagram reads the measured tide, draught and beam used for the departure.
  One vertical scale applies to the vessel, water, chart band and measured section.
  The superstructure is schematic. Detailed upper works would require a ship drawing.
- Rule comparisons for real charts use finished TINs or section traces. A continuous
  surface change through a rule toggle would need independently solved states on those
  charts. Separate overlays and a fixed camera keep those comparisons readable.

The draft samples each calculated path at 50% size and six Cycles samples. The final samples
each moving path at 60 levels or solved states, with full-size Blender renders at 24 samples.
The full-size rest frames come from the cards. `motion_assets.py` and `motion_navigation.py`
resume by completed image and shot, respectively. See [the build commands](../../tools/film/README.md).

The final GPU runs took 21 min 18 s for the 60 water levels and 7 min 31 s for the
60 sheet states, plus 13 s for the flat reference and 46 s for the clean port plan.
These are measured wall times after acquiring the shared lock.
