# #259 — motion plan for the navigation film

Gate 6 plan for the reordered [screenplay](NAVIGATION_SCREENPLAY.md). The durations in
“Animatic” come from the delivered voice and edit. The motion times are proposals within
those shots. Use the gold chart data, fixed camera comparisons and recorded track throughout.
Gate 5 used individual timing stills and still-based bridges.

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
| 01 `f0` | 10.17 | Over 3 s, reveal the departure track in time order up to the two breaks and show the no-entry signs. Hold the map. | `shot.py` port PLAN, `port.py f0`, tracked-point mask in edit | Port plate. Cooper proxy 22.41 s |
| 02 `k1` | 10.43 | Finish the 1.07 s push at the bend ring. Hold gold soundings and contours with the chart flat. | `shot.py cooper chart PLAN`, `card.py`, `animatic.py` crop | Cooper proxy 22.41 s |
| 03 `lead` | 11.03 | Wipe the added contours in from the right to the center in 1.07 s. Hold the product name and the side-by-side chart and output on the same camera. | `shot.py cooper plan-bed PLAN lines`, `card.py`, `animatic.py` | 27.65 s for the added plan |
| 04 `f2a` | 11.03 | Over 2 s, reveal the cruise ship track through the conservative red area on the fixed camera. Hold the crossed band. | `shot.py favorite band OBLIQUE`, AIS-track mask in edit | Favorite proxy 33.38 s |
| 05 `f2b` | 11.67 | Over 1.07 s, switch from the band to the rebuilt relief with the same track, then hold. | `shot.py favorite bed OBLIQUE`, `card.py`, fixed-camera dissolve | 33.38 s |
| 06 `el` | 13.37 | In 3 s, bend the right sheet from the folded state to its solved state. Keep the left sheet and all four corner depths fixed. | `elastic_export.cpp`, `elastic_mesh.py`, `elastic.py move=0…1` | 22.68 s |
| 07 `p1` | 10.20 | In 2 s, bring the corrected profile into view over the red trough. Hold both states and the fixed depth marks. | `section.py rule`, Lituya P1 pair; split red/white layers | CPU |
| 08 `l6` | 4.97 | In 2 s, reveal the corrected bottom over the unsupported deeper pit, between the same gold depths. | `section.py rule`, Lituya L6 pair; split layers | CPU |
| 09 `p2` | 4.77 | Over 2 s, draw the white profile from the steep shore into its gentler offshore part. Leave the straight joins visible. | `section.py rule`, naive and rebuilt Lituya TIN cuts | CPU |
| 10 `head` | 6.73 | Trace the two equal rulers and their profiles together over 2 s, stopping at the two measured depths. | `shot.py lituya bed SHORE cut=…`, `notes.py` overlays | 22.51 s |
| 11 `p8` | 6.40 | Over 2 s, emphasize the unsupported loop on the left and the corresponding alongshore reach on the right. Hold the two halves. | `shot.py`, `strike_pair.py`, cropped contour masks | Lituya proxy 22.51 s per plate |
| 12 `bay` | 6.10 | Reveal the deep axis from one end to the other in 2 s. Then hold the bank and pit callouts. | `shot.py lituya bed BAY axis=lituya`, `card.py`, projected path mask | Lituya proxy 22.51 s |
| 13 `wat` | 10.83 | At the locked DROP camera, lower the plane from chart datum to 120 ft below it in 2 s. The exposed bed and the shoreline follow the TIN. | `shot.py` depth-parameterized TIN clip and `notes.py` depth ruler | 21.02–57.88 s at the measured endpoints |
| 14 `f3a` | 7.57 | Hold the flat-triangle break. Over 1 s, emphasize the shallow join between the banks, then clear the emphasis. | `shot.py lmoeenaive bed OBLIQUE` and edit mask | Louisiana proxy 21.94 s |
| 15 `f3b` | 4.40 | Over 1.07 s, switch to the rebuilt channel on the locked camera. Hold its continuous bed. | `shot.py lmoee bed OBLIQUE`, locked dissolve | 21.94 s |
| 16 `cut` | 6.37 | Reveal the real cross-section trace over 1.07 s before the cut. On the section, uncover the white bed over 2 s, keeping the two charted crossings in view. | `shot.py project-only`, `section.py rule`, `animatic.py` | CPU section; 5.53 s one-time projection |
| 17 `met` | 8.27 | Reveal the fifteen method tiles in 5.32 s, then hold the sources and deterministic-methods title. | `methods.py frames`; `methods.sh` prepares its inputs | CPU |
| 18 `f1` | 13.73 | Restore the bend ring with the gold marks. Over 2 s, reveal the computed contours and the smaller red patch. | `shot.py cooper nogo OBLIQUE need=7.4824 lines`, masked plates | Cooper proxy 22.41 s per plate |
| 19 `f4` | 10.50 | Over 1.07 s, dissolve from depth and no-go colours to the continuous support field. Hold the bend ring. | `shot.py cooper confidence OBLIQUE`, `card.py`, fixed-camera dissolve | 22.41 s |
| 20 `f5b` | 7.33 | In 2 s, mark the shallow soundings, then highlight deeper soundings one at a time to show the hand check. | `shot.py cooperport chart BEND`, `port.py` with timed mark layers | Port plate. Cooper proxy 22.41 s |
| 21 `f5` | 8.77 | Over 2 s, raise water and bow together on both sides from datum to the departure tide. Hold the cross-section and tide at the measured comparison. | `port.py f5`, section and same-scale bow from one water-level argument | CPU |
| 22 `f6` | 9.50 | Over 2 s, show the chart strip and then the matched rebuilt strip. Hold both so each chart break can be compared at the same location. | `shot.py` port PAIR, `go_area.py` masks, `port.py f6` | Two port plates. Cooper proxy 22.41 s each |
| 23 `get` | 11.17 | Hold the four views of the bend while the voice names their outputs. | `card.py` composes four `shot.py` plates | Added relief 25.39 s. Other plates reused |
| 24 `cr` | 5.17 | Hold the complete sources card while the closing line is read. | `card.py` over the cached bay plate | Cached plate |

## Transitions

Durations are for the animatic. The two Lituya pictures of the whole bay and the water
use different cameras. The bridge cuts to the old waterline on DROP, then dissolves to
the lower waterline on that exact camera. A moving TIN cut belongs to gate 6.

| From → to | Edit / seconds | What carries through |
|---|---|---|
| 01 → 02 | Push into the bend, then blend to its plan / 1.07 | The Cooper River bend becomes the marked place where the first question is tested. |
| 02 → 03 | Locked wipe from the right / 1.07 | The bend and the charted marks stay fixed as the computed contours enter the right half. |
| 03 → 04 | Dissolve / 1.07 | The added contours raise the question of why depth between charted lines matters. The wide Alaska band provides the case. |
| 04 → 05 | Locked dissolve / 1.07 | The island, soundings and recorded cruise ship track stay fixed in the chart. The red gives way to the rebuilt depths. |
| 05 → 06 | Cut / 0 | The deep soundings that open the band become the fixed points that the surface has to pass through. |
| 06 → 07 | Cut / 0 | The fold and the gold constraints carry into a real bay section. |
| 07 → 08 | Cut / 0 | A false red trough becomes a second test of a hollow without chart support. |
| 08 → 09 | Cut / 0 | The gold marks and the difference between red and white stay the reading device. The question becomes how the shore slopes. |
| 09 → 10 | Cut / 0 | The shore-to-offshore profile becomes two equal-distance profiles. |
| 10 → 11 | Cut / 0 | The Lituya shore and its white contours carry into the alongshore comparison. |
| 11 → 12 | Cut / 0 | Those contours go from the close comparison to the same bay and its deep axis. |
| 12 → 13 | Cut to datum on DROP, then locked dissolve / 1.07 | The bay’s shore becomes the fixed reference while the waterline changes. |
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

## Inputs still needed for motion

- `shot.py` writes one image per call. It already clips the water plane to the TIN and
  can draw the datum and 120 ft endpoints. A smooth drop needs a floating water-level input
  and a fresh TIN slice at each level rather than a lookup in pre-exported integer-foot
  contours. Reproject the ruler at that level. The animatic uses a matched-camera dissolve.
- The four-point fixture already supports `move`. The rule pairs for full chart TINs may have
  different triangulations. Their plate reveals and section-line overlays can be composited
  now. A continuous intermediate surface would require a correspondence on chart-preserving
  geometry and intermediate isobath extraction. The plan uses the tested plate comparisons.
- `shot.py` currently draws the full AIS path and axis. For time reveals, export the visible
  projected paths or render separate masks. Use AIS report order for the track. `port.py`
  currently flattens symbols, labels and arrows into the plate. Expose each as an overlay so
  the hand check can highlight its real sounding positions without implying a ship track.
- `port.py f5` currently reads one tide from the run. To raise the water, pass one level
  into both hull and water drawings and keep seabed and chart band fixed. The approved bow
  uses measured beam and draught with schematic upper works. Actual hull details would need
  the ship’s lines plan or another authorized scale drawing. A whole-reach comparison beyond
  the tested limits would need bathymetric coverage of the berth approach and dredged reach.
- `card.py` and `notes.py` flatten text with the picture. Expose their overlays for the
  motion shots so the legend and depths remain legible during reveals. Frames 01, 19 and 21
  paint gold data in `port.py` but leave the selected depth labels as metadata. Frame 18
  needs the depth, support and status of its marker from the same run for the final picture.

The proposed continuous Blender work is 90 sheet frames and 60 water frames at 30 fps.
At the measured rates that is about 55–92 minutes of serial GPU work. Allow roughly 7–17
minutes for 20–30 regenerated endpoint plates, using the measured 21–34 s range as a proxy
for plate preparation. The current plan therefore budgets about **1 h 05 min to 1 h 50 min**
for GPU rendering, plus CPU assembly and review. Profile a few water levels after gate 5
approval to narrow the range.
