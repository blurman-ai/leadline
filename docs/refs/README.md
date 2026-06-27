# Reference sources on thalwegs / channel networks (Stage 4)

Freely available public works on thalweg, channel and valley-line extraction — selected for
clean-room (CLAUDE.md §1: methods without public source not taken) and to clear paywall-blockers from
Stage 4 tasks and `docs/GEOMORPHOLOGY_METHODS.md` §6, §13.

## Storage policy (important for portfolio repo)

- **Commit to git only PDFs with permissive license (CC-BY)** — its terms directly permit
  redistribution with attribution. Such files live here, in `docs/refs/`.
- **Free-to-read but NOT CC-BY** (author self-archives, institutional repositories):
  can read, cannot redistribute to repo. Downloaded to **`data/refs/` (gitignored)** —
  available locally for reading, not in repo history. Here only quote + URL provided.
- If domain blocked/link broken — all identified by DOI.

## Sources

| File / where | Work | Topic | License | URL |
|---|---|---|---|---|
| `docs/refs/Thommeret-Bailly-Puech-2010_…_HESS.pdf` **(in git)** | Thommeret N., Bailly J.-S., Puech C. (2010). Extraction of thalweg networks from DTMs: application to badlands. *HESS* 14, 1527–1536. DOI:10.5194/hess-14-1527-2010 | Thalweg extraction from DTM: combination of morpho-indices (plan curvature / convergence index) with flow algorithm; thalweg only where DTM gives significant concavity | **CC-BY** (Copernicus) ✓ | https://hess.copernicus.org/articles/14/1527/2010/hess-14-1527-2010.pdf |
| `data/refs/Moretti-Orlandini-2023_…_JGR-EarthSurface.pdf` *(gitignored)* | Moretti G., Orlandini S. (2023). Thalweg and Ridge Network Extraction From Unaltered Topographic Data as a Basis for Terrain Partitioning. *JGR: Earth Surface* 128, e2022JF006943. DOI:10.1029/2022JF006943 | **LANDMARK** algorithm: thalwegs/ridges directly from unaltered data, ridge/saddle points, "average rejunction length" | **closed** at publisher (HTTP 402); free PDF — author self-archive unimore | https://idrologia.unimore.it/orlandini/web-archive/papers/JGR-Earth-Surface-2023.pdf |
| `data/refs/Passalacqua-etal-2010_GeoNet…_JGR.pdf` *(gitignored)* | Passalacqua P., Do Trung T., Foufoula-Georgiou E., Sapiro G., Dietrich W.E. (2010). A geometric framework for channel network extraction from lidar: Nonlinear diffusion and geodesic paths. *JGR: Earth Surface* 115, F01002. DOI:10.1029/2009JF001254 | Channels as "least effort" geodesics by accumulation+contour curvature (GeoNet foundation) | free-to-read (UMN repository); not CC-BY | https://conservancy.umn.edu/server/api/core/bitstreams/25a78eac-fa6a-4c6c-8518-f08615f72bea/content |
| `data/refs/Orlandini-etal-2003_D8-LTD…_WRR.pdf` *(gitignored)* | Orlandini S., Moretti G., Franchini M., Aldighieri B., Testa B. (2003). Path-based methods for the determination of nondispersive drainage directions in grid-based DEMs. *WRR* 39(6), 1144. DOI:10.1029/2002WR001639 | D8-LTD: non-dispersive drainage directions along slope-lines (thalweg tracing without jagging) | free-to-read (unimore self-archive); not CC-BY | http://idrologia.unimore.it/orlandini/web-archive/papers/2002WR001639.pdf |
| `data/refs/Orlandini-Moretti-2009_surface-flow-paths-D8LTD_WRR.pdf` *(gitignored)* | Orlandini S., Moretti G. (2009). Determination of surface flow paths from gridded elevation data. *WRR* 45, W03417. DOI:10.1029/2008WR007099 | Application of D8-LTD to surface flow paths | free-to-read (unimore self-archive); not CC-BY | https://idrologia.unimore.it/orlandini/web-archive/gidded%20data%20analysis/2008WR007099.pdf |

## What this resolves / corrects

- **Paywall-blocker for task 028 and dossier §6/§13 — resolved:** free PDF
  Moretti–Orlandini 2023 obtained, LANDMARK terms ("average rejunction length" etc.) and exact
  thalweg definition now can be verified in text (`data/refs/…2023….pdf`).
- **Correction to dossier (clean-room):** in dossier (§6, task 028) 2023 work marked "(CC-BY)" — this is
  **incorrect**: at publisher (AGU/Wiley) it is closed (HTTP 402). Free only from author
  self-archive. So we do NOT commit to git; cite by DOI + self-archive URL.
