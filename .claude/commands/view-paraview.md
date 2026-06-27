Build, export .vtk set, and open ParaView "right now".

No arguments. Run as `/view-paraview`.

Pure visualization (backlog task 050): export of already computed surfaces to
legacy-ASCII `.vtk`; dynamic slicing/orbit/Warp are built-in ParaView filters.

## What it does

```
scripts/view_paraview.sh
```

Script: (1) builds `build/debug`, (2) `leadline vtk-export build/viewer_vtk` →
`tin_surface.vtk` (surface + scalars `z_naive`/`z_geomorph`/`confidence` on single
mesh), `tin_edges.vtk` (CDT edges with `edge_type`), `truth.vtk`, `sparse.vtk`,
(3) opens ParaView on set (if `paraview` on PATH; otherwise prints path and command).

Run in background (`run_in_background`) — ParaView does not terminate. If ParaView not
installed, script prints path to `.vtk` and hint; pass to user.

## What to do in ParaView (gate for task 050)

- **Slicing:** select `tin_surface.vtk` → `Filters → Contour` → Contour By `z_naive`,
  drag Isosurfaces (level slider L). Or `Filters → Slice`, Z axis, drag Origin.
- **3D relief:** `Warp By Scalar` by `z_naive`; switch naive↔geomorph = change Scalars to `z_geomorph`.
- **Highlight:** `tin_edges.vtk` → Threshold by `edge_type` (1 constrained, 2 walls).

Detailed step-by-step: [docs/VIEWER_PARAVIEW.md](../../docs/VIEWER_PARAVIEW.md).

Browser variant (permanent three.js tool) — `/view`.