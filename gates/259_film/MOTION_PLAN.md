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

The full water plane took longer than the 120 ft slice. They were measured under different
host loads, so use the full observed span for production planning. The Louisiana section
projection took 5.53 s without rendering pixels. Render logs are in the animatic work folder.

## Shots

“Plate” below is a cached still composited in the edit. “Proxy” means a measured still with
similar scene work used for budgeting. Pillow and FFmpeg compositing, section drawing and cards
use the CPU. The times in the right column are per GPU still where a new plate or frame is needed.

| # / still | Animatic (s) | Gate 6 action and duration | Script and inputs | GPU basis |
|---|---:|---|---|---|
| 01 `f0` | 11.47 | Over 3 s, reveal the departure track in time order up to the two breaks and show the no-entry signs. Hold the map. | `shot.py` port PLAN, `port.py f0`, tracked-point mask in edit | Port plate. Cooper proxy 22.41 s |
| 02 `k1` | 12.20 | Finish the 1.07 s push at the bend ring. Hold gold soundings and contours with the chart flat. | `shot.py cooper chart PLAN`, `card.py`, `animatic.py` crop | Cooper proxy 22.41 s |
| 03 `f2a` | 13.67 | Over 2 s, reveal the cruise ship track through the conservative red area on the fixed camera. Hold the crossed band. | `shot.py favorite band OBLIQUE`, AIS-track mask in edit | Favorite proxy 33.38 s |
| 04 `f2b` | 10.60 | Over 1.07 s, switch from the band to the rebuilt relief with the same track, then hold. | `shot.py favorite bed OBLIQUE`, `card.py`, fixed-camera dissolve | 33.38 s |
| 05 `el` | 10.20 | In 3 s, bend the right sheet from the folded state to its solved state. Keep the left sheet and all four corner depths fixed. | `elastic_export.cpp`, `elastic_mesh.py`, `elastic.py move=0…1` | 22.68 s |
| 06 `p1` | 9.80 | In 2 s, bring the corrected profile into view over the red trough. Hold both states and the fixed depth marks. | `section.py rule`, Lituya P1 pair; split red/white layers | CPU |
| 07 `l6` | 5.83 | In 2 s, reveal the corrected bottom over the unsupported deeper pit, between the same gold depths. | `section.py rule`, Lituya L6 pair; split layers | CPU |
| 08 `p2` | 6.73 | Over 2 s, draw the white profile from the steep shore into its gentler offshore part. Leave the straight joins visible. | `section.py rule`, naive and rebuilt Lituya TIN cuts | CPU |
| 09 `head` | 6.57 | Trace the two equal rulers and their profiles together over 2 s, stopping at the two measured depths. | `shot.py lituya bed SHORE cut=…`, `notes.py` overlays | 22.51 s |
| 10 `p8` | 6.17 | Over 2 s, emphasize the unsupported loop on the left and the corresponding alongshore reach on the right. Hold the two halves. | `shot.py`, `strike_pair.py`, cropped contour masks | Lituya proxy 22.51 s per plate |
| 11 `bay` | 6.37 | Reveal the deep axis from one end to the other in 2 s. Then hold the bank and pit callouts. | `shot.py lituya bed BAY axis=lituya`, `card.py`, projected path mask | Lituya proxy 22.51 s |
| 12 `wat` | 10.50 | At the locked DROP camera, lower the plane from chart datum to 120 ft below it in 2 s. The exposed bed and the shoreline follow the TIN. | `shot.py` depth-parameterized TIN clip and `notes.py` depth ruler | 21.02–57.88 s at the measured endpoints |
| 13 `f3a` | 7.30 | Hold the flat-triangle break. Over 1 s, emphasize the shallow join between the banks, then clear the emphasis. | `shot.py lmoeenaive bed OBLIQUE` and edit mask | Louisiana proxy 21.94 s |
| 14 `f3b` | 6.57 | Over 1.07 s, switch to the rebuilt channel on the locked camera. Hold its continuous bed. | `shot.py lmoee bed OBLIQUE`, locked dissolve | 21.94 s |
| 15 `cut` | 7.53 | Reveal the real cross-section trace over 1.07 s before the cut. On the section, uncover the white bed over 2 s, keeping the two charted crossings in view. | `shot.py project-only`, `section.py rule`, `animatic.py` | CPU section; 5.53 s one-time projection |
| 16 `met` | 11.07 | Reveal the fifteen method tiles in 5.32 s, then hold the sources and deterministic-methods title. | `methods.py frames`; `methods.sh` prepares its inputs | CPU |
| 17 `f1` | 14.03 | Restore the bend ring with the gold marks. Over 2 s, reveal the computed contours and the smaller red patch. | `shot.py cooper nogo OBLIQUE need=7.4824 lines`, masked plates | Cooper proxy 22.41 s per plate |
| 18 `f4` | 13.83 | Over 1.07 s, dissolve from depth and no-go colours to the continuous support field. Hold the bend ring. | `shot.py cooper confidence OBLIQUE`, `card.py`, fixed-camera dissolve | 22.41 s |
| 19 `f5b` | 6.20 | In 2 s, mark the shallow soundings, then highlight deeper soundings one at a time to show the hand check. | `shot.py cooperport chart BEND`, `port.py` with timed mark layers | Port plate. Cooper proxy 22.41 s |
| 20 `f5` | 9.13 | Over 2 s, raise water and bow together on both sides from datum to the departure tide. Hold the cross-section and tide at the measured comparison. | `port.py f5`, section and same-scale bow from one water-level argument | CPU |
| 21 `f6` | 13.30 | Over 2 s, show the chart strip and then the matched rebuilt strip. Hold both so each chart break can be compared at the same location. | `shot.py` port PAIR, `go_area.py` masks, `port.py f6` | Two port plates. Cooper proxy 22.41 s each |
| 22 `cr` | 6.13 | Hold the complete sources card while the closing line is read. | `card.py` over the cached bay plate | Cached plate |