- **Fully free (CC-BY) alternative for thalwegs — Thommeret 2010 (HESS):** can be
  cited and redistributed without restriction; good "safe" primary source for
  curvature+accumulation method of thalweg extraction.

## Attribution

Thommeret et al. 2010 — © Authors, CC-BY 3.0 (Copernicus/EGU). Others — © rights holders
(AGU/Wiley etc.), provided for good-faith scientific use; not included in repository.

## Agent geometry validation / CAD-loop references (#100/#103)

Materials for tasks 100/103: agent verification of geometry built by code; closed-loop validation;
division “program measures facts / agent judges”; mesh-quality sanity checks.

| Where | Work | Topic | License / storage | URL |
|---|---|---|---|---|
| URL only | Barkley J., Loghmani R., Farimani A.B. (2026). **CADSmith: Multi-Agent CAD Generation with Programmatic Geometric Validation**. arXiv:2603.26512 | Close architectural analog: LLM generates CAD code, separate validation loop measures geometry via CAD kernel and returns feedback. Confirms principle “programmatic measurements, not just visual plausibility” | arXiv free-to-read; PDF not in repo | https://arxiv.org/abs/2603.26512 |
| URL only | Hu T. et al. (2026). **IterCAD: An Iterative Multimodal Agent for Visually-Grounded CAD Generation and Editing**. arXiv:2606.13368 | Agent-environment loop for CAD: action → executable CAD sandbox → compile/visual feedback → new iteration | arXiv free-to-read; PDF not in repo | https://arxiv.org/html/2606.13368v1 |
| URL only | Guan Y. et al. (2025). **CAD-Coder: Text-to-CAD Generation with Chain-of-Thought and Geometric Reward**. arXiv:2505.19713 | Example of evaluating CAD/geometry-code generation via geometric rewards/validation, not just syntax | arXiv free-to-read; PDF not in repo | https://arxiv.org/abs/2505.19713 |
| URL only | CGAL Polygon Mesh Processing — user manual / repair predicates | Separation of combinatorial/geometric defects: degenerate faces, non-manifoldness, needle triangles. For #100/#103 important as confirmation of split: smoke-check separate, sliver/needle quality separate | Online docs | https://doc.cgal.org/latest/Polygon_mesh_processing/index.html |
| URL only | CGAL Polygon Mesh Processing — shape predicates / repairing group | `is_degenerate_triangle_face`, `is_needle_triangle_face`, degenerate edges/faces. Useful for sliver-gap: `orient2d != 0` not equal “mesh quality ok” | Online docs | https://doc.cgal.org/5.2/Polygon_mesh_processing/group__PMP__repairing__grp.html |
| URL only | CGAL Polygon Mesh Repair — non-manifold vertices / repair tools | Reference on what defects count as basic mesh validity vs what requires repair/quality layer | Online docs | https://doc.cgal.org/latest/PMP_Mesh_repair/index.html |
| URL only | Shewchuk J.R. **Triangle: A Two-Dimensional Quality Mesh Generator and Delaunay Triangulator** | Classic source on constrained Delaunay and quality triangulation; “no small/large angles” separate mesh-quality goal, not same as absence of exact collinearity | Project page / docs | https://www.cs.cmu.edu/~quake/triangle.html |
| URL only | Stimpson C.J., Ernst C.D., Knupp P., Pébay P.P., Thompson D. (2007). **The Verdict Geometric Quality Library** (SAND2007-1751) | Public triangle-quality formulas: `minimum angle`, `edge ratio` (max/min edge), `radius ratio` (circumradius/inradius), `aspect ratio`, with ranges and best/worst. Citable basis for per-patch mesh-quality signal #103 (needed per CLAUDE.md §1) | Sandia report, free PDF | https://coreform.com/papers/verdict_quality_library.pdf |
| URL only | Sorgente T. et al. (2023). **A Survey of Indicators for Mesh Quality Assessment**. *Computer Graphics Forum* 42(2). DOI:10.1111/cgf.14779 | Survey of mesh-quality indicators — helps choose MINIMAL set (min-angle + edge-ratio cover sliver/needle) and avoid extras (scaled-Jacobian/condition/distortion — overkill for 2D) | Wiley, free-to-read survey | https://onlinelibrary.wiley.com/doi/10.1111/cgf.14779 |

**Conclusion for leadline.** #100/#103 should remain closed-loop validation tools: code exports
measurable facts (`z`, `diff`, sections, normals, dihedral angles, component/meta), agent/author judges
shape. Sliver/needle/min-angle — separate quality-signal beside smoke-check, not part of
auto-shape classifier.
