# #259 — motion plan for the navigation film

Gate 6 plan for the reordered [screenplay](NAVIGATION_SCREENPLAY.md). The narration fixes the order and the timing. The [motion cue sheet](MOTION_CUES.md) gives the measured
words, drawing times and final shot lengths. Gold chart data, fixed comparison cameras and
recorded tracks carry the story. Each finished composition holds for at least 0.7 s. The track and labels use the same raster
during the reveal and the hold. See the [endpoint measurements](MOTION_MATCH.md).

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

In the revised edit, the 64 sheet poses took 5 min 27 s. The 16 clean plates took
11.51–43.19 s each, 5 min 10 s in total. Both measurements use the final 24-sample
renders and exclude waiting for the GPU lock.

## Shots

The opening state of each demonstration leaves room for the feature the voice names.
The CPU edit builds up chart marks, labels, outlines and fills from separate layers.
Blender supplies clean plates at the approved cameras. The times above are the original
single-frame benchmarks. Only the four-point sheet needs new Blender motion in this cut.

| # / still | From → to | Script and data |
|---|---|---|
| 01 `f0` | Berth and chart go area with two muted-red breaks → bright red and signs at the breaks in order → ship and the track it leaves through both breaks. | `shot.py` PLAN chart plates; `navigation_takes.py` with departure AIS |
| 02 `k1` | Port view → bend on its plan camera → each group of charted lines and soundings → the unmeasured gap. | `shot.py` PLAN with separate chart lines; `navigation_takes.py` |
| 03 `lead` | Original chart → relief wiped into its right half → computed contours between the charted lines. | `shot.py` PLAN relief; `navigation_takes.py` and `card.py` layers |
| 04 `f2a` | Chart colours → depth band in red → cruise ship draws its recorded track across the strait. | `shot.py` Favorite Channel and `navigation_takes.py` with AIS |
| 05 `f2b` | Same chart band and track → charted soundings and values along it → bed wiped along the strait. | Same Favorite Channel camera and `navigation_takes.py` |
| 06 `el` | Flat joins on both panels → the right-hand vertices ease toward their solved heights; the same chart corners stay pinned. | `elastic.py move`, approved four-point fixture, `navigation_plates.py` |
| 07 `p1` | Shore and shelf to the 60 ft chart crossing from the first frame → the continuing white bed → unsupported red trough and its fill. | `section.py`, `navigation_sections.py`, same Lituya rule pair |
| 08 `l6` | Red pit between gold marks → white closes the pit between the same marks. | Same section pipeline and the no-pit pair |
| 09 `p2` | Straight red joins → steep white bed at the shore → white profile levels offshore. | Same section pipeline and the shore-slope pair |
| 10 `head` | Relief → headland transect and steep inset curve → bay transect and gentler inset curve. | `shot.py` SHORE and `notes.py`, same measured sections |
| 11 `p8` | Both halves show the rule-off loop → the right half dissolves to the solved contour with the rule. | `shot.py` rule-off and rule-on plates; `navigation_takes.py` |
| 12 `bay` | Bay relief → contours → deep axis from end to end → Bank and Pit labels. | `shot.py` BAY; the axis is projected from the Lituya TIN |
| 13 `wat` | Datum surface → plane drops 120 ft along true cuts of the TIN → hold the new shoreline. | Preserved `shot.py water-sequence` and `notes.py` take |
| 14 `f3a` | Flat bed → channel contours → bright bank-to-bank TIN joins across the flat reach, held until the next wipe. | `shot.py` naive Louisiana TIN; `navigation_takes.py` |
| 15 `f3b` | Flat bed → continuous bed wiped along the channel on the same camera. | `shot.py` rebuilt Louisiana TIN; `navigation_takes.py` |
| 16 `cut` | Mark the true section on the plan → red bed and gold 12 ft marks → white bed → vertical ruler → 7 ft label, both held. | Projected section trace; `section.py` and `navigation_sections.py` |
| 17 `met` | Section → fifteen published methods and sources in order. | Same fifteen `methods.py` cards revealed from the section hold |
| 18 `f1` | Bend closed on its oblique camera → tide and 18/30 ft chart boundaries → white contours → red retreats and blue opens through the bend. | `shot.py` OBLIQUE plates; computed contours from the v317 Cooper export |
| 19 `f4` | Bend depth view → support colours → chart marks and confidence scale. | `shot.py` continuous support plate and `card.py` layers |
| 20 `f5b` | Chart → crosses on the checked shallows in order → each hand-drawn hop between deeper soundings. | `shot.py` BEND, source sounding positions and `port.py` |
| 21 `f5` | Same two bows at datum → tide and both bows rise → mark the chart-side contact and then the right-hand clearance. | `port.py` true bow scale and measured bed, `navigation_takes.py` |
| 22 `f6` | Chart breaks above, closed strip below → rebuilt go area connects below → same AIS ship draws the track through both breaks. One mask keeps the side creek muted in both views. The common tide sits above both panels. | `shot.py` three PAIR plates and `port.py` AIS |
| 23 `open` | NOAA chart alone → open native S-57 cell → switch off → restore after the sentence. The OpenCPN camera and controls hold. | OpenCPN 5.12.4, matching NOAA and master-exported cell captures; `card.py` |
| 24 `get` | Four identical bare charts → each chart wipes to one layer with its caption as named. | `card.py` same-bend product views and `navigation_takes.py` |
| 25 `cr` | Hold the source card. | Preserved `card.py` take |

