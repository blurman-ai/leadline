# Viewing in ParaView (step 1 of interactive viewer, task 050)

This is **pure visualization**: `leadline vtk-export` only reads pre-computed
surfaces and writes files. No authoritative depths — **advisory reconstruction,
NOT navigational depth**. Goal — so author can rotate source themselves, drag
section slider and toggle naive/geomorph, not watch agent-selected PNG.

## 1. Export

```
leadline vtk-export <outdir>
```

Puts four legacy-ASCII `.vtk` files in `<outdir>` (open in ParaView without hassle):

| File | What's inside | VTK type |
|------|------------|---------|
| `tin_surface.vtk` | Display-refined TIN surface. `POINT_DATA`: **three scalars on ONE mesh** — `z_naive` (P1), `z_geomorph` (anisotropic), `confidence`. Points flat (z=0); relief raised by Warp filter. | `UNSTRUCTURED_GRID` |
| `tin_edges.vtk` | All edges of base CDT. `CELL_DATA` scalar `edge_type`: **0** normal, **1** constrained, **2** wall. | `POLYDATA` (lines) |
| `truth.vtk` | Held-out truth (downsampled). `POINT_DATA`: `depth`. | `STRUCTURED_POINTS` |
| `sparse.vtk` | Sparse input. Soundings → `VERTICES` (`value`=depth), contours → `LINES` (`value`=level), walls → `LINES`. `CELL_DATA` `feature`: 0 sounding, 1 contour, 2 wall. | `POLYDATA` |

> ⚠️ **Why surface is refined.** At original TIN nodes `z_naive == z_geomorph`
> (CONSISTENCY invariant — both reproduce source exactly). Difference naive↔geomorph
> lives INSIDE faces. So each face subdivided k×k (k=4) and both surfaces
> sampled at sub-points — otherwise toggle would be "dead" (switch and zero
> change). Refinement is display-only, doesn't insert vertices into pipeline.

## 2. Dynamic section (main — slider)

Open `tin_surface.vtk`. Two equivalent ways:

**A. Isobath = Contour by depth (recommended).**
1. Select `tin_surface.vtk` in Pipeline Browser.
2. `Filters → Common → Contour` (or Contour icon).
3. **Contour By** → `z_naive` (or `z_geomorph`).
4. In `Isosurfaces` drag value — this is isobath level L. Move slider/number
   → line recalculates in real-time. See how isobath crawls over relief.

**B. Plane slice = Slice by Z (if you first raised relief with Warp, see §4).**
1. `Filters → Common → Slice`.
2. In Slice properties set normal to **Z** axis (button "Z Normal").
3. Drag `Origin` by Z (slider) — horizontal cutting plane at height L.

## 3. Overlay sparse and highlight constrained-edges / walls

1. Open `tin_edges.vtk` alongside (File → Open, adds to Pipeline).
2. Coloring → `edge_type`. To extract only walls/constrained:
   `Filters → Common → Threshold`, field `edge_type`, range `2..2` (walls) or
   `1..1` (constrained) — color them differently, increase Line Width.
3. Open `sparse.vtk`: soundings (`feature=0`) — points, contours (`feature=1`) and walls
   (`feature=2`) — lines. Threshold by `feature` separates them by color.
4. Open `truth.vtk` and `sparse.vtk` together — see what was actually discarded from input
   (truth dense, sparse sparse).

## 4. 3D relief (Warp) and naive ↔ geomorph toggle

1. Select `tin_surface.vtk`.
2. `Filters → Common → Warp By Scalar`.
3. **Scalars** → `z_naive` → Apply. Relief stands up in 3D (if depths "down", set
   negative `Scale Factor`, e.g., −1).
4. **Naive/geomorph toggle:** in same Warp change **Scalars** to `z_geomorph` → Apply.
   Triangulation same — only height changes. Also toggle Coloring
   (`z_naive`↔`z_geomorph`) to compare coloring.
5. Mouse orbit — left button rotates relief at any angle; wheel — zoom.

## 5. Step 1 gate

Opened files → see triangulation + overlaid sparse + truth → drag Contour/Slice slider
and section crawls in real-time → rotate orbit → toggle `z_naive`↔`z_geomorph` in Warp
and **see surface change** (toggle is live). Author verifies themselves — this task needs
no gate PNG.