## Transitions

Durations are for the animatic. The two Lituya pictures of the whole bay and the water
use different cameras. The bridge cuts to the old waterline on DROP, then dissolves to
the lower waterline on that exact camera. A moving TIN cut belongs to gate 6.

| From → to | Edit / seconds | What carries through |
|---|---|---|
| 01 → 02 | Push into the bend, then blend to its plan / 1.07 | The Cooper River bend becomes the marked place where the first question is tested. |
| 02 → 03 | Dissolve / 1.07 | Gold chart marks and the shallow-end rule move from the small bend to the wide Alaska band. |
| 03 → 04 | Locked dissolve / 1.07 | The island, soundings and recorded cruise ship track stay fixed in the chart. The red gives way to the rebuilt depths. |
| 04 → 05 | Cut / 0 | The deep soundings that open the band become the fixed points that the surface has to pass through. |
| 05 → 06 | Cut / 0 | The fold and the gold constraints carry into a real bay section. |
| 06 → 07 | Cut / 0 | A false red trough becomes a second test of a hollow without chart support. |
| 07 → 08 | Cut / 0 | The gold marks and the difference between red and white stay the reading device. The question becomes how the shore slopes. |
| 08 → 09 | Cut / 0 | The shore-to-offshore profile becomes two equal-distance profiles. |
| 09 → 10 | Cut / 0 | The Lituya shore and its white contours carry into the alongshore comparison. |
| 10 → 11 | Cut / 0 | Those contours go from the close comparison to the same bay and its deep axis. |
| 11 → 12 | Cut to datum on DROP, then locked dissolve / 1.07 | The bay’s shore becomes the fixed reference while the waterline changes. |
| 12 → 13 | Cut / 0 | The line that describes one depth leads to where a channel loses depth between charted marks. |
| 13 → 14 | Locked dissolve / 1.07 | Both banks, the charted marks and the same Louisiana camera locate the change in the middle. |
| 14 → 15 | Reveal the trace, then cut to section / 1.07 | The trace uses easting 3600 m, northings 4500–5350 m, from the actual section command and projected onto that TIN. |
| 15 → 16 | Dissolve / 1.07 | The channel bed and red/white comparisons reappear among the published methods. |
| 16 → 17 | Dissolve / 1.07 | The methods return to the bend ring from frame 02. |
| 17 → 18 | Locked dissolve / 1.07 | The ring, chart points and contour geometry stay while the question changes from depth to support. |
| 18 → 19 | Cut / 0 | The nearby charted depths become the points an officer checks individually at the same bend. |
| 19 → 20 | Cut / 0 | The hand check’s tide-adjusted depth test becomes visible as clearance under one hull. |
| 20 → 21 | Cut / 0 | The chart/rebuilt split and one tide carry into the opening river reach and the two chart breaks. The close uses two strips of the PAIR camera. |
| 21 → 22 | Cut / 0 | The recorded track, chart, tide and computed lines point to the sources. |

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