## Transitions

The two views of Lituya Bay use different cameras. The cut into `wat` lands at datum
on the locked DROP camera. The water starts down when the voice names the movement.

| From → to | Edit / seconds | What carries through |
|---|---|---|
| 01 → 02 | Push into the bend, then blend to its plan / 1.07 | The opening title stays through the push. The bend and its title appear together. |
| 02 → 03 | Locked wipe from the right / 1.25 | The bend and the charted marks stay fixed as the computed contours enter the right half. |
| 03 → 04 | Cut / 0 | The added contours raise the question of why depth between charted lines matters. The wide Alaska band provides the case. |
| 04 → 05 | Locked cut, then longitudinal wipe in 05 | The island, soundings and recorded cruise ship track stay fixed in the chart. The red gives way to the rebuilt depths. |
| 05 → 06 | Cut / 0 | The deep soundings that open the band become the fixed points that the surface has to pass through. |
| 06 → 07 | Cut / 0 | The fold and the gold constraints carry into a real bay section. |
| 07 → 08 | Cut / 0 | A false red trough becomes a second test of a hollow without chart support. |
| 08 → 09 | Cut / 0 | The gold marks and the difference between red and white stay the reading device. The question becomes how the shore slopes. |
| 09 → 10 | Cut / 0 | The shore-to-offshore profile becomes two equal-distance profiles. |
| 10 → 11 | Cut / 0 | The Lituya shore and its white contours carry into the alongshore comparison. |
| 11 → 12 | Cut / 0 | Those contours go from the close comparison to the same bay and its deep axis. |
| 12 → 13 | Cut to datum on DROP, then moving TIN cut / 2.00 | The bay’s shore becomes the fixed reference while the waterline changes. |
| 13 → 14 | Cut / 0 | The line that describes one depth leads to where a channel loses depth between charted marks. |
| 14 → 15 | Locked cut, then longitudinal wipe in 15 | Both banks, the charted marks and the same Louisiana camera locate the change in the middle. |
| 15 → 16 | Reveal the trace, then cut to section / 0.80 | The trace uses easting 3600 m, northings 4500–5350 m, from the actual section command and projected onto that TIN. |
| 16 → 17 | Cut at the first tile | The channel bed and its measurement hold until the published methods enter together with their title. |
| 17 → 18 | Cut / 0 | The methods return to the bend ring from frame 02. |
| 18 → 19 | Locked dissolve / 1.07 within 19 | The ring, chart points and contour geometry stay while the question changes from depth to support. |
| 19 → 20 | Cut / 0 | The nearby charted depths become the points an officer checks individually at the same bend. |
| 20 → 21 | Cut / 0 | The hand check’s tide-adjusted depth test becomes visible as clearance under one hull. |
| 21 → 22 | Cut / 0 | The chart/rebuilt split and one tide carry into the opening river reach and the two chart breaks. The close uses two strips of the PAIR camera. |
| 22 → 23 | Cut / 0 | The same Cooper River bend moves from the departure comparison into a real chart program. |
| 23 → 24 | Cut / 0 | The layer returns in OpenCPN, then the same bend shows its four outputs. |
| 24 → 25 | Cut / 0 | The four outputs lead to the charts, tide, tracks and literature that support them. |

## Calculated states and resumption

- The sheet uses the same four fixed chart corners and the approved 24-cell solution.
  `elastic.py move` interpolates only the vertex heights through 64 eased poses. The
  boundary keeps its plan coordinates and the final pose is the solved sheet.
- The water mesh is clipped to the original Lituya TIN. At each level the renderer intersects
  the TIN faces with the plane to draw the new shoreline. The endpoint uses the approved
  120 ft card, including its measured ruler and charted numbers.
- The bow diagram reads the measured tide, draught and beam used for the departure.
  One vertical scale applies to the vessel, water, chart band and measured section.
  The superstructure is schematic. Detailed upper works would require a ship drawing.
- Rule comparisons for real charts use finished TINs or section traces. A continuous
  surface change through a rule toggle would need independently solved states on those
  charts. Separate overlays and a fixed camera keep those comparisons readable.

The draft uses 960×540 plates at eight Cycles samples. The final uses 1920×1080 layers at
24 samples. The approved last states use the original cards. The edit resumes by completed
plate and independently encoded take. See the [build commands](../../tools/film/README.md#motion-edit).
