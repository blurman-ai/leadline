# #259 Film Coverage Matrix

Every implemented, opt-in and rejected principle/technique from `BRIEF.md`, `GLOSSARY.md`,
`docs/GEOMORPH_PRINCIPLES.md`, `DECISIONS.md` and completed tickets — mapped to **Navigation cut** (`Nav`),
**Engine cut** (`Eng`) and the post-credits **Atlas**.

---

## Quick Overview

| ID | Method | Status | Cut |
|---|---|---|---|
| G1 | Integer-grid exact chart coordinates | default | Nav, Eng |
| G2 | Exact geometric predicates (`__int128` / Shewchuk) | default | Eng |
| G3 | Constrained Delaunay Triangulation (CDT) | default | Nav, Eng |
| G4 | Incremental insertion + local Lawson flips (`LiveCdt`) | default (#153) | Nav, Eng |
| G5 | Morton Z-order + STR R-tree index | default (#150) | Atlas |
| G6 | Quay walls & vertical break-edges | chart break-edges available; vertical product wall open (#264) | Eng, Atlas |
| G7 | Even mesh / ODT relocation | default (#288) | Eng |
| G8 | DDT / edge-kink tension swaps | lab (#084, #144) | Atlas |
| P1 | Monotone cross-contour slopes (no overshoot) | default (#159) | **Nav, Eng** |
| P2 | Concave-down coastal shelf profile ($z \propto x^{2/3}$) | default (#159) | **Nav, Eng** |
| P3 | Headland erosion vs bay deposition ($\kappa_{2D}$) | default (#159) | **Nav** |
| P4 | Hard breaks at walls / berths / dredged edges | default (#159) | Eng, Atlas |
| P5 | Banks, shoals & radial domes (shoal-bias) | opt-in | Nav |
| P6 | Channels, thalwegs & fairways | opt-in / #258 | Nav, Eng |
| P7 | Rule of V's (valleys vs ridges) | opt-in | Atlas |
| P8 | Along-strike anisotropy | default (#159) | **Nav, Eng** |
| P9 | River-bend asymmetry (cut bank vs point bar) | opt-in | Atlas |
| P10 | Adaptive shelf-profile exponent ($p \in [1.0, 1.7]$) | default (#159) | Eng, Atlas |
| P13 | Fed-strip corridor slope cap | opt-in (#227) | Atlas |
| P14 | Empty closed ring is a plateau | opt-in (#227) | Atlas |
| L1 | Expected thalwegs across flat triangles in bays | default (#118) | **Nav, Eng** |
| L2 | Channels between parallel walls | default (#255, #258) | Nav |
| L3 | Main line takes the deeper arm at forks | default (#281) | Eng, Atlas |
| L4 | Water compartments / bays & junctions | library (#119) | Atlas |
| L5 | Unified bank / pit / drying-ground objects | library (#251) | Nav |
| L6 | No hollow / hump without a charted depth | default (#267, #280) | **Nav, Eng** |
| L7 | Bed depth held by soundings, not DEPARE | default (#262) | Nav |
| S1 | Tensioned biharmonic / elastic surface | default (#170, #172) | **Nav, Eng** |
| S2 | Curved cubic patches & level-plane slicing | Eng cut | **Eng** |
| S3 | Isobaths up to the shore (three land masks) | default (#261) | Atlas |
| S4 | Waterline drop isobath (40 m) | Nav cut | **Nav** |
| S5 | Derived "near a source break" distance | validation (#199) | Atlas |
| C1 | Three-class confidence layer | default (#257, #287) | **Nav** |
| C2 | Three-mode route appraisal (raw / naive / surface) | default (#173, #242) | **Nav** |
| C3 | Water level & tidal window appraisal | default (#309) | **Nav** |
| R1–R5 | Rejected / parked ideas (P11, P12, geomorphons, snap rounding, lines-first) | rejected / v2 | Eng / Atlas |

---

## Dynamic On-Screen Plan (What Moves + Caption + Source)

### 1. Exact Geometry & Mesh Core

- **G1 · Integer-grid coordinates** (`IHO S-57`) — *Nav, Eng*
  Real S-52 chart drops into 3D while sounding dots lock with anchor pins.
  Caption: *"Original chart points stay exact."*
- **G2 · Exact geometric predicates** (`Shewchuk 1997; Kettner et al.`) — *Eng*
  Zoom on a near-collinear edge: floating-point sign flickers, exact integer sign locks.
  Caption: *"Exact sign on near-collinear edges — zero failures."*
- **G3 · Constrained Delaunay (CDT)** (`de Berg et al.`) — *Nav, Eng*
  Edges snap between soundings and lock thick along contours and shorelines.
  Caption: *"Chart contours become hard constraints."*
- **G4 · Insertion + local Lawson flips** (`Lawson 1977; Lee & Lin 1986; Sloan 1993`) — *Nav, Eng*
  Nodes insert inside coarse triangles; surrounding diagonals visibly flip to even out.
  Caption: *"Insert one point, flip edges locally."*
- **G5 · Morton order & STR R-tree** (`Morton 1966; Guttman 1984; Leutenegger 1997`) — *Atlas*
  Quick Z-curve sweeps across chart nodes.
  Caption: *"Cache-local order and spatial index."*
- **G6 · Quay walls & break-edges** (`IHO S-4 / S-57`) — *Eng, Atlas*
  The charted break-edge can be shown. The two-sided product depth and its before/after cut await #264.
- **G7 · Even mesh / ODT relocation** (`Chen 2004`) — *Eng*
  Slivers relax into balanced triangles while chart vertices stay pinned.
  Caption: *"Free nodes relax for even triangles."*
- **G8 · DDT / edge-kink tension** (`Dyn, Levin & Rippa 1990; Rippa 1992`) — *Atlas*
  Quad diagonal flips from cross-slope to along-channel.
  Caption: *"Data-dependent diagonal alignment."*

### 2. Geomorphology Principles (`GEOMORPH_PRINCIPLES.md`)

- **P1 · Monotone cross-contour slopes** (`Fritsch & Carlson 1980; Hormann et al. 2003`) — *Nav, Eng*
  Live cross-section over shelf break: red overshoot curve snaps onto monotone blue curve.
  Caption: *"No false trough behind a shelf break."*
- **P2 · Concave-down coastal shelf profile** (`Dean 1991`) — *Nav, Eng*
  Profile morphs from a straight line to a concave curve (steep near shore, gentle offshore).
  Caption: *"Steeper near shore, gentler offshore."*
- **P3 · Headland vs bay curvature** (`Plan-curvature coastal rule`) — *Nav*
  Camera arcs headland → bay: slope arrows steepen at convex headland, flatten inside bay.
  Caption: *"Steeper off headlands, gentler in bays."*
- **P4 · Hard breaks at walls / berths** (`IHO S-4 / S-57`) — *Eng, Atlas*
  Show the measured berth profile as a diagnostic while G6 remains open.
- **P5 · Banks & shoals** (`IHO S-4; Wood 1996`) — *Nav*
  Concentric ring highlight wraps around shallowest sounding with outward arrows.
  Caption: *"Closed shallow contour around a bank."*
- **P6 · Channels & thalwegs** (`Thibault & Gold 2000; Prasad 1997`) — *Nav, Eng*
  Axis lights up along the deepest middle line; cross-section dips smoothly to the bed.
  Caption: *"Channel bed follows the deep axis."*
- **P7 · Rule of V's** (`Dakowicz & Gold 2002`) — *Atlas*
  V pointing shallow draws a valley line; V pointing deep draws a ridge.
  Caption: *"V points shallow = valley."*
- **P8 · Along-strike anisotropy** (`Merwade et al. 2006`) — *Nav, Eng*
  Smoothing ellipses stretch along contours and stop bleeding across the channel rim.
  Caption: *"Smooth along the channel, not across it."*
- **P9 · River-bend asymmetry** (`IHO C-13`) — *Atlas*
  Meander bend: steep outer cut-bank vs gentle inner point bar (opposite sign to P3).
  Caption: *"River bends flip coastal curvature."*
- **P10 · Adaptive profile exponent** (`Dean 1991`) — *Eng, Atlas*
  Slider moves from `p=1.0` (flat bay) to `p=1.57` (steep shelf).
  Caption: *"Profile exponent adapts to each chart."*
- **P13 · Fed-strip corridor cap** (`Fritsch & Carlson 1980`) — *Atlas*
  Tangent envelope clamps a normal inside its neighbouring contour strip.
  Caption: *"Normal bounded by its own strip."*
- **P14 · Empty closed ring = plateau** (`IHO S-4`) — *Atlas*
  Empty closed contour levels out instead of diving to an invented floor.
  Caption: *"No sounding inside = no invented hole."*

### 3. Landforms, Bays & Expected Thalwegs

- **L1 · Expected thalwegs across flat triangles in bays** (`Thibault & Gold 2000; Moretti & Orlandini 2008; Favalli & Pareschi 2004`) — *Nav, Eng*
  Flat triangles in an evidence-empty bay light up; dashed skeleton spine draws itself to confirmed depths.
  Caption: *"Flat triangles reveal bay thalwegs."*
- **L2 · Channels between parallel walls** (`Guilbert & Zhang 2012`) — *Nav*
  Opposite walls glow, cross-edges show widths, bed drops between them.
  Caption: *"Two opposing walls define a channel."*
- **L3 · Main line takes the deeper arm** (`Wu et al. 2019`) — *Eng, Atlas*
  At a fork, the continuous trunk routes into the deeper arm.
  Caption: *"Main branch follows the deeper arm."*
- **L4 · Water compartments & junctions** (`Prasad 1997; Swirad & Rees 2015; BPSplit 2020`) — *Atlas*
  Mouth closure segment closes a bay; side mouths and junctions colour-code.
  Caption: *"Geometric bays and reach junctions."*
- **L5 · Bank / pit / drying-ground objects** (`Edelsbrunner et al. 2002; Calder & Mayer 2003`) — *Nav*
  Object pins drop onto extremum soundings; dashed pins mark weak evidence.
  Caption: *"Objects anchored to soundings."*
- **L6 · No hollow / hump without a sounding** (`IHO S-4; bounded tension spline`) — *Nav, Eng*
  False dimple in open water snaps back to a smooth level rim.
  Caption: *"No invented holes in open water."*
- **L7 · Soundings hold the bed, not DEPARE** (`IHO S-57`) — *Nav*
  Artificial sill across a channel vanishes when the DEPARE clamp is released.
  Caption: *"Soundings hold the bed, not DEPARE."*

### 4. Surfaces, Isobaths, Confidence & Tide

- **S1 · Elastic / tensioned surface** (`Tension spline`) — *Nav, Eng*
  Flat naive triangles relax smoothly into the curved seabed between pinned contours.
- **S2 · Curved cubic patches & level plane** (`Farin, CAGD`) — *Eng*
  One triangle splits into smooth cubic patches; horizontal plane slices out an isobath.
- **S3 · Isobaths up to the shore** (`#261`) — *Atlas*
  Narrow creek fills with continuous shoreline-respecting contours.
- **S4 · Waterline drop isobath (40 m)** (`TIN contouring`) — *Nav*
  Water lowers to 40 m; glowing intersection line traces the isobath on the seabed.
- **S5 · Derived "near a source break"** (`BRIEF §0.1, #199`) — *Atlas*
  Reach halo expands around a source contour corner showing where turns are excused.
- **C1 · Confidence layer** (`BRIEF §0.5; #257, #287`) — *Nav*
  Green (measured) → yellow (bounded) → grey/red (assumed) wipes across the same surface.
- **C2 · Three-mode route appraisal** (`IHO S-4 UKC; #173, #242`) — *Nav*
  Same ship: red blocked band transforms into passable Caution lane.
- **C3 · Tidal window appraisal** (`NOAA CO-OPS 8664022; #309`) — *Nav*
  Cooper River: tide curve crosses `+0.79 m` (high `1.36 m`, 09:12 UTC); 60 Caution windows vs 0 for band.

### 5. Honestly Rejected / Parked (Brief Mention in Engine Cut / Atlas)

- **R1 · P11** — Curvature/FC cap at isolated `SOUNDG` hurt 4/5 charts (`#159` Phase 2).
- **R2 · P12** — Standalone AMLE / ∞-Laplacian (`Almansa 2002; Oberman 2005`): worse RMSE and rougher turns.
- **R3 · Geomorphons** (`Jasiewicz & Stepinski 2013`): 0 shared cells with real channel on `GR5QQK`.
- **R4 · Snap rounding / multi-chart overlay** (`Hobby; Halperin–Packer`): deferred to v2 to keep originals exact.
- **R5 · Lines-first hidden isobaths** (`#156`): fragmented into 124 pieces vs 19 truth.
