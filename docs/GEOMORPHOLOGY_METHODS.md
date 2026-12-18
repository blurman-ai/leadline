# GEOMORPHOLOGY_METHODS.md — Technical reference for geomorphology and TIN interpolation methods

> Working reference for leadline Stages 3–5. Where this file and `BRIEF.md`
> disagree, `BRIEF.md` wins. Article titles and formulas are kept as in the
> original (English). Every non-trivial method is backed by a public source
> with a verifiable DOI/URL; sources marked `uncertain` during verification
> are flagged explicitly here. Sources rejected during verification
> (`rejected`) are excluded and the corresponding gaps are listed as stop-flags.

---

## 1. Introduction

### 1.1. Scope

This document collects methods for the layers that leadline builds ON TOP of the
constructed triangulation (Stage 3 — interpolation/contouring; Stage 4 — geomorphology;
Stage 5 — routing):

- slope and aspect;
- surface curvature (profile / plan / tangential) and ridge/valley detection;
- flow direction (D8 / D-infinity / steepest-descent on TIN);
- flow accumulation and channel initiation threshold;
- thalwegs / channel network;
- drainage enforcement / spurious-pit removal (ANUDEM-inspired carving);
- anisotropic (directional) interpolation along slope;
- confidence (uncertainty) field;
- interpolation on TIN faces;
- contouring (isobath extraction) from TIN;
- public data (bathymetry ground truth + AIS).

### 1.2. TIN-only constraint — why not a raster

The surface in leadline is a **TIN only** (constrained Delaunay triangulation).
A regular raster/grid as the primary structure is **banned by construction**: it
would resample the chart, violating the Consistency invariant (original soundings/
contour vertices are reproduced exactly, without rounding or resampling). A dense
DTM (EMODnet/GEBCO/BlueTopo) is present **exclusively** as held-out ground truth
for validation, never as pipeline input.

The practical consequence that runs throughout this document: every raster-based
method (Horn 1981, Zevenbergen–Thorne 1987, D8, D-infinity, marching squares,
priority-flood) is listed for only two purposes:

1. as an **analogue for comparison / validation** against the held-out DTM;
2. as a source of a **formula** that is translated to a real TIN face
   (per-face gradient, half-edge traversal), not to a 3×3 window.

Wherever a method is defined "on a 3×3 window", the "algorithm (TIN)" subsection
describes the replacement of the window with: per-face gradient of the piecewise-
linear surface + 1-ring traversal via half-edge DCEL + topological order by
elevation/depth.

### 1.3. Clean-room principle

Every non-trivial method must have a public source (paper, textbook, standard)
with a verifiable DOI/URL. Methods without a source are not used. Exact predicates
(`orient2d` / `inCircle`) remain integer (`__int128`) and are required for
**topology** (CDT, edge side, point-in-face test); surface metrics
(slope, curvature, interpolation weights) are computed in floating point AFTER
the exact topology is fixed. Mixing the two roles is forbidden — it reintroduces
the float-robustness bug that the project prohibits.

**Stop-flags (clean-room):** where a source on the topic was rejected during
verification, or a specific sub-step lacks a public citation, the method is marked
as "general expertise without a specific citation" or as an open question. Such
places are a signal to the author to stop and find a source, **not to invent one**.

### 1.4. Advisory-framing

leadline is **not** a navigation product and does not produce authoritative depths.
Synthetic depth is an advisory reconstruction for simulation/appraisal, validated
against held-out bathymetry. Every depth-bearing output carries a **confidence**
field (section 9) and displays it (transparency/hatching where interpolation is
least reliable). No output (code, comments, figures, article) may drift toward
"trustworthy depth".

---

## 2. Slope and aspect on TIN

### 2.1. Definitions

- **Slope** — angle between the surface tangent plane and horizontal; maximum
  gradient. Degrees (0..90), percent (`tan(slope)*100`), or radians.
- **Aspect** — compass azimuth of the steepest-**descent** direction projected
  onto horizontal; 0..360°, 0 = north, clockwise. Undefined for horizontal faces
  (encode as `-1`, not `0`).
- **Gradient vector** — `(dz/dx, dz/dy) = (p, q)`; points in the direction of
  steepest **ascent**; magnitude `sqrt(p²+q²) = tan(slope)`.
- **Per-face** — attribute on a single face; on a face slope/aspect are
  **constant** (piecewise-planar surface). This is the key difference from a raster,
  where they vary smoothly.
- **Vertex-based** — attribute at a vertex, aggregated from incident face normals
  (1-ring via half-edge).

### 2.2. Formulas

**Face normal (cross product) — primary TIN method.** For a face with vertices
`A=(x1,y1,z1), B, C`:

```
AB = B - A,  AC = C - A,  n = AB × AC:
  nx = (y2-y1)(z3-z1) - (y3-y1)(z2-z1)
  ny = (z2-z1)(x3-x1) - (z3-z1)(x2-x1)
  nz = (x2-x1)(y3-y1) - (x3-x1)(y2-y1)
```

`nz` is the doubled signed plan-area = `orient2d(A,B,C)`. Orient upward (nz>0);
if the face is horizontal (nx=ny=0) — slope=0, aspect undefined.

**Slope/aspect from normal (per-face):**

```
horiz      = sqrt(nx² + ny²)
slope_rad  = atan2(horiz, nz)          # = arccos(nz/|n|)
slope_pct  = (horiz / nz) * 100
aspect_rad = atan2(ny, nx)             # uphill in math axes
downslope  = atan2(-ny, -nx)
```

Equivalent to the plane `z = a*x + b*y + c`: `p = a = -nx/nz`, `q = b = -ny/nz`,
`slope = atan(sqrt(p²+q²))`. Denominator `nz != 0` is guaranteed by the non-
degeneracy of the face in plan (`orient2d != 0`), ensured by CDT. **Always `atan2`**,
not `atan(ny/nx)`.

**Converting aspect to compass bearing (ESRI/GIS, downslope, azimuth from north
clockwise):**

```
aspect_math = atan2(q, -p);  if < 0: += 2π
aspect_deg  = aspect_math * 180/π
compass     = (450 - aspect_deg) mod 360       # 0=N, 90=E, 180=S, 270=W
flat (horiz==0): aspect = -1
```

Multiple conventions exist (math vs compass; uphill vs downslope) — **choose one
and document it in `DECISIONS.md`**, keep it consistent throughout the pipeline.

**Vertex normal (aggregated at a vertex).** For vertex v with incident faces
f (half-edge traversal): `N(v) = normalize( Σ_f w_f · n̂_f )`. Weight schemes `w_f`:

| # | Scheme | Weight `w_f` | Source |
|---|--------|--------------|--------|
| 1 | equal | `1` | basic |
| 2 | by area | `Area(f)` | mesh standard |
| 3 | by angle at vertex | `θ_f(v)` | Thürmer–Wüthrich 1998 |
| 4 | Max 1999 | `sin(α_i) / (|V_i|² · |V_{i+1}|²)` | Max 1999 |

**NOTE (Max 1999 verification):** in the original, edge lengths are **squared**
(`|V_i|² · |V_{i+1}|²`), not to the first power. The principle is "greater weight
to smaller faces". On an irregular TIN from a chart (dense soundings vs sparse
densified vertices), angle/Max-weighting is more accurate than equal or area
weighting; a comparison is recommended at minimum.

### 2.3. Raster analogues (for validation against held-out DTM only)

**Horn (1981), 3rd-order finite difference, 3×3 window (a..i, e — centre):**

```
dz/dx = ((c + 2f + i) - (a + 2d + g)) / (8·dx)
dz/dy = ((g + 2h + i) - (a + 2b + c)) / (8·dy)
slope_deg = atan(sqrt((dz/dx)²+(dz/dy)²)) * 180/π
```

Default for ArcGIS Spatial Analyst and `gdaldem`; better on rough terrain.

**Zevenbergen–Thorne (1987), partial quartic, 9 points, spacing L:**

```
G = dz/dx = (z6 - z4)/(2L);  H = dz/dy = (z2 - z8)/(2L)
slope = atan(sqrt(G²+H²));  aspect = atan2(H, -G)
```

Better on smooth terrain. **Both — ONLY for held-out DTM, not the chart.**

### 2.4. Algorithm (TIN, per-face — primary)

1. For each face take vertices A,B,C in CCW order (orient2d>0).
2. Edges AB, AC; normal `n = AB × AC`. Coordinates (x,y,z) as-is, no rounding.
3. Orient upward (nz>0); horizontal face → slope=0, aspect=-1.
4. `horiz`, `slope_rad/deg/pct`, `aspect` from formulas above.
5. Store per-face attributes (slope_deg, slope_pct, aspect_deg, gradient=(p,q)).
6. Attach confidence: faces on **inserted** (densified) vertices are less reliable
   than original soundings — mark with weight/flag.

Complexity O(F), single pass, deterministic.

### 2.5. Algorithm (TIN, vertex — for a smooth field)

1. Take the outgoing half-edge `he0` of vertex v.
2. Traverse 1-ring: `he = he0; do { f = face(he); accumulate w_f·n̂_f;
   he = twin(he).next; } while (he != he0)`.
3. Select weighting scheme (area / angle / Max-1999).
4. `N(v) = normalize(sum)`; `|N(v)|~0` (fold/saddle) → mark as unreliable.
5. Vertex slope/aspect from `N(v)` using the same formulas.
6. Open 1-ring (vertex on boundary/constrained edge — coastline, wall):
   traversal stops at the boundary half-edge without twin; normal averaging
   **across the wall is forbidden** (it is a real discontinuity).

Complexity O(Σ deg(v)) = O(F).

### 2.6. Public sources

- **Horn, B.K.P. (1981).** Hill Shading and the Reflectance Map. *Proceedings of
  the IEEE*, 69(1), 14–47. DOI:10.1109/PROC.1981.11918. (verified)
- **Zevenbergen, L.W. & Thorne, C.R. (1987).** Quantitative analysis of land
  surface topography. *Earth Surface Processes and Landforms*, 12(1), 47–56.
  DOI:10.1002/esp.3290120107. (verified)
- **Thürmer, G. & Wüthrich, C.A. (1998).** Computing Vertex Normals from
  Polygonal Facets. *Journal of Graphics Tools*, 3(1), 43–46.
  DOI:10.1080/10867651.1998.10487487. (verified)
- **Max, N. (1999).** Weights for Computing Vertex Normals from Facet Normals.
  *Journal of Graphics Tools*, 4(2), 1–6. DOI:10.1080/10867651.1999.10487501;
  eScholarship escholarship.org/uc/item/7657d8h3. (verified — formula with
  squared edge lengths, see 2.2)
- **Jin, S., Lewis, R. & West, D. (2005).** A comparison of algorithms for
  vertex normal computation. *The Visual Computer*, 21(1–2), 71–82.
  DOI:10.1007/s00371-004-0271-1; preprint
  users.tricity.wsu.edu/~bobl/personal/mypubs/**2005**_vertnorm_tvc.pdf
  (year in filename is 2005, not 2003). (verified)
- **ESRI.** How Slope works — ArcGIS Pro Spatial Analyst.
  doc.esri.com/en/arcgis-pro/latest/tool-reference/spatial-analyst/how-slope-works.html.
  (verified)
- **GDAL.** `gdaldem` (Horn / Zevenbergen-Thorne modes).
  gdal.org/en/stable/programs/gdaldem.html. (verified)
- **Pike, R.J., Evans, I.S. & Hengl, T. (2009).** Geomorphometry: A Brief Guide.
  Ch. 1 in Hengl & Reuter (eds.), *Developments in Soil Science* 33, Elsevier.
  DOI:10.1016/S0166-2481(08)00001-9. (verified — cite chapter as
  Pike, Evans & Hengl 2009)
- **de Smith, M.J., Goodchild, M.F. & Longley, P.A.** Geospatial Analysis —
  Gradient, slope and aspect. spatialanalysisonline.com/HTML/gradient__slope_and_aspect.htm.
  (verified — first author «De Smith»)
- **OneStopGIS** — Terrain Analysis: Approximation Methods for Slope and Aspect
  (TIN plane-fit; cross-product normal). (verified)
- **ITC Living Textbook** (U. Twente) — TIN; slope/aspect from TIN.
  ltb.itc.utwente.nl/498/concept/81723. (**uncertain** — the basic claim is
  confirmed, but the derivation of slope/aspect is underexplained; used as a
  conceptual reference only.)

### 2.7. Clean-room note

Per-face normal via cross product is a general mathematical fact (plane geometry),
with no authorship claim, confirmed by multiple independent sources. Horn 1981 and
ZT 1987 are canonical peer-reviewed papers, implemented in GDAL/ArcGIS for decades;
no patents on the formulas. Normal weighting (Max 1999, Thürmer–Wüthrich 1998)
published in *Journal of Graphics Tools*. Raster Horn/ZT — **only** for held-out
DTM. Record in `DECISIONS.md`: (a) the aspect convention; (b) the vertex-normal
weighting scheme; (c) the split "TIN metrics = pipeline / raster = validation only".

### 2.8. Pitfalls

- Slope/aspect are **constant** on a face → the slope field is discontinuous at
  edges. For smoothness (geomorph/routing) use vertex-based; do not expect smooth
  slope isolines from per-face values.
- `atan(ny/nx)` breaks at nx=0 and loses the quadrant → **always atan2**. Flat
  face → aspect = -1 (not 0 = false north).
- Convention confusion (uphill/downslope; math/compass). Pick one, cover with a
  test (east-facing slope → aspect=90).
- CW vertex traversal → nz<0 → slope/aspect inversion. Use CCW or `nz := |nz|`.
- Equal weights in vertex aggregation bias toward small faces → use angle/Max-1999.
- Sliver CDT faces give a noisy normal (small non-zero nz) → slope blows up;
  Max-1999 partly suppresses this; alternative is a low-confidence flag.
- Constrained edges (contours/coastline/wall) break the 1-ring — do not average
  normals across the wall.
- Slope/aspect are **float attributes**, not exact predicates. Predicates are for
  CDT topology.
- Slope percent = `tan(slope)*100`; at walls → ∞ (slope→90°), clamp.
- Aspect error is cyclic: when comparing with DTM average as
  `min(|da|, 360-|da|)`, mask flat areas.

---

## 3. Surface curvature + ridge/valley detection

### 3.1. Definitions

- **Profile curvature κp** (longitudinal / normal slope-line) — curvature in the
  vertical plane along the gradient (down-slope); rate of change of slope along
  the steepest-descent line. κp<0 = concave upward (slope decreases downhill).
- **Plan / contour curvature κc** (planform) — curvature of the contour projection;
  flow convergence/divergence. **κc<0 = valley/thalweg (convergent),
  κc>0 = ridge/bank (divergent).** Primary discriminator for channels/banks.
- **Tangential κt** — like plan curvature but as a normal section (plane of the
  normal and the tangent to the contour ⊥∇f). Differs from κc by a slope-dependent
  factor.
- **Streamline curvature κs** — curvature of the flow-line in plan.
- **κH = (κ1+κ2)/2** (mean), **κG = κ1·κ2** (Gaussian); **κ1≥κ2** — principal
  curvatures (eigenvalues of the shape operator), **e1,e2** — principal directions.
- **A_Mixed** — per-vertex mixed Voronoi normalisation area (Meyer 2003):
  circumcentric for non-obtuse triangles, area/2 or area/4 for obtuse ones.
- **Ridge/valley** — geometrically: extremum of principal curvature along its
  principal direction (Ohtake–Belyaev–Seidel); geomorphometrically: lines of
  locally extreme plan curvature (κc>0 ridges, κc<0 valleys).
- **Surface-specific points (Peucker–Douglas)** — peaks/pits/passes(saddles)/
  ridge/channel points derived from the sign pattern of elevation differences
  to neighbours.

### 3.2. Formulas

**Slope/aspect from gradient:** `S = sqrt(fx²+fy²)`, `φ = atan2(fy, fx)`.

**Profile (Peckham 2011, Cartesian):**

```
κp = -S⁻² · (fx²·fxx + 2·fx·fy·fxy + fy²·fyy)
```

(for the 3D-streamline normal version, denominator ×`(1+S²)^(3/2)`.)

**Plan / contour (Peckham 2011) — primary discriminator for channels/banks:**

```
κc = -S⁻³ · (fy²·fxx - 2·fx·fy·fxy + fx²·fyy)
```

**Tangential (normal section):**

```
κt = (fy²·fxx - 2·fx·fy·fxy + fx²·fyy) / (-S²·sqrt(1+S²))
```

**Streamline:** `κs = -S⁻³·(fx·fy·(fxx-fyy) + (fy²-fx²)·fxy)`.

**Zevenbergen–Thorne coefficients (3×3, spacing L), for cross-checking:**

```
G = (-Z4+Z6)/(2L);  H = (Z8-Z2)/(2L)
D = ((Z4+Z6)/2 - Z5)/L²;  E = ((Z2+Z8)/2 - Z5)/L²;  F = (-Z1+Z3+Z7-Z9)/(4L²)
→ p=G, q=H, r=fxx=2D, t=fyy=2E, s=fxy=F
Kprofile  = -2·(D·G²+E·H²+F·G·H)/(G²+H²)
Kplan     =  2·(D·H²+E·G²-F·G·H)/(G²+H²)
```

Raster stencil — **not for the chart**; included because κ definitions are usually
cited via p,q,r,s,t. On TIN, p,q,r,s,t are taken from per-face gradients +
local quadratic fit over the 1-ring.

**Per-face gradient of a linear field (workhorse):**

```
∇f|_T = (1/(2A_T)) · Σ_i f_i · (N × e_i)
```

where `N` is the unit face normal, `e_i` is the opposite edge, `2A_T =
orient2d(i,j,k)` (exact integer).

**Cotangent mean-curvature-normal (Meyer 2003, eq.8):**

```
K(x_i) = (1/(2·A_Mixed)) · Σ_{j∈N1(i)} (cot α_ij + cot β_ij)·(x_i - x_j)
κH = ½·|K(x_i)|;  n = K/|K|
```

The cot-weight traces back to Duffin 1959 / Pinkall–Polthier 1993 (public-domain
mathematics).

**A_Mixed (Meyer 2003):** non-obtuse triangle →
`(1/8)·(|PR|²·cot∠Q + |PQ|²·cot∠R)`; obtuse at P → `+area(T)/2`; obtuse at
another vertex → `+area(T)/4`.

**Gaussian via angle deficit (Gauss–Bonnet):**
`κG(x_i) = (2π - Σ θ_j) / A_Mixed`.

**Principal from κH, κG:** `Δ = sqrt(max(κH²-κG, 0))`, `κ1=κH+Δ`, `κ2=κH-Δ`
(magnitudes only, no directions).

**Second fundamental form (Rusinkiewicz 2004)** — for signed principal
curvatures **with directions**: for each face solve LSQ for `II=[[e,f],[f,g]]`
from 3 edge equations
`II·(e_edge·u, e_edge·v)ᵀ = ((n_b-n_a)·u, (n_b-n_a)·v)ᵀ`, rotate per-face II
into the common per-vertex tangent frame, accumulate with Voronoi weights, diagonalise 2×2.

**Ridge/valley extremality (Ohtake–Belyaev–Seidel 2004):**
Ridge: `∂κmax/∂(emax)=0`, `∂²κmax/∂(emax)²<0`, `κmax>0`. Valley symmetrically with
`κmin<0`. Implemented via zero-crossings of the extremality coefficient along
mesh edges, then linking into polylines.

### 3.3. Algorithm (TIN): profile/plan/tangential via TIN operators

1. Per-face gradient `∇f|_T` (2A_T from exact orient2d → denominator is exact).
2. Vertex gradient (p,q): area-weighted mean of per-face gradients over the
   1-ring (deterministic half-edge order).
3. Second derivatives (r,s,t): local LSQ quadric
   `z = ax²+by²+cxy+dx+ey+g` over the 1-ring (or 2-ring if degenerate), `r=2a,
   t=2b, s=c`. Alternative: repeated differentiation of the per-face gradient field.
4. Substitute into κp, κc, κt; `S = sqrt(p²+q²)`.
5. Classification: **κc<0 → valley/channel, κc>0 → ridge/bank**; κp encodes
   slope break (toe/shoulder).
6. Confidence: lower on thin/acute faces, when quadric residual is high,
   near constrained edges (densified, not original data), when S→0 (κc,κt blow up).

Complexity O(V).

### 3.4. Algorithm (TIN): principal curvatures + directions (Rusinkiewicz)

1. Unit face normal (cross product).
2. Unit vertex normal (area/angle-weighted mean over 1-ring).
3. Per-face tangent frame (u,v); LSQ system for II from vertex-normal differences.
4. Rotate into per-vertex frame, accumulate with mixed-Voronoi weights.
5. Diagonalise 2×2: `κ1,κ2` (signed), `e1,e2`.
6. `κH=(κ1+κ2)/2`, `κG=κ1·κ2`; cross-check κG against angle deficit.

Complexity O(V), 2×2 eigensolve is closed-form.

### 3.5. Algorithm (TIN): ridge/valley line extraction

1. Signed κmax,κmin + directions (Rusinkiewicz) OR κc (geomorphometric).
2. Geomorphometric path: label valleys κc<0 / ridges κc>0, threshold by |κc| and
   slope (suppress flat noise); link adjacent labelled vertices along half-edge
   into polylines; thin to width 1.
3. Extremum path (OBS): evaluate extremality coefficient along each edge;
   sign change with κmax>0 → ridge crossing; valley symmetrically; link
   crossings across faces.
4. Optionally Peucker–Douglas: classify pits/peaks/saddles from the sign pattern
   of the 1-ring for seeding/topological network ordering.
5. Filter by length/strength; do not cross constrained edges against bracketed depths.
6. Confidence: lower on noisy curvature (thin/acute faces, sparsity).

### 3.6. Public sources

- **Zevenbergen, L.W. & Thorne, C.R. (1987).** (see 2.6). (verified)
- **Evans, I.S. (1980).** An integrated system of terrain analysis and slope
  mapping. *Zeitschrift für Geomorphologie*, Suppl.-Bd. 36, 274–295. (verified —
  no open PDF from 1980; cite from print edition.)
- **Peckham, S.D. (2011).** Profile, Plan and Streamline Curvature: A Simple
  Derivation and Applications. *Geomorphometry 2011*, Redlands, CA, 27–30.
  rivix.com/download/Docs/Peckham_2011_Curvature_Final.pdf. (verified)
- **Meyer, M., Desbrun, M., Schröder, P. & Barr, A.H. (2003).** Discrete
  Differential-Geometry Operators for Triangulated 2-Manifolds. In Hege &
  Polthier (eds.), *Visualization and Mathematics III*, Springer, 35–57.
  DOI:10.1007/978-3-662-05105-4_2; PDF multires.caltech.edu/pubs/diffGeoOps.pdf.
  (verified — sometimes dated VisMath'02/2002, editorial discrepancy.)
- **Rusinkiewicz, S. (2004).** Estimating Curvatures and Their Derivatives on
  Triangle Meshes. *Proc. 3DPVT 2004*, 486–493. IEEE.
  DOI:10.1109/TDPVT.2004.1335277. (verified — re-read §2 before coding for the
  exact edge equations.)
- **Ohtake, Y., Belyaev, A. & Seidel, H.-P. (2004).** Ridge-valley lines on
  meshes via implicit surface fitting. *ACM TOG (SIGGRAPH 2004)*, 23(3), 609–612.
  DOI:10.1145/1015706.1015768. (verified)
- **Peucker, T.K. & Douglas, D.H. (1975).** Detection of surface-specific points
  by local parallel processing of discrete terrain elevation data. *Computer
  Graphics and Image Processing*, 4(4), 375–387. DOI:10.1016/0146-664X(75)90005-2.
  (verified)
- **Botsch, M., Kobbelt, L., Pauly, M., Alliez, P. & Lévy, B. (2010).** Polygon
  Mesh Processing. A K Peters/CRC Press. ISBN:978-1568814261. (verified)
- **Pinkall, U. & Polthier, K. (1993).** Computing discrete minimal surfaces and
  their conjugates. *Experimental Mathematics*, 2(1), 15–36.
  DOI:10.1080/10586458.1993.10504266. (verified — provenance of the cot-Laplacian;
  origin of cot-weight — Duffin 1959.)

> **Stop-flag (clean-room):** the source "Crane et al. 2016" for the explicit
> per-face gradient formula was **rejected** during verification (conflation of two
> different works with wrong authors/year/URL). The method itself (per-face gradient
> via face normal and rotated edges) is public and patent-free, but use the correct
> bibliography entries: **de Goes, Crane, Desbrun, Schröder (2013)** "Digital
> Geometry Processing with Discrete Exterior Calculus", SIGGRAPH 2013 Course Notes;
> **de Goes, Desbrun, Tong (2016)** "Vector Field Processing on Triangle Meshes",
> SIGGRAPH 2016, DOI:10.1145/2897826.2927303; n-dimensional cot-formula —
> **Crane (2019)**, cs.cmu.edu/~kmcrane/Projects/Other/nDCotanFormula.pdf. Use
> these, not "Crane et al. 2016", before adding entries to `GLOSSARY.md`.

### 3.7. Clean-room note

Curvature definitions are textbook differential geometry, formalised for terrain by
Evans (1980) / ZT (1987), restated by Peckham (2011). Discrete operators (per-face
gradient, cot-Laplacian, angle-deficit Gaussian, principal curvatures) are DDG
fundamentals; the cot-formula traces to Duffin (1959) and Pinkall–Polthier (1993),
public domain. Ridge/valley: Peucker–Douglas (1975) — a 50-year-old public
algorithm; OBS (2004) — a published SIGGRAPH method. Implement **only** from these
formulas; specific weights/heuristics without a source → STOP.

### 3.8. Pitfalls

- Curvature is 2nd-order, much noisier than slope. On sparse/densified TIN the
  estimate is no better than the quality of the local triangles → reflect in confidence.
- Acute triangles corrupt A_Mixed (barycentric fallback). Rusinkiewicz is more robust
  than the cot-path for principal curvatures on irregular meshes.
- κc, κt have S in the denominator (S⁻³…) → blow-up when S→0 (flat, pit/peak/saddle).
  Slope floor + low confidence; **do not** report ridge/valley there.
- Sign conventions differ (ZT H-sign, "concave negative", ArcGIS ×100). Validate
  signs on an analytic paraboloid before trusting valley/ridge labels.
- **Do not** use cot/angles in geometric predicates — orient2d/inCircle remain exact
  integers; curvature is float AFTER CDT is fixed.
- Profile ≠ plan ≠ tangential: profile — along slope (toe/shoulder), plan/tang —
  across slope (channels/banks). For marine channels/banks the discriminator is
  across-slope.
- Peucker–Douglas is raster-native; take only the sign logic on the 1-ring, order
  the network via DCEL, not scanline.
- Lines from curvature extrema are fragmented; threshold + linking + thinning needed.
- Vertex normals for Rusinkiewicz must be computed consistently and deterministically
  (fixed half-edge order), otherwise tensor bias and loss of byte-identical output.

---

## 4. Flow direction: D8 / D-infinity / steepest-descent on TIN

### 4.1. Definitions

- **Flow direction** — where water drains from a cell/point/face; basis for upslope
  area, drainage network, thalwegs.
- **SFD** (single-flow) — all flow to one direction (D8, steepest-descent on face).
  **MFD** (multiple-flow) — splitting (Quinn/Freeman/Holmgren); D-infinity — split
  between at most two.
- **Steepest descent / anti-gradient** — direction of maximum descent; on a planar
  TIN face this is `-grad(z)`, a single vector for the whole face.
- **Surface model vs network model (Driemel et al. 2012):** surface — water flows
  through the interior of triangles (true steepest descent); network — only along
  edges to the lowest neighbouring vertex. Surface model is required for accurate
  geomorphology.
- **Pit / flat / saddle** — local minimum / plateau / saddle; artefacts requiring
  pre-processing.
- **Grid bias** — direction distortion due to grid alignment (avoided by
  D-infinity and TIN methods).

### 4.2. Formulas

**D8 (O'Callaghan & Mark 1984):**
`dir = argmax_{k∈N8} ((z0 - zk)/L_k)`, `L_k=1` ortho, `√2` diag.; assigned when
`(z0-zk)>0`.

**Per-facet slope vector (Tarboton 1997, eq.1–3) — core for TIN:**

```
s1 = (e0 - e1)/d1;  s2 = (e1 - e2)/d2;  r = atan2(s2, s1);  s = sqrt(s1²+s2²)
```

`e0,e1,e2` — elevations of the three facet vertices; `d1,d2` — legs. On a TIN
the facet is an actual face, `(s1,s2)` are the anti-gradient components in the
local coordinate system.

**Edge-clamp (eq.4–6):** if `r<0`: `r=0, s=s1`; if `r>atan(d2/d1)`:
`r=atan(d2/d1), s=(e0-e2)/sqrt(d1²+d2²)`. Analogue of the TIN "flow along edge" transition.

**Global angle:** `rg = af·r' + ac·(π/2)` (af, ac from Table 1; facet with
max s is selected; ties resolved by facet order).

**D-infinity proportioning:** `f1 = α2/(α1+α2)`, `f2 = α1/(α1+α2)` — fractions
to the two enclosing neighbours (never more than two).

**Gradient of a triangle plane (general TIN face):**

```
n = (P2-P1) × (P3-P1) = (nx,ny,nz)
steepest-descent (in plan) = -(nx,ny)/nz
slope = sqrt(nx²+ny²)/|nz|;  aspect = atan2(-ny, -nx)
```

Per-face version for irregular TIN where Tarboton's legs are not applicable.

**MFD (Freeman 1991 / Holmgren 1994):**

```
fi = max(0, tan β_i)^p / Σ_j max(0, tan β_j)^p
```

`p`: Freeman ≈1.1, Holmgren ∈[4,6], Quinn = 1; `p→∞` → D8.

### 4.3. Algorithm (TIN, target): surface steepest-descent over faces

1. Per-face anti-gradient `-(nx,ny)/nz` (constant per face).
2. From a point/face trace a trickle path to the intersection with an edge.
3. Cross the shared edge (half-edge twin) into the adjacent face and continue.
4. At a vertex/saddle: determine the successor face or split the flow (saddle → two
   valleys).
5. Continue until a local minimum or terrain boundary.
6. For drainage: process triangles in priority order by elevation (topological order),
   accumulating flow (Yu/van Kreveld/Snoeyink 1996).

Anti-gradient component signs and exit side through an edge are checked by exact
orient2d. Complexity: path Θ(n); river network up to Θ(n²) worst case; the query
"does water flow from p to q" in the surface model is **NP-hard** (Driemel et al.)
— do not naively build global catchments by enumeration.

### 4.4. Public sources

- **O'Callaghan, J.F. & Mark, D.M. (1984).** The extraction of drainage networks
  from digital elevation data. *CVGIP*, 28(3), 323–344.
  DOI:10.1016/S0734-189X(84)80011-0. (verified)
- **Tarboton, D.G. (1997).** A new method for the determination of flow
  directions and upslope areas in grid DEMs. *Water Resources Research*, 33(2),
  309–319. DOI:10.1029/96WR03137. (verified)
- **Quinn, P.F., Beven, K.J., Chevallier, P. & Planchon, O. (1991).** The
  prediction of hillslope flow paths… *Hydrological Processes*, 5(1), 59–79.
  DOI:10.1002/hyp.3360050106. (verified)
- **Freeman, T.G. (1991).** Calculating catchment area with divergent flow…
  *Computers & Geosciences*, 17(3), 413–422. DOI:10.1016/0098-3004(91)90048-I.
  (verified)
- **Holmgren, P. (1994).** Multiple flow direction algorithms… *Hydrological
  Processes*, 8(4), 327–334. DOI:10.1002/hyp.3360080405. (verified)
- **Driemel, A., Haverkort, H., Löffler, M. & Silveira, R.I. (2012).** Flow
  Computations on Imprecise Terrains. arXiv:1111.1651 (JoCG 2013). (verified)
- **Yu, S., van Kreveld, M. & Snoeyink, J. (1996).** Drainage queries in TINs.
  *Proc. SDH'96*, Delft. (verified, grey literature)
- **Jones, N.L., Wright, S.G. & Maidment, D.R. (1990).** Watershed delineation
  with triangle-based terrain models. *J. Hydraulic Engineering*, 116(10),
  1232–1251. DOI:10.1061/(ASCE)0733-9429(1990)116:10(1232). (verified)
- **Theobald, D.M. & Goodchild, M.F. (1990).** Artifacts of TIN-based surface
  flow modeling. *Proc. GIS/LIS'90*, 955–964. (verified, grey literature)
- **de Berg, M., Haverkort, H. & Tsirogiannis, C. (2011).** Implicit Flow
  Routing on Terrains… *SODA'11*, 285–296. (verified — year is **2011**, not 2009;
  third author is Tsirogiannis.)
- **De Smith, M.J., Goodchild, M.F. & Longley, P.A.** Geospatial Analysis —
  Gradient, slope and aspect. (verified — first author «De Smith».)
- **RichDEM** Flow Metrics docs (Freeman/Holmgren/Quinn formulas).
  richdem.readthedocs.io/en/latest/flow_metrics.html. (verified, secondary.)

### 4.5. Clean-room note

All four methods are standard public methods; no patents found on the algorithms
themselves. **CRITICAL:** implementations are **not** public domain — TauDEM is
GPLv2, CGAL is GPLv3; **do not take code**, only the published formulas (Tarboton
eq.1–6; gradient-of-plane; Freeman/Holmgren partition). Per-face gradient and
edge-crossing are general results of vector calculus and computational geometry. If
it becomes necessary to **construct exit points** of a trickle path on edges — this
is point construction, outside v1 scope (BRIEF §8): **STOP and consult**.

### 4.6. Pitfalls

- Raster D8/D-inf/MFD — 3×3 window = chart resampling, **prohibited**. Take only
  the face slope formula.
- Pits/flats on TIN are numerous (Theobald & Goodchild) → pre-processing strategy
  needed (see section 6, spilling saddles instead of raster filling).
- Surface model is NP-hard for "does water flow from p to q" → use topological order
  by elevation.
- Saddles split flow; a naive single-successor loses a branch.
- D8 — grid bias and 45° discretisation → not the primary method; baseline /
  flat-resolution only.
- Near-vertical faces (quay wall): small nz → large slope, numerically dangerous;
  walls are constrained edges and flow through them is likely a barrier — define the
  semantics explicitly.
- Edge-clamp (eq.4–6) **must not be skipped** — otherwise an inconsistent transition.
- MFD exponent p is a free parameter; fix and document it (determinism).
- Ties must be resolved deterministically (first in facet order) → byte-identical.

---

## 5. Flow accumulation / catchment area / channel initiation threshold

### 5.1. Definitions

- **Flow accumulation** — total upslope area (optionally weighted by load r)
  draining through an element; r=1 → contributing area.
- **Specific catchment area (SCA), a = A/b** — contributing area per unit contour
  width; removes resolution dependence; input to geomorphic thresholds and TWI.
- **Channel head / initiation** — upper end of a distinguishable channel.
- **Support-area threshold A_t** — minimum contributing area to declare a "channel".
- **Slope-area threshold** — `A·S^θ ≥ C`; Montgomery–Dietrich form `(A/b)·S² = const`.
- **Topological order** — every upslope element is processed before the one it
  drains into (Kahn / indegree-0).
- **Constant stream drop (Broscoe 1959)** — mean drop along channels of a given
  order is approximately order-independent; an objective threshold test
  (Tarboton et al. 1991).

### 5.2. Formulas

**Conservation:** `Σ_j P_ij = 1`, `0 ≤ P_ij ≤ 1` (Tarboton & Baker 2008, eq.1).

**Master recursion (element-agnostic; eq.3):**

```
A_i = r_i · Δ + Σ_{k: P_ki>0} P_ki · A_k
```

Δ — element area (for a TIN face — triangle area); explicitly stated as applicable
to **grid, TIN and contour-flow-tube** (verbatim from Tarboton & Baker 2008).
Terminates ⇔ the field is acyclic.

**SCA:** `a = A/b`; on TIN `b` is the length of the out-flow shared edge.

**D-infinity split:** `P_1=(α2-r)/(α2-α1)`, `P_2=(r-α1)/(α2-α1)`.

**Montgomery–Dietrich (1992, verbatim):**

```
(A/b)·S² = C,  C ∈ [25 m, 200 m]
  eq.(6): (A/b)S² = 25 m  (lower bound)
  eq.(5): (A/b)S² = 200 m (upper bound)
```

Channel heads in the band 25 < (A/b)S² < 200 m. (Dimensional forms: AS²=4000 m²
and AS²=500 m².)

**Generalised slope-area:** `A·S^θ ≥ C`, θ ≈ 1..2 (Montgomery–Dietrich 1988).

**Per-face steepest-descent (TIN):** see section 4; `2A_T = orient2d` exact.
For leadline: depths instead of elevations, downslope = deeper.

### 5.3. Algorithm (TIN): topological accumulation + FFN

1. Build flow-DAG: nodes = TIN faces; directed edge k→i with weight P_ki when
   spilling through a shared half-edge. DCEL twin/next → O(1) adjacency.
2. Check acyclicity; back-edge = closed depression → sink flag + low confidence,
   **not** raster fill.
3. Initialise `A_i = r_i·Δ_i`.
4. Kahn (indegree-0 peeling): emit faces with indegree 0, decrement successors;
   confluence emitted **only** after all contributors.
5. Sweep: add `P_ki·A_k` to each downslope face.
6. SCA `a_i = A_i/b_i` (out-edge length); slope `S_i` from per-face gradient.

**Facet-Flow Network (Rheinwalt et al. 2019)** — a published TIN-native analogue:
per-facet gradient + SCA via shared edges + BFS/topological accumulation where
confluence facets wait for all contributors. Cite as the public basis for "flow
accumulation on a TIN".

Complexity O(V+E) sweep; O(N log N) topological sort.

**Constant-stream-drop threshold (Tarboton, Bras & Rodriguez-Iturbe 1991):** for
candidate A_t extract the network, compute Strahler orders and drops, t-test the
mean 1st-order drop against higher orders; decrease A_t until first |t|>2; take
the smallest A_t with |t|<2.

### 5.4. Public sources

- **O'Callaghan & Mark (1984).** (see 4.4). (verified)
- **Tarboton, D.G. (1997).** (see 4.4). (verified)
- **Tarboton, D.G. & Baker, M.E. (2008).** Towards an Algebra for Terrain-Based
  Flow Analysis. Ch.12 in *Representing, Modeling and Visualizing the Natural
  Environment* (Innovations in GIS **13**), CRC Press. DOI:10.1201/9781420055504;
  full text hydrology.usu.edu/dtarb/TarbotonBakerFinal.pdf. (verified — eq.1, eq.3
  and applicability to grid/TIN/contour read verbatim.)
- **Rheinwalt, A., Goswami, B. & Bookhagen, B. (2019).** A Network-Based Flow
  Accumulation Algorithm for Point Clouds: Facet-Flow Networks (FFNs). *JGR: Earth
  Surface*, 124, 2013–2033. DOI:10.1029/2018JF004827; code
  github.com/Rheinwalt/FacetFlowNetwork. (verified — issue sometimes indexed as
  124(7).)
- **Moore, I.D., Grayson, R.B. & Ladson, A.R. (1991).** Digital terrain
  modelling… *Hydrological Processes*, 5(1), 3–30. DOI:10.1002/hyp.3360050103.
  (verified — definition of SCA a=A/b.)
- **Montgomery, D.R. & Dietrich, W.E. (1988).** Where do channels begin?
  *Nature*, 336(6196), 232–234. DOI:10.1038/336232a0. (verified)
- **Montgomery, D.R. & Dietrich, W.E. (1992).** Channel Initiation and the
  Problem of Landscape Scale. *Science*, 255(5046), 826–830.
  DOI:10.1126/science.255.5046.826. (verified — eq.5/6 read verbatim.)
- **Tarboton, D.G., Bras, R.L. & Rodriguez-Iturbe, I. (1991).** On the extraction
  of channel networks from digital elevation data. *Hydrological Processes*, 5(1),
  81–100. DOI:10.1002/hyp.3360050107. (verified)
- **Mark, D.M. (1988).** Network models in geomorphology. In Anderson (ed.),
  *Modelling Geomorphological Systems*, Wiley, 73–97. (verified — attribution via
  Tarboton & Baker 2008.)
- **TauDEM 5** docs — D-Infinity Contributing Area.
  hydrology.usu.edu/taudem/taudem5/help53/DInfinityContributingArea.html.
  (verified, secondary; do **not** copy code — GPL.)

### 5.5. Clean-room note

All methods are textbook public hydrology with peer-reviewed sources, in open source
for decades (TauDEM, GRASS r.watershed, SAGA, RichDEM). The TIN-native implementation
(per-facet gradient + shared-edge SCA + topological accumulation) is published as FFN
(Rheinwalt 2019, MIT-style code) and as the element-agnostic recursion for TIN in
Tarboton & Baker (2008). **Stop-flag:** exact weights for multi-edge split inside FFN
were behind a paywall and were **not** read verbatim — before coding multi-downslope-
edge split: either obtain the full Rheinwalt 2019 text, or design the split from first
principles (projection of the steepest-descent vector onto outgoing edges, weighted by
edge length) and **cite that construction**, not present it as the paper's formula.
Do not copy TauDEM/RichDEM/SAGA code.

### 5.6. Pitfalls

- **No raster** to "borrow" D8/D-inf — per-face gradient + half-edge.
- Acyclicity is a correctness requirement, not a detail; real closed depressions exist
  on the seabed (scour pits, basins) → sink flag + confidence, **not** fill.
- Flat/near-zero-gradient faces — ill-defined direction where double flips sign →
  use EXACT orient2d; for truly flat faces — deterministic tie-break, not epsilon.
- Confluence must wait for ALL contributors (topological order) — otherwise silent
  underestimation of SCA.
- Contour width b is not constant on a TIN — define it consistently (out-flow
  shared-edge length), otherwise SCA are not comparable across faces.
- Threshold constants are environment-specific (25–200 m — for soil-mantled
  Oregon/California; θ varies ~1..2). Expose θ, C as parameters +
  confidence note near-threshold values.
- Use SCA (a=A/b), not raw area — otherwise resolution-dependent incorrect channel heads.
- Tie-break in topological queue and equal slopes — fixed index, not hash-order.

---

## 6. Thalwegs / valley lines / channel network; drainage enforcement (ANUDEM)

> Combining two closely related topics: thalweg/ridge extraction and drainage
> enforcement / carving. On the seabed the terminology is inverted:
> "valley/thalweg" = channel/groove (local depth minima with convergent plan
> curvature), "ridge" = bank/sill.

### 6.1. Definitions

- **Thalweg** — line along the lowest part of a valley/channel; mathematically a
  slope-line in a zone of convergence (κc<0); physically the line of water/sediment
  concentration.
- **Ridge** — slope-line in a zone of divergence (κc>0); thalwegs and ridges are
  interlinked trees (Werner 1988).
- **Slope-line / steepest-descent line** — everywhere perpendicular to contours
  (Cayley 1859).
- **Critical points (Morse):** pit (minimum), pass/saddle, peak (maximum). Course
  lines (saddle↔pit) = thalwegs; ridge lines (saddle↔peak) = ridges (Cayley/Maxwell).
- **Surface network / Pfaltz graph** — nodes pit/pass/peak, edges channels/ridges.
- **Spilling saddle** — saddle through which an endorheic basin spills into a
  neighbour; connects depressions WITHOUT modifying the terrain.
- **Spurious pit** — local minimum artefact of sparse data, not a real basin.
- **Descending chain / breach channel / carving** — path forced to descend
  monotonically from sink to the lower outlet; filling raises the interior,
  breaching/carving lowers a narrow channel.
- **Constrained edge (CDT)** — segment forced as a triangulation edge;
  leadline marks carved thalwegs as constrained, immutable break-edges.

### 6.2. Formulas

**Plan curvature as thalweg criterion** (see section 3): κc<0 → convergent →
valley. (Validate sign convention on an analytic channel.)

**Catchment area + threshold:** `A(c) = area(c) + Σ_{upstream} A(u)`;
thalweg = `{c : A(c) ≥ A_threshold}` (see section 5).

**Transversal deviation (D8-LTD)** — non-dispersive tracing: choose the neighbour
that minimises the CUMULATIVE transverse deviation `Σ|TD_i|` from the true
downslope direction. Proven to converge to the exact slope-line as ds→0
(Orlandini 2014). **Key to a smooth thalweg without zigzag artefacts.**

**Significance criterion (pruning):** keep thalweg if `drainage_area ≥ A_c`; keep
ridge if `dispersal_area ≥ S_c` (Moretti & Orlandini 2023). Provides both the
level of detail and a measure of confidence.

**Pit test on TIN:** `isPit(v) = ∀ u∈1-ring(v): z[u] > z[v]` (strict; equality →
flat, handled separately).

**Saddle test (alternation count):** order the 1-ring cyclically,
`sign_i = sign(z[u_i]-z[v])`; `flips` = number of sign changes; `isSaddle(v) =
(flips ≥ 4)`. (Minimum=0 all-up, maximum=0 all-down, regular=2, saddle≥4 —
discrete Morse criterion of Banchoff.)

**ANUDEM descending-chain (tolerance-bounded):** for sink s find the lowest saddle
to the lower outlet o; force monotone descent s→saddle→o, lowering each node by at
most Tolerance: `z'[node] = max(z_target[node], z_orig[node] - Tolerance)`;
if monotonicity requires contradicting the data beyond Tolerance — **skip**.
In leadline original nodes have **zero** tolerance (they do not move), only inserted
thalweg vertices are lowered, and carved depth stays within the DEPARE bracket
(thalweg at 12 m between 10 and 15 m contours remains in [10,15]).

**Lindsay least-cost breach cost:** `Σ_path max(0, requiredZ_monotone - Z_cell)`;
the path minimises this (priority-flood with back-link). On TIN — vertices/edges
along the half-edge path; constrained mode limits max breach depth/length.

> Priority-Flood with epsilon (fill variant) is listed for reference; **filling in
> leadline is inappropriate** — it raises depth (shallows the seabed),
> anti-conservative for advisory bathymetry. Default is carving/breaching.

### 6.3. Algorithm (TIN): thalweg/ridge extraction (LANDMARK-inspired)

1. Find critical points (pit/saddle/peak) by traversing the half-edge 1-ring
   (alternation count).
2. From each saddle emit two steepest-descent lines (thalweg segments to pits) and
   two steepest-ascent lines (ridges to peaks).
3. Trace slope-lines over TIN faces (D8-LTD analogue on faces, non-dispersive).
4. Connect endorheic basins via **spilling saddles** instead of raster
   depression-filling — terrain is not modified.
5. Prune by A_c (thalwegs) / S_c (ridges).
6. Thalwegs/ridges are inserted as breaklines/constrained edges in the TIN;
   confidence from drainage area / rejunction length.

### 6.4. Algorithm (TIN): drainage enforcement (ANUDEM-style carving) — recommended

1. CDT with original nodes and constrained immutable edges (exact predicates, __int128).
2. Critical-point pass: classify pit/saddle/regular/peak (alternation count,
   CCW half-edge order).
3. Filter pits: mark spurious unless declared a real basin.
4. For each spurious pit s search by half-edge traversal for the lowest saddle on
   the catchment rim leading to a strictly lower vertex/outlet/boundary (search over
   critical points + monotone front, as in ANUDEM).
5. Build descending chain s→saddle→outlet; **insert new Steiner vertices strictly
   inside faces or on constrained edges**; do not move originals.
6. Lower the chain to a monotone profile, bounded by Tolerance and DEPARE bracket;
   if monotonicity requires contradicting the data beyond tolerance — skip (keep pit)
   + low confidence.
7. Mark carved thalweg as constrained break-edges (re-triangulation will not flip them).
8. Re-validate: pit-pass again; assert spurious-pit count ↓ and bracket holds;
   emit confidence (low along synthetic thalwegs).

Complexity ~O(P·log V) with saddle queue, P=#pits.

**Breaching/carving fallback (Soille 2003 / Lindsay 2016 hybrid):** priority-flood
queue over vertices with key (z, vertex-index) + back-link half-edge; trace back-links
downward from spurious pit; carve with monotone profile; selective/constrained mode
when depth/length thresholds are exceeded — **not** fill.

**Flat-edge rectification (Garbrecht–Martz 1997, ported):** detect flat configurations
(V-shape flat edges, sink nodes; Zhang et al. 2018); assign gradient "away from high +
toward low outlet" by inserting interior Steiner vertices with infinitesimally graded
depth (below Tolerance); connect in descending chain.

### 6.5. Public sources

**Thalwegs / surface networks:**

- **Cayley, A. (1859).** On Contour and Slope Lines. *Phil. Mag.*, 18(120),
  264–268. DOI:10.1080/14786445908642760. (verified)
- **Maxwell, J.C. (1870).** On Hills and Dales. *Phil. Mag.*, 40(269), 421–427.
  DOI:10.1080/14786447008640422. (verified)
- **Pfaltz, J.L. (1976).** Surface Networks. *Geographical Analysis*, 8(1),
  77–93. DOI:10.1111/j.1538-4632.1976.tb00530.x. (verified)
- **Werner, C. (1988).** Formal analysis of ridge and channel patterns…
  *Annals AAG*, 78(2), 253–270. DOI:**10.1111/j.1467-8306.1988.tb00206.x**
  (corrected DOI suffix; original …tb00205.x is wrong). (verified)
- **Peucker & Douglas (1975).** (see 3.6). (verified)
- **Tarboton (1997); O'Callaghan & Mark (1984); Orlandini et al. (2003);
  Orlandini & Moretti (2014).** D8-LTD / D-infinity (see 4.4 and below). (verified)
- **Orlandini, S., Moretti, G., Franchini, M., Aldighieri, B. & Testa, B.
  (2003).** Path-based methods for nondispersive drainage directions… *WRR*,
  39(6), 1144. DOI:10.1029/2002WR001639. (verified)
- **Orlandini, S. & Moretti, G. (2014).** Analytical basis for determining slope
  lines in grid DEMs. *WRR*, 50(1), 526–539. DOI:10.1002/2013WR014606. (verified)
- **Moretti, G. & Orlandini, S. (2023).** Thalweg and Ridge Network Extraction
  From Unaltered Topographic Data… *JGR: Earth Surface*, 128, e2022JF006943.
  DOI:10.1029/2022JF006943 (CC-BY). (verified — but proprietary terms "LANDMARK"
  and "average rejunction length" and the exact thalweg definition were **not**
  confirmed verbatim (paywall); check against the open-access PDF at
  idrologia.unimore.it before citing these terms.)
- **Lindsay, J.B. & Seibert, J. (2012/2013).** Measuring the significance of a
  divide… *IJGIS*, 27(7), 1453–1468. DOI:10.1080/13658816.2012.705289. (verified)
- **Montgomery & Dietrich (1989).** Source areas, drainage density, and channel
  initiation. *WRR*, 25(8), 1907–1918. DOI:10.1029/WR025i008p01907. (verified)
- **Pike, Evans & Hengl (2009).** (see 2.6). (verified)
- **Hormann, K. (1969).** Geomorphologische Kartenanalyse… *Z. Geomorph.*, 13,
  75–98. (**uncertain** — German original without accessible text; content confirmed
  only secondarily via Pike/Evans/Hengl 2009. Karl Hormann, not Kai Hormann.)
- **Pelletier, J.D. (2013).** A robust, two-parameter method for drainage networks…
  *WRR*, 49(1), 75–89. DOI:10.1029/2012WR012452. (verified)
- **Hooshyar, M. et al. (2016).** Valley and channel networks extraction based on
  local topographic curvature… *WRR*, 52(10), 8081–8102. DOI:10.1002/2015WR018479.
  (verified)

> **Attribution note (clean-room):** ZT (1987) correctly attributes the **profile**
> curvature; **tangential/planform** curvature (with the normal to the surface) was
> formalised later by **Krcho (1991)** / **Mitášová & Hofierka (1993)**,
> *Mathematical Geology*. Credit the "sign of plan/tangential curvature = valley vs
> ridge" criterion to Krcho/Mitášová–Hofierka, not ZT.

**Drainage enforcement / carving:**

- **Hutchinson, M.F. (1989).** A new procedure for gridding elevation and stream
  line data with automatic removal of spurious pits. *J. Hydrology*, 106(3–4),
  211–232. DOI:10.1016/0022-1694(89)90073-5. (verified)
- **Hutchinson, M.F., Xu, T. & Stein, J.A. (2011).** Recent Progress in the
  ANUDEM Elevation Gridding Procedure. *Geomorphometry 2011*, 19–22.
  geomorphometry.org/uploads/pdf/pdf2011/HutchinsonXu2011geomorphometry.pdf.
  (verified — description of "lowest adjacent saddle / descending chain condition /
  elevation tolerance" read verbatim.)
- **Hutchinson, M.F., Stein, J.A., Stein, J.L. & Xu, T. (2009).** Locally
  adaptive gridding of noisy high resolution topographic data. *18th IMACS/MODSIM
  Congress*, Cairns. mssanz.org.au/modsim09/F13/hutchinson.pdf. (verified — full
  author list is 4, not 2.)
- **ESRI.** How Topo to Raster works. (verified — independent public description of
  ANUDEM, Tolerance 1.)
- **Planchon, O. & Darboux, F. (2002).** A fast, simple and versatile algorithm to
  fill the depressions of DEMs. *CATENA*, 46(2–3), 159–176.
  DOI:10.1016/S0341-8162(01)00164-3. (verified — fill contrast.)
- **Barnes, R., Lehman, C. & Mulla, D. (2014).** Priority-Flood… *Computers &
  Geosciences*, 62, 117–127. DOI:10.1016/j.cageo.2013.04.024. (verified — works
  on irregular meshes too, can carve.)
- **Soille, P., Vogt, J. & Colombo, R. (2003).** Carving and adaptive drainage
  enforcement of grid DEMs. *WRR*, 39(12), 1366. DOI:10.1029/2002WR001879.
  (verified)
- **Lindsay, J.B. (2016).** Efficient hybrid breaching-filling sink removal…
  *Hydrological Processes*, 30(6), 846–857. DOI:10.1002/hyp.10648. (verified)
- **Garbrecht, J. & Martz, L.W. (1997).** The assignment of drainage direction
  over flat surfaces… *J. Hydrology*, 193(1–4), 204–213.
  DOI:10.1016/S0022-1694(96)03138-1. (verified)
- **Zhang, F., Zhou, Q., Li, Q., Wu, G. & Liu, J. (2018).** An enhanced approach
  for surface flow routing over drainage-constrained TINs. *Transactions in GIS*,
  **22(1), 43–57**. DOI:10.1111/tgis.12294. (verified — **corrected attribution**:
  first author is Fangli Zhang; "Loáiciga"/"Du" are NOT authors; volume/pages
  22(1):43–57, not 22(2):471–487. Closest published precedent for TIN drainage
  enforcement.)
- **Wang, L. & Liu, H. (2006).** An efficient method for identifying and filling
  surface depressions… *IJGIS*, 20(2), 193–213. DOI:10.1080/13658810500433453.
  (verified)

### 6.6. Clean-room note

All methods are standard public methods with peer-reviewed sources. ANUDEM drainage
enforcement is documented by the author himself (Hutchinson 1989; Hutchinson,
Xu & Stein 2011) AND independently in ESRI's public documentation — work from THESE
descriptions, not from the proprietary ANUDEM code. Pit/saddle classification,
per-face gradient flow (Jones et al. 1990), Priority-Flood (Barnes 2014; Wang &
Liu 2006), Planchon–Darboux, Soille 2003 carving, Lindsay 2016 breaching,
Garbrecht–Martz 1997 — all standard, widely described in open source (GRASS,
WhiteboxTools, TopoToolbox, RichDEM). No patents found on drainage enforcement /
breaching / priority-flood; ANUDEM is a commercial product but the METHOD is
published. **Trip-wire:** every carving step must trace to a citation; a step
without a source — STOP. If a specific Steiner heuristic/confidence weight lacks a
source — STOP. Cayley 1859 / Maxwell 1870 have not been read in full; content
confirmed via Pike/Evans/Hengl 2009.

### 6.7. Pitfalls

- **Sign direction:** seabed — deeper = lower. Filling **raises** the surface
  (shallows), anti-conservative → default is carving/breaching, not fill. Pin the
  convention in one place.
- Do not contradict the chart: original nodes have ZERO tolerance; lower only
  Steiner vertices, only within the DEPARE bracket; assert bracket.
- Do not fill real basins (declared sink list / depth+area threshold).
- Flats are a separate, more complex problem than pits (V-shape flat edges, sink
  nodes; Zhang 2018); naive steepest descent stalls → graded Steiner insertion
  (Garbrecht–Martz) before tracing.
- Curvature sign convention differs between packages — validate on a channel.
- Pure D8 produces a staircase-jagged thalweg → use D8-LTD / continuous face-aspect
  tracing, not post-smoothing.
- Depressions: raster depression-filling is **prohibited** (chart modification) →
  spilling-saddle.
- Curvature (2nd derivative) is noisy on sparse TIN → flow/topology methods are
  preferable to plan curvature there.
- A_threshold sharply changes network density — it is a parameter; show sensitivity
  in the gate.
- Polyline smoothing can push a thalweg outside the face / across constrained edges —
  smooth **only new nodes** and check exact orient2d (remained inside face).
- Saddles can be degenerate (monkey saddle, flat faces, equal elevations) →
  deterministic tie-break (reproducibility).
- Steiner explosion: carving + re-triangulation can flip Delaunay edges → mark
  thalweg as constrained, insertions go inside faces / onto constrained edges
  (no constructed intersections in v1).
- Over-carving ("quarry") → limit depth/length, fall back to pit + low confidence.
- Confidence is required along carved chains; gate displays it via transparency/hatching.
- Validate against held-out DTM (RMSE ↓ vs naive), not against itself.

---

## 7. Anisotropic / directional interpolation along slope

### 7.1. Definitions

- **Geometric anisotropy** — correlation is the same after a linear transformation
  (rotation+scale); range varies with direction, sill does not. Ellipse with
  major/minor axes.
- **Zonal anisotropy** — sill varies (nested structure with ∞ range in one direction).
- **Anisotropy ratio** — `a = range_major/range_minor (≥1)`.
- **Anisotropy angle/azimuth** — orientation of the major axis of maximum continuity
  (in leadline — along slope/channel).
- **Structure tensor** — local 2×2 gradient covariance; eigenvectors → orientation,
  eigenvalues → directional strength.
- **LVA** — anisotropy angle and ratio are given as a field over the domain.
- **Coherence** — `c = (λ1-λ2)/(λ1+λ2) ∈ [0,1]`; controls the iso↔aniso transition.
- **Per-face gradient** — constant ∇z on a face (P1/barycentric shape functions).

### 7.2. Formulas

**Reduced anisotropic distance:**

```
h' = sqrt((dx·cosφ + dy·sinφ)² + ((-dx·sinφ + dy·cosφ)/a)²)
```

Equivalent quadratic form: `h'² = hᵀ M h`, `M = Rᵀ·diag(1, 1/a²)·R` —
symmetric positive-definite metric. (Angle convention: KRIGE2D `φ = 90° - θ1`;
**record in `DECISIONS.md`**.)

**Anisotropic variogram:** `γ(dx,dy) = γ_iso(h'(dx,dy))` (anisotropy introduced
ONLY through distance).

**Ordinary kriging:** `Σ_j λ_j·γ(x_i,x_j) + μ = γ(x_i,x0)` ∀i; `Σ_j λ_j = 1`;
estimate `z*(x0)=Σ λ_j z(x_j)`; variance `σ²_OK` → confidence (section 9).

**Anisotropic/directional IDW:** `z*(x0)=(Σ w_i z_i)/(Σ w_i)`, `w_i = 1/(h'_i)^p`.

**Steering matrix (Takeda 2007):**

```
C_i = γ_i · U(θ_i) · diag(σ_i, 1/σ_i) · U(θ_i)ᵀ
```

θ_i, σ_i, γ_i from SVD of the local gradient matrix. Kernel is stretched ALONG
the contour (⊥ gradient).

**Steering kernel weight:**
`K(x_i-x0) = (sqrt(det C_i)/(2πh²))·exp(-(x_i-x0)ᵀ C_i (x_i-x0)/(2h²))`.

**Coherence / transition:** `c=(λ1-λ2)/(λ1+λ2)`, `a(c)=1+(a_max-1)·c`.

**Per-face gradient (P1):** `grad z = Σ_k z_k·grad N_k = const on face`,
`grad N_k = (1/(2A))·[y_{k+1}-y_{k+2}; x_{k+2}-x_{k+1}]`, `2A=orient2d(v1,v2,v3)`.

**Structure tensor at vertex (1-ring):**
`S(v) = (Σ_{f∈ring} A_f·g_f g_fᵀ)/(Σ A_f)`, `g_f = grad z|_f`. SVD → θ(v), c(v).

**LVA non-Euclidean distance:** `d_LVA(a,b) = min_P Σ_{(u,v)∈P}
sqrt((v-u)ᵀ M(mid) (v-u))` (Dijkstra over TIN graph); then MDS/landmark-Isomap →
Euclidean embedding (ensures positive-definiteness of kriging).

### 7.3. Algorithm (TIN): gradient-guided / steering

1. Per-face gradient g_f (barycentric shape functions).
2. At vertex: area-weighted structure tensor S(v) over 1-ring half-edge.
3. SVD S(v) → θ(v) (major axis ⊥ gradient = along contour), λ1,λ2.
4. `c(v)=(λ1-λ2)/(λ1+λ2)`, `a(v)=1+(a_max-1)·c`, steering matrix C_v.
5. For a new vertex x0 in the face: weights of neighbouring nodes = steering kernel
   with barycentrically-interpolated C; estimate = weighted mean.
6. Confidence ← c(v).

Complexity O(F) for gradients + O(deg) per vertex; 2×2 SVD is closed-form.

### 7.4. Algorithm (TIN): LVA kriging over TIN graph

1. Field θ(v), a(v) from structure tensor.
2. TIN graph (DCEL): edge weight = anisotropic length with local M.
3. Dijkstra over half-edge → shortest anisotropic distances.
4. MDS/landmark-Isomap → q-dimensional embedding.
5. Standard isotropic kriging in embedding space; return estimate + variance.

Use when direction is strongly curved (meandering channel).

### 7.5. Public sources

- **Isaaks, E.H. & Srivastava, R.M. (1989).** An Introduction to Applied
  Geostatistics. Oxford Univ. Press. ISBN 0-19-505012-6. (verified)
- **Goovaerts, P. (1997).** Geostatistics for Natural Resources Evaluation.
  Oxford Univ. Press. ISBN 0-19-511538-4. (verified)
- **SAS/STAT** — PROC KRIGE2D: Geometric Anisotropy. (verified — rotation/scale
  matrices, reduced distance.)
- **Kim, J. & Deutsch, C.V. (2022).** Calculation and Modeling of Variogram
  Anisotropy. *Geostatistics Lessons*.
  geostatisticslessons.com/lessons/variogramanisotropy. (verified)
- **Ribeiro, P.J. & Diggle, P.J.** geoR — `coords.aniso`.
  rdrr.io/cran/geoR/man/coords.aniso.html. (verified)
- **Takeda, H., Farsiu, S. & Milanfar, P. (2007).** Kernel Regression for Image
  Processing and Reconstruction. *IEEE TIP*, 16(2), 349–366.
  DOI:10.1109/TIP.2006.888330. (verified)
- **Takeda, H. (2010).** *Locally Adaptive Kernel Regression Methods for
  Multi-dimensional Signal Processing* (PhD thesis, UC Santa Cruz, advisor
  Milanfar). (verified — exact title "…Multi-dimensional Signal Processing".)
- **Boisvert, J.B. & Deutsch, C.V. (2011).** Programs for kriging and SGS with
  LVA using non-Euclidean distances. *Computers & Geosciences*, 37(4), 495–510.
  DOI:10.1016/j.cageo.2010.03.021. (verified)
- **Boisvert, J.B., Manchuk, J.G. & Deutsch, C.V. (2009).** Kriging in the
  Presence of LVA Using Non-Euclidean Distances. *Math. Geosciences*, 41(5),
  585–601. DOI:10.1007/s11004-009-9229-1. (verified)
- **CCG** Report 09, paper 103 — Kriging and Simulation with LVA (2007). (verified)
- **Nentchev, A.** PhD thesis (TU Wien), *Numerical Analysis and Simulation in
  Microelectronics by Vector Finite Elements*, §4.1.3 (constant P1 gradient,
  eq. 4.41). (verified)
- **Guermond, J.-L.** Finite Element Interpolation, lecture notes (Texas A&M,
  M610). (**uncertain** — P1 shape functions = barycentric confirmed, but the
  explicit constant-gradient formula was not confirmed verbatim in these notes;
  use Nentchev §4.1.3 for the formula.)

### 7.6. Clean-room note

All four families are long-published standard methods. The underlying mathematics
(rotation/scale, structure tensor, kriging, Dijkstra, MDS, P1 gradients) is public
domain. **Note on steering kernels:** specific product implementations by
Milanfar/Takeda are covered by US patents (e.g. 7,889,950; 8,264,614; 8,755,636) —
these are system/device patents, not on the mathematics published in IEEE TIP. For
portfolio cleanliness **do not copy code/pipelines** from these implementations;
take the structure tensor and anisotropic kernel formulas from the IEEE TIP 2007
paper / dissertation and implement independently for TIN. Commercial use requires
separate legal review. LVA kriging and geometric anisotropy are academic classics
with no patent flags. Mixing via structure-tensor coherence is a published practice
(steering literature), not a homemade heuristic; a specific `a(c)` function without
a source → STOP/calibrate.

### 7.7. Pitfalls

- Angle convention (azimuth vs math; major/minor) diverges — fix one, otherwise
  slope will "rotate" 90°.
- Anisotropy ratio squared in the distance — large a_max → near-degenerate metric
  and overextrapolation (artefact "striping"). Limit a_max, tie to c.
- Structure tensor is noisy on thin faces (g_f ~ 1/(2A)) → area weighting helps,
  but CDT quality is critical; discard/dampen sliver faces.
- At saddles/extrema c is small or direction is undefined → smooth transition to
  isotropy (a→1), otherwise a fictitious channel is invented.
- LVA non-Euclidean does **not** guarantee positive definiteness — without MDS
  kriging gives negative variances. **Do not skip MDS.**
- Determinism: Dijkstra with equal weights and 2×2 SVD → byte-identical; fixed
  edge traversal order (by half-edge indices), deterministic tie-break.
- **BRACKET:** directional stretching can push a value further outside the contour
  corridor than isotropy — verify that the synthetic 12 m remains in [10,15].
- Anisotropic metric is for WEIGHTS, not predicates; orient2d/inCircle remain exact
  integers.
- Gaussian steering kernel has ∞ support — limit neighbourhood by k-ring/radius.
- Confidence must reflect both directional strength (c) and interpolation
  uncertainty (variance/cross-validation).

---

## 8. Confidence / uncertainty field

### 8.1. Definitions

- **Kriging variance σ²_OK** — BLUP error variance; **depends only on the variogram
  and data geometry, NOT on values** (homoscedastic). Advantage (computable in advance
  from TIN geometry) and documented limitation (does not reflect local terrain
  variability).
- **Variogram γ(h)** — measure of autocorrelation, `γ(h)=½·E[(Z(x)-Z(x+h))²]`.
- **Interpolation variance (Yamamoto 2000)** — data-dependent alternative:
  kriging-weight-weighted mean of squared deviations of data from estimate.
- **Cross-validation error-distance field (Etherington 2020)** — empirical field
  from leave-one-out errors normalised by distance to data; **requires no variogram**
  (main advantage for TIN).
- **Natural neighbour distance δ** — smoothed measure of remoteness from data.
- **TPU/TVU (CUBE, Calder & Mayer 2003)** — hydrographic uncertainty of MEASUREMENTS
  (not interpolation); language for per-cell confidence in bathymetry.
- **Confidence field (leadline)** — per-vertex/per-face scalar; high at original
  constraint nodes (Consistency → zero error → maximum confidence), low in wide gaps.

### 8.2. Formulas

**OK estimator + system:** `Z*(x0)=Σ w_i z_i`, `Σ w_i = 1`;
`Σ_j γ_ij w_j - μ = γ_i0`, `Σ_j w_j = 1`.

**OK variance:** `σ²_OK(x0) = μ + Σ_i w_i·γ_i0` (depends only on γ and geometry).

**Yamamoto interpolation variance:** `s²_O(x0) = Σ_i w_i·(z_i - Z*(x0))²`
(valid only when w_i ≥ 0).

**Natural neighbour distance:** `δ_ci = (Σ D_ci)/#D_ci`.

**Rate of error:** `r_i = |z_i - ẑ_i|/δ_i` (ẑ_i — leave-one-out estimate).

**Error estimate:** `ê_i = r̂_i·δ_i` (r̂ — interpolated rate-of-error field).
confidence ~ inversely proportional to ê.

**IDW weights (for comparison):** `w_i(x) = D(x,x_i)^(-p)/Σ_j D(x,x_j)^(-p)` —
on its own does NOT provide uncertainty.

**Confidence heuristic for TIN (synthesis of public error drivers, subject to calibration):**

```
C(v) = exp( -[α·(d(v)/d_ref)² + β·κ(v)/κ_ref] ) / (1 + γ·(1/ρ(v))),  C∈(0,1]
```

`d(v)` — distance to nearest constraint edge/node (DCEL); `κ(v)` — curvature
(morphological ambiguity); `ρ(v)` — original data density in k-ring;
α,β,γ,d_ref,κ_ref — calibratable. At original nodes d=0 ⇒ C=1.

### 8.3. Algorithm (TIN): configuration confidence (distance/density)

1. For a new vertex v determine the incident face/neighbourhood in DCEL.
2. Traverse half-edge to find constrained edges and original nodes; `d(v)` — minimum
   distance to nearest constraint (double — metric, not predicate). Measure to
   **edges**, not just nodes.
3. Density ρ(v): k-ring via twins, count original nodes / total area.
4. u_config grows with d(v) and 1/ρ(v) (Amante & Eakins 2016).
5. Normalise to C∈(0,1]; original nodes → C=1.
6. Export per-vertex C; render as transparency/hatching.

Deterministic (fixed DCEL order).

### 8.4. Algorithm (TIN): Etherington cross-validation error-distance field

1. Leave-one-out: for each original node exclude it and interpolate ẑ_i with the
   same TIN method used in production.
2. δ_i — mean distance to edge-adjacent original nodes (half-edge).
3. `r_i = |z_i - ẑ_i|/δ_i`.
4. Field r̂ by interpolating r_i over the TIN.
5. For a new vertex v: `ê_v = r̂_v·δ_v`.
6. `C = 1/(1+ê/ê_ref)`; export. Invariant: at original nodes δ→0, C→1.

Main advantage: **no variogram model required** (which is hard to estimate
honestly on a sparse chart).

### 8.5. Public sources

- **Cressie, N.A.C. (1993).** Statistics for Spatial Data, rev. ed. Wiley.
  Ch. 3. DOI:10.1002/9781119115151.ch3. (verified)
- **Goovaerts, P. (1997).** (see 7.5). ISBN 978-0195115383. (verified)
- **Data interpolation with Kriging — Coastal Wiki.**
  coastalwiki.org/wiki/Data_interpolation_with_Kriging. (verified — OK formulas
  eq.7/9/11/12.)
- **Yamamoto, J.K. (2000).** An Alternative Measure of the Reliability of Ordinary
  Kriging Estimates. *Mathematical Geology*, 32(4), 489–509.
  DOI:10.1023/A:1007577916868. (verified)
- **Heuvelink, G.B.M. & Pebesma, E.J. (2002).** Is the ordinary kriging variance
  a proper measure of interpolation error? *Proc. 5th Int. Symp. Spatial Accuracy
  Assessment*, RMIT, 179–186. (verified)
- **Journel, A.G. (1994).** Modeling Uncertainty: Some Conceptual Thoughts. In
  Dimitrakopoulos (ed.), *Geostatistics for the Next Century*, Kluwer, 30–43.
  DOI:10.1007/978-94-011-0824-9_5. (verified — original publisher Kluwer, not Springer.)
- **Etherington, T.R. (2020).** Discrete natural neighbour interpolation with
  uncertainty using cross-validation error-distance fields. *PeerJ Computer
  Science*, 6, e282. DOI:10.7717/peerj-cs.282 (open access). (verified — formulas
  δ, r, ê read verbatim.)
- **Amante, C.J. & Eakins, B.W. (2016).** Accuracy of Interpolated Bathymetry in
  Digital Elevation Models. *J. Coastal Research*, 76(sp1), 123–133.
  DOI:10.2112/SI76-011. (verified — uncertainty grows with distance/slope/curvature,
  decreases with density.)
- **Sibson, R. (1981).** A brief description of natural neighbour interpolation. In
  Barnett (ed.), *Interpreting Multivariate Data*, Wiley, 21–36. (verified)
- **Calder, B.R. & Mayer, L.A. (2003).** Automatic processing of high-rate,
  high-density multibeam echosounder data (CUBE). *G-Cubed*, 4(6), 1048.
  DOI:10.1029/2002GC000486. (verified — domain context for per-node uncertainty,
  NOT a method to copy.)

### 8.6. Clean-room note

All methods are public with DOI/URL. Kriging and kriging variance are textbook
classics (Cressie 1993, Goovaerts 1997), public-domain mathematics. Etherington
2020 — open-access (CC-BY). Yamamoto 2000 — weighted scatter, not patentable.
Amante & Eakins 2016 — NOAA/CIRES work, public. Natural neighbour — Sibson 1981,
public domain. **CUBE is listed as domain language for per-cell uncertainty, NOT as
a method to implement** (we are concerned with interpolation uncertainty, not
measurement uncertainty). **Stop-flag:** the specific functional form of the
confidence heuristic (exp-decay composition of d/ρ/κ) is an engineering composition
of publicly documented error drivers, **not** a reproduction of another algorithm;
calibrate empirically, do not present as a published method. If introducing a
non-public heuristic — STOP. Distances for confidence are a metric (double is
acceptable) but **not** in topological predicates.

### 8.7. Pitfalls

- **Homoscedasticity of σ²_OK:** identical for flat seabed and a cliff at the same
  geometry. As the ONLY measure — a documented flaw (Journel 1994; Heuvelink &
  Pebesma 2002). A data-dependent layer is needed (Yamamoto / curvature).
- Kriging requires a variogram; on a sparse contour it is hard to estimate honestly
  — risk of self-deception. Etherington (without variogram) is safer.
- IDW and linear face interpolation do **not** yield uncertainty — build confidence
  as a separate layer.
- Yamamoto is valid only when w_i ≥ 0 (negative weights from clustering break it).
- A pretty confidence field does NOT prove calibration → reliability check (C bins
  vs RMSE against held-out DTM).
- Do not confuse MEASUREMENT uncertainty (TPU/TVU/CUBE) with INTERPOLATION uncertainty.
- Distance to constraint must be measured to **edges**, not just nodes (a long edge
  far from its vertices is still close to the data).
- Determinism: byte-identical on the same chart; fixed half-edge order.
- Extrapolation boundary (outside convex hull of data): any measure underestimates
  real error → separate mask / minimum C.
- Normalisation values d_ref/κ_ref/ê_ref must be calibrated, not taken from thin air
  (otherwise magic numbers).

---

## 9. Interpolation on TIN faces

### 9.1. Definitions

- **Barycentric coordinates (λ0,λ1,λ2)** — point as weighted sum of vertices,
  λ_i≥0, Σ=1.
- **C0 / C1** — C0: surface is continuous (no elevation discontinuities); C1: first
  derivatives are also continuous (no kinks at edges).
- **Terracing/faceting** — artefact of linear TIN interpolation: flat tilted facets
  with discontinuous slope at edges, "stepped" terrain on slope maps and angular
  contours.
- **Bernstein-Bezier (BB) form** — degree-n polynomial on a simplex via Bernstein
  basis and control ordinates.
- **Natural neighbours** — points whose Voronoi cells border the query cell.
- **Sibson coordinates** — fraction of "stolen" Voronoi area, normalised.
- **Transfinite interpolation / Coons** — over the boundary CURVES of the domain
  (Boolean sum).

### 9.2. Formulas

**Linear barycentric (plane through 3 vertices) — Stage-3 reference:**

```
z(P) = λ0·z0 + λ1·z1 + λ2·z2,  λ0+λ1+λ2 = 1
λ0 = A(P,V1,V2)/A;  λ1 = A(V0,P,V2)/A;  λ2 = A(V0,V1,P)/A,  A(·)=½·orient2d(·)
```

C0, not C1. Inside the face `z(P) ∈ [min(z_i), max(z_i)]` (convex combination when
λ_i≥0) → directly supports **bracket**. λ_i expressed via exact orient2d:
numerators/denominator are exact __int128, division done once per evaluation.

**Face linear gradient:** constant vector; solved from
`(V1-V0)·grad = z1-z0`, `(V2-V0)·grad = z2-z0`; denominator `2A`. Discontinuous
at edges → cause of terracing and basis of per-face slope/flow.

**Sibson NN (C0):** `f(x) = Σ_i λ_i(x)·z_i`, `Σ λ_i = 1`, `Σ λ_i p_i = x`
(local-coordinate property = linear precision). C1 everywhere except nodes (C0);
value always within range of used z_i.

**Sibson C1 (gradient-blend):** `I1(x) = Σ_i λ_i(x)·(z_i + ½·g_iᵀ(x-p_i))`
(quadratic precision; in general NOT strictly C1 — true C1 is given by Farin BB-cubic).

**Clough-Tocher (HCT):** face split by centroid into 3 micro-triangles; on each
a cubic `p(b) = Σ_{i+j+k=3} c_ijk·B³_ijk(b)`,
`B³_ijk(b) = (3!/(i!j!k!))·b0^i b1^j b2^k`. 10 DOF/patch provides C1 within and
between faces; reduced-HCT linearly interpolates cross-boundary derivative along
the edge.

**Coons (bilinear, over 4 curves):**

```
x(u,v) = (1-u)c0(v) + u·c1(v) + (1-v)d0(u) + v·d1(u)
         - [1-u  u]·[[x00 x01],[x10 x11]]·[1-v  v]ᵀ
```

Defined on a QUADRILATERAL, not directly on a triangular face.

### 9.3. Algorithm (TIN): linear barycentric (per-face) — Stage 3 primary

1. Locate: find face T containing P (point-location via DCEL; orient2d sign along
   3 edges).
2. Three signed sub-triangle areas via exact orient2d (__int128).
3. λ_i = area_i / total (one division; everything before is integer).
4. `z(P) = Σ λ_i z_i`. Face gradient — 2×2 once per face (cache).
5. Optional: confidence = f(distance to nearest vertex / density).

O(1) per query after localisation; localisation O(log n) or O(1) by marching.
Respects all original vertices and constrained edges automatically.

### 9.4. Algorithm (TIN): Clough-Tocher (reduced HCT) C1 over CDT

1. Gradient g_v at each vertex: weighted LSQ plane over 1-ring (half-edge).
2. Centroid C + 3 micro-triangles per face.
3. BB ordinates at edges from (z_v, g_v).
4. Cross-boundary derivatives (reduced: linear interpolation along edge) → C1
   between adjacent faces.
5. Central ordinate from C1 between the three micro-patches.
6. Evaluate: locate face → micro-triangle → cubic in BB form.

Pre-processing O(n), evaluation O(1). New module (Open/Closed), does not touch
cdt/dcel. **BRACKET RISK:** C1 cubic can overshoot [min,max] of vertices at sharp
walls → **violation counter required**; on violations — monotone/positivity-
preserving variant or local fallback to linear.

### 9.5. Public sources

- **Sibson, R. (1981).** (see 8.5). (verified — primary NN source.)
- **Sibson, R. (1980).** A vector identity for the Dirichlet tessellation. *Math.
  Proc. Camb. Phil. Soc.*, 87(1), 151–155. DOI:10.1017/S0305004100056589.
  (verified — local-coordinate property.)
- **Clough, R.W. & Tocher, J.L. (1965).** Finite Element Stiffness Matrices for
  Analysis of Plates in Bending. *Proc. Conf. Matrix Methods in Structural
  Mechanics*, Wright-Patterson AFB, 515–545. (verified — original HCT source;
  proceedings often dated 1966.)
- **Farin, G. (2002).** Curves and Surfaces for CAGD, 5th ed. Morgan Kaufmann.
  ISBN 978-1-55860-737-8. (verified — barycentric coordinates, triangular Bezier,
  BB, Coons, Farin BB-cubic NN.)
- **Park, S.W., Linsen, L., Kreylos, O., Owens, J.D. & Hamann, B. (2006).**
  Discrete Sibson Interpolation. *IEEE TVCG*, 12(2), 243–253.
  DOI:10.1109/TVCG.2006.27. (verified — example of why "fast Sibson" rasterises →
  conflict with TIN-only.)
- **Tinfour** — Natural Neighbor Interpolation (Apache-2.0).
  gwlucastrig.github.io/TinfourDocs/NaturalNeighborIntro. (verified — permissive,
  unlike CGAL/GPL.)
- **ESRI ArcGIS Pro** — How Surface Contour works (linear TIN artefacts).
  (verified.)
- **HCT element — DefElement.** defelement.org/elements/hsieh-clough-tocher.html.
  (**uncertain** — defines HCT/DOF/C1-conditions, but does NOT explicitly describe
  centroid-split and BB-structure; use Farin / Clough-Tocher 1965 for those.)

> **Stop-flag (clean-room):** the C1-NN source "Bobach, Farin, Hansford, Umlauf …"
> was **rejected** during verification (conflation of two works with wrong authors/URL).
> Correct attributions: C1 NN interpolant `I1(x)=Σλ_i(z_i+½g_iᵀ(x-p_i))` —
> **Sibson himself (1981)** ("Sibson's C1 interpolant"); truly C1 BB-cubic
> variant — **Farin, G. (1990)**, "Surfaces over Dirichlet tessellations", *CAGD*
> 7; C2 variant — **Hiyoshi & Sugihara (2004)**, ICCSA 2004. "Natural neighbor
> interpolation and order of continuity" — **Bobach & Umlauf (2006)**, GI LNI
> (secondary survey). Use these before adding entries to `GLOSSARY.md`, not the
> rejected entry.

### 9.6. Clean-room note

All methods are classical, published for decades, patent-clean. Barycentric/linear
TIN — fundamental (Möbius), public domain. Clough-Tocher (1965) — 60 years in use,
available in SciPy (BSD) and textbooks. Sibson NN (1980/1981) — public domain,
implemented in Tinfour (Apache-2.0). Coons — 1960s. **CGAL contains NN but is GPLv3
— DO NOT look at its code** (constraint §4); take formulas from papers/textbooks.
**Trip-wire:** "discrete Sibson" via pixel buffer — raster discretisation, against
TIN-only (§2) — STOP. Exact Sibson "stolen area" constructs circle intersection
points — against the "no constructed intersection points" invariant (§3); this is
a structural property, not an FP fix ⇒ use NN only with an explicit solution for
computing weights within exact predicates, otherwise **reject**.

### 9.7. Pitfalls

- Linear is NOT C1: discontinuous gradient → terracing on slope maps and angular
  contours. Motivation for Stage 4; do not present linear slope as "smooth".
- Clough-Tocher overshoot: C1 cubic can exit [min,max] at walls → bracket risk;
  violation counter is required, use monotone variant if needed.
- Sibson NN vs constrained edges: the basic version ignores mandatory CDT edges →
  "leaking" through walls/contours, violating consistency/bracket. Structural conflict
  with leadline architecture.
- Sibson requires circle intersection points → against "no constructed intersection
  points"; "discrete Sibson" fixes this by rasterising → against TIN-only. Dead end
  without a separate solution.
- Vertex gradient estimation (CT, C1-NN) is noisy on sparse data — extra degree of
  freedom / source of artefacts.
- Coons bilinear: tangent creases at boundaries; not defined on a triangle without
  generalisation (triangular Coons — Arnal & Lluch, outside v1-scope).
- Determinism: 1-ring traversal in fixed half-edge order, no hash-order.
- Smooth methods (CT, NN) visually mask uncertainty → show confidence separately.
- Barycentric/areas are exact integers, but final z(P) is rational → fixed order
  and rounding on export.

### 9.8. Smooth upscaling: normal-based tessellation vs true C1, and breakline preservation

**Context.** Upscaling (splitting a face into sub-triangles and evaluating z at
sub-vertices) does NOT itself produce smoothness — it only renders the given function
at finer resolution. If the underlying estimate is C0-at-edges (P1 OR per-vertex MLS
correction), the original edges remain VISIBLE as SLOPE kinks (faceting), even after
the elevation step is removed. For edges to DISAPPEAR, slope continuity (C1/G1) is
needed across free edges while PRESERVING the discontinuity at breaklines.

**Normal-based tessellation (for 3D-model silhouettes — NOT heightfield):**

- **Curved PN triangles** (Vlachos, Peters, Boyd, Mitchell 2001): face → cubic
  Bezier triangle (10 control points) from 3 vertices + 3 normals; normal for shading
  — separate quadratic. Honest status (paper quotes): "smoother, though *not necessarily
  everywhere tangent continuous*, silhouette"; "normal continuity of neighboring facets is
  *restricted to the shared vertices*". Geometry is **C0 across edges**, not G1. Importantly
  — the authors themselves state: "*smooth interpolating schemes often generate extraneous
  creases*" (Fig.12): true C1 gives real smoothness but can "ring"/overshoot.
- **Phong tessellation** (Boubekeur & Alexa 2008): project point onto 3 vertex tangent
  planes + barycentric blend; quadratic, cheaper than PN, shape-factor α between flat and
  curved. Quote: "the collection of quadratic patches *forms a C0 continuous surface* …
  *Across edges or vertices the tangents are not continuous*". Again **only C0**.
- **Not usable for our heightfield by construction:** both are parametric 3D patches;
  they **move xy** (inflate the silhouette). We have z=f(x,y) on a FIXED grid; originals
  and constrained edges are immutable (originals-exact). Moving xy breaks the grid and
  wall. Cannot be used as-is; valuable as a reference (normal-based) and honest
  counter-example for the article.

**True C1 over heightfield (suitable):**

- **Clough-Tocher (reduced HCT)** — §9.4: truly C1 across edges, z=f(x,y), originals exact.
- **Farin BB-cubic NN** (Farin 1990) — truly C1, but NN "leaks" through constrained edges (§9.7).
- **Gregory / Chiyokura–Kimura 1983** — G1 stitching with independent cross-boundary derivatives;
  overkill for heightfield+triangles but establishes the mechanism for tangent matching at seams.

**Breakline preservation (for any C1 scheme):** an edge marked as crease (wall-flag OR dihedral
threshold — mechanism 055) is **excluded** from cross-boundary derivative matching: slopes across it
are NOT stitched, the discontinuity is preserved (wall = vertical fault, contour break-edge). Same
crease-tagging as in 055/057; sharp-feature by dihedral is standard (X3D creaseAngle;
piecewise-smooth subdivision — Hoppe 1994, DeRose 1998 semi-sharp creases).

**Conclusion (method choice).** The only one surveyed that gives TRUE C1 on a heightfield with
immutable xy — **Clough-Tocher reduced-HCT** (C1 experiment candidate, with bracket-clamp +
overshoot counter, §9.4/9.7). PN/Phong were surveyed and deferred (C0 only + they move xy).

**Sources (verified 2026-06-21):**

- **Vlachos, A., Peters, J., Boyd, C. & Mitchell, J.L. (2001).** Curved PN Triangles. *Proc. 2001
  Symp. Interactive 3D Graphics (I3D '01)*, 159–166. DOI:10.1145/364338.364387. (verified — PDF text,
  tangent-continuity citations verified manually.)
- **Boubekeur, T. & Alexa, M. (2008).** Phong Tessellation. *ACM TOG* 27(5), SIGGRAPH Asia 2008,
  Art. 141. (venue + C0 citation verified from PDF; **exact DOI/article number — verify**.)
- **Chiyokura, H. & Kimura, F. (1983).** Design of Solids with Free-Form Surfaces. *ACM SIGGRAPH
  Computer Graphics* 17(3), 289–298. (G1 Gregory cross-boundary; abstract via secondary sources,
  **primary text not read — uncertain**.)
- **Hoppe, H. et al. (1994).** Piecewise Smooth Surface Reconstruction. *SIGGRAPH '94*. (sharp-edge
  tagging — **primary source not verified, reference only**.)

### 9.9. Smoothness and kink criteria — HOW TO MEASURE CORRECTLY (project canon)

> Established after an error: the metric "dihedral angle by **finite difference at 25% into the face**"
> (057) produced the WRONG conclusion "naive is smoother than any upscaling". On a CURVED C1 patch it
> captures curvature (the smoothing itself) and writes it as "kink" → penalises C1 for its benefit.
> Below are the correct criteria, verified on a minimal example (10 m square, diagonal A-C=5 m,
> B-D=7 m, vertical normals; `tools/ct_square_demo.cpp`, P1 vs Clough-Tocher).

**Two DIFFERENT questions — two instruments.**

**1. KINK (locally, at edge) — dihedral angle between normals of two faces.**
`θ_e = ∠(n(f1), n(f2))`, n — normal of the reconstructed surface at the edge. C0-facets: θ_e = angle
between facets; **C1 ⟺ θ_e = 0**. For a CURVED surface, take the normal from the **analytic gradient**
at the edge point (`cloughTocherGradAt`), NOT from a finite difference at an offset. Example: **P1 = 31.6°, CT = 0.0°**.
Source: Grinspun et al. (2003) "Discrete Shells" (bend angle); X3D/ISO `creaseAngle`.

**2. SMOOTHNESS (globally) — bending energy (thin-plate):**
`E_bend = ∫(z_xx² + 2·z_xy² + z_yy²) dA` — integral of squared curvature (minimised by thin-plate
splines). Example: **P1 = 37.9, CT = 8.8** (map: P1 concentrates all energy at edges, CT spreads it).
- **Kink↔smoothness relation:** for piecewise-linear P1 this energy is ALL at edges, `= Σ_edges θ_e²·||e||`
  (Grinspun). For TIN "smoothness" and "kink" are the same thing: energy = sum of kinks².
- For a C0 surface `E_bend ∝ 1/h` (diverges as mesh is refined — impulse at the kink), for C1 it
  converges: formal C0-vs-C1 test.
Sources: Surface fairing (Wikipedia, verified-search); Kobbelt (2000) "Geometric fairing of irregular
meshes", CAGD 18(4) (verified-search); Grinspun et al. (2003) "Discrete Shells", SCA (verified-search);
Wardetzky et al. (2007) "Discrete Quadratic Curvature Energies" (verified-search); thin-plate — Duchon
(1977). Formulas are standard (textbook), full texts not transcribed.

**NOT suitable (verified on example):**
- **Dirichlet / membrane `∫|∇z|²`** — measures stretching, not bending. P1 = 7.70 ≈ CT = 9.82 (even
  HIGHER for CT — slope has not disappeared). Does not distinguish facets from smooth; "less = smoother"
  would falsely claim P1 is smoother. DO NOT use.
- **Finite difference at fixed offset** (error 057) — for a curved patch confuses curvature with kink,
  biased toward flat P1.

**CANON:** kink → dihedral angle between normals (analytic gradient); smoothness → bending energy
`∫Hessian²` (scalar + concentration map). Replace the self-test 057 metric with these two.

---

## 10. Contouring (isobath extraction) from TIN

### 10.1. Definitions

- **Isobath/contour** — line of constant depth z=L; on TIN — intersection of the
  piecewise-linear surface with the horizontal plane z=L.
- **Per-face slicing** — the isobath segment inside a face as the intersection of
  its plane with z=L (line segment between two exit points on edges).
- **Exit point** — point on an edge where elevation linearly reaches L;
  `t = (L-z_a)/(z_b-z_a)`.
- **Vertex classification** — `sign(z_i - L)` → below / above / on.
- **Face-marching / contour tracing** — transition to the adjacent face via the twin
  half-edge of the crossed edge.
- **Saddle ambiguity** — problem of quad cells; on a triangle it does **not**
  arise (single linear interpolant).
- **Break-line / wall face** — constrained edge (quay wall); in plan it can have
  zero projected area (vertical), in which case the contour runs along the edge.
- **Seed set** — small set of starting edges (one per component;
  van Kreveld et al. 1997).
- **Classification degeneracy** — sign predicate degeneracy (vertex z == L),
  resolved by symbolic perturbation, **not epsilon**.

### 10.2. Formulas

**Exit point (linear interpolation):**

```
t = (L - z_a)/(z_b - z_a),  P = A + t·(B - A),  0 < t < 1
```

Denominator `z_b - z_a != 0` guaranteed by classification. **t is a constructed
coordinate** for rendering/geometry; in leadline the SIGN predicate (above/below) is
exact integer, and t as a new vertex is valid only strictly inside the face/on the
edge, without constructing edge-edge intersection points.

**Sign classification (exact predicate):** `sign_i = sign(z_i - L) ∈ {-1,0,+1}`
(integer; z_i quantised by COMF/SOMF, L on the same grid).

**Face configuration:** `crossEdge(e=(i,j)) ⇔ sign_i·sign_j < 0`. In a
non-degenerate face there are exactly 0 or 2 crossed edges.

**Plan-area (wall-face detector):** `2·Area_xy = orient2d(A,B,C)`;
`== 0 ⇒` zero projected area ⇒ face is degenerate in plan (vertical wall) →
do not slice by interpolation, contour is inherited along the edge.

### 10.3. Algorithm (TIN): per-face slicing + face-marching

**Per-face slicing of one face:**

1. Classify 3 vertices by exact integer comparison.
2. All same sign → isobath does not pass, exit.
3. Find 2 edges with crossEdge.
4. Exit points via t.
5. Return segment P1→P2 (with binding to entry/exit half-edge).
6. Orient consistently ("deeper to the right") by sign of orient2d/gradient.

**Face-marching tracing:**

1. Start from a crossed edge (seed set or scan), mark visited.
2. Segment in the current face; end at the exit edge.
3. Cross the exit edge via twin half-edge.
4. Exit edge becomes entry; next segment.
5. Until returning to start (closed) or twin is boundary/null (open at boundary).
6. Mark traversed edges (visited flag), trace each contour once.
7. If exit edge is a break-line/wall with zero plan-area: do not interpolate through
   the wall face, run contour along the wall edge, continue on the other side.

Configuration lookup tables are **not needed** (triangle yields a unique segment).
Adjacency — twin half-edge DCEL, not grid-index arithmetic. Deterministic half-edge
order → byte-identical polylines.

### 10.4. Algorithm (TIN): degeneracies via Simulation of Simplicity

**Level through a vertex (sign_i = 0):**

1. Detect z_i == L.
2. Do not construct a point or divide by zero: symbolic perturbation
   `L → L + ε·f(index)`, ordered by unique vertex index (lex-tiebreak).
3. Vertex is consistently treated as strictly above or below in ALL incident faces
   in the same way.
4. After perturbation again 0 or 2 crossed edges — normal tracing.
5. Do **not** introduce epsilon into coordinates/elevations: the perturbation is
   symbolic (sign-selection rule), integer z values are unchanged.

**Wall face (orient2d == 0):**

1. On entry compute orient2d of projections; == 0 → face is degenerate in plan.
2. Do not slice (no 2D area, risk of division by zero in t).
3. Constrained edge with elevations z_top, z_bottom; if `z_bottom ≤ L ≤ z_top` —
   isobath runs along the wall.
4. Segment along the projection of the constrained edge (not across the face).
5. Continue face-marching on the "ground" side via twin; on the wall side
   contours at different levels share a single plan-trace.
6. Wall is a barrier: tracing does not cross the constrained edge straight through.

### 10.5. Public sources

- **van Kreveld, M., van Oostrum, R., Bajaj, C., Pascucci, V. & Schikore, D.
  (1997).** Contour Trees and Small Seed Sets for Isosurface Traversal. *Proc.
  13th ACM SoCG*, 212–220. DOI:10.1145/262839.269238. (verified)
- **Edelsbrunner, H. & Mücke, E.P. (1990).** Simulation of Simplicity… *ACM TOG*,
  9(1), 66–104. DOI:10.1145/77635.77639. (verified — symbolic perturbation, not
  epsilon-tuning.)
- **Lorensen, W.E. & Cline, H.E. (1987).** Marching Cubes… *ACM SIGGRAPH Computer
  Graphics*, 21(4), 163–169. DOI:10.1145/37402.37422. (verified — conceptual
  ancestor; on a 2-simplex lookup tables and saddle ambiguity are not needed.)
- **de Berg, M., Cheong, O., van Kreveld, M. & Overmars, M. (2008).**
  Computational Geometry: Algorithms and Applications, 3rd ed. Springer (DCEL —
  ch. 2). ISBN 978-3-540-77973-5; DOI:10.1007/978-3-540-77974-2. (verified)
- **van Kreveld, M. (1997).** Algorithms for Triangulated Terrains. *SOFSEM '97*,
  LNCS 1338, Springer, 19–36. DOI:10.1007/3-540-63774-5_95. (verified —
  **sole author van Kreveld**, not "de Berg & van Kreveld".)
- **Peucker, T.K., Fowler, R.J., Little, J.J. & Mark, D.M. (1978).** The
  Triangulated Irregular Network. *Proc. DTM Symposium*, American Society of
  Photogrammetry, St. Louis, Missouri, 9–11 May 1978, ~516–540. (verified by
  content — contouring as intersection of surface with a sequence of horizontal
  planes + per-face tracking. **Venue corrected**: this is DTM Symposium / ASP,
  St. Louis, not "Auto-Carto IV"; the cartogis.org archival PDF numbers it differently.)

> **Stop-flag (clean-room):** **Heller, M. (1990)**, "Triangulation Algorithms
> for Adaptive Terrain Modeling", *Proc. 4th Int. Symp. Spatial Data Handling*,
> 163–174 — during verification the content (per-face contour extraction) was **not
> confirmed** from the primary source. The same claim is confirmed by verified sources
> (van Kreveld 1997 SOFSEM; Peucker 1978) — rely on them; Heller should either be
> checked against the text or removed.

### 10.6. Clean-room note

All methods are standard, published long ago (Peucker 1978, Lorensen–Cline 1987,
Edelsbrunner–Mücke 1990, van Kreveld 1997, de Berg textbook). Per-face slicing +
linear exit-point interpolation + tracing over adjacent faces is a well-known
technique with no signs of patent monopoly (basic marching cubes/squares — academic
prior art since the 1980s; GE's Marching Cubes patent has expired). Use symbolic
perturbation strictly per Edelsbrunner–Mücke, **not as epsilon-tuning** (prohibited
in `CLAUDE.md`). Patents found in search (US 7,216,003; 7,623,702; 11,675,939
about contour/watershed) — **do not read or use** — the basic algorithm is fully
covered by academic sources. Orientation rules, tie-break tables, seed-selection
format — strictly from the citations above.

### 10.7. Pitfalls

- Division by zero in t when z_a==z_b: possible ONLY from a wrongly marked crossed
  edge; correct classification (strictly different sign) excludes this. **Do not fix
  with epsilon.**
- Level through a vertex (sign=0): without SoS the contour splits/tears at the join.
  Single symbolic rule by vertex index, consistent across all incident faces.
- Wall face (orient2d==0): do not slice as normal (degenerate t); contour along edge.
- Saddle ambiguity: does NOT exist for triangles; quad cells/raster would reintroduce
  the diagonal-choice problem (+ violates the raster ban).
- Traversal orientation: fix it (deeper to left/right) — determinism and consistency
  with geomorph gradient; rule from the citation.
- Double traversal: visited flag on half-edge.
- t as constructed: fine for rendering, but do NOT turn the exit point into a new TIN
  vertex if that creates a constructed edge-edge intersection point (v1: only inside
  face / onto edge).
- Do not confuse sign predicate (exact integer) with point geometry (constructed):
  "passes through / which edges" — exact; only the exit coordinate — by interpolation.
- Open contours at boundary: twin may be boundary/null — terminate correctly, do not
  crash on null.
- Level coincides with an entire face (∇z=0, horizontal at L): degeneracy "whole face
  at level" — resolve with the same SoS.

---

## 11. Data

> Supplements `docs/DATA_SOURCES.md`. **CONSTITUTIONAL (BRIEF §, CLAUDE.md §2):**
> chart input — ONLY S-57 (DEPARE/DEPCNT/SOUNDG/coastline). Raster bathymetry
> (EMODnet/GEBCO/BlueTopo/BAG) — ONLY held-out ground truth for validation, NEVER
> as input. AIS — only Stage 5 (routing). For the main figure use ONE region
> (incompatible geographies must not be mixed).

### 11.1. Bathymetry (ground truth for validation) + chart input

| Dataset | Role | Resolution / format | Licence | URL |
|---------|------|---------------------|---------|-----|
| **NOAA ENC (S-57)** | **chart input** (DEPARE/DEPCNT/SOUNDG/coastline/wall) | .000; coordinates quantised by COMF/SOMF | US public domain | charts.noaa.gov/ENCs/ENCs.shtml; GDAL OGR S-57 driver |
| **EMODnet Bathymetry DTM 2024** | held-out truth (Europe, fjords) | **~1/16 arcmin (~115 m)**; ESRI ASCII/XYZ/NetCDF-CF/GeoTIFF; WCS `emodnet__mean` | **license per-dataset (often CC BY 4.0) — check metadata** | emodnet.ec.europa.eu/en/bathymetry; ows.emodnet-bathymetry.eu/wcs |
| **EMODnet HR-DTM** | held-out truth (high-res composite) | 1/32…1/512 arcmin (per provider data policy) | per-provider — check geonetwork record | emodnet-bathymetry.eu/data-products |
| **GEBCO_2024** | global fallback truth | 15 arcsec; NetCDF4-CF/GeoTIFF/ESRI ASCII | public domain | gebco.net; DOI:10.5285/1c44ce99-0a0d-5f4f-e063-7086abc0ea0f |
| **NOAA BlueTopo (NBS)** | held-out truth US + **vertical uncertainty → confidence** | multi-layer float GeoTIFF + RAT (elevation+uncertainty+quality+source) | US public domain | nauticalcharts.noaa.gov/data/bluetopo.html; AWS registry.opendata.aws/noaa-bathymetry |
| **NOAA NCEI Multibeam / BAG / DEM** | held-out truth US (survey sources) | MBBDB / BAG / GeoTIFF DEM | US public domain | ncei.noaa.gov/maps/bathymetry; AWS S3 mirror |

> **DATA_SOURCES.md note (important):** EMODnet is **not** public domain. Attribution
> is per-dataset; many products carry CC BY 4.0 with the string: "This data product was
> created by EMODnet … owned by the EU and licensed under CC BY 4.0". Replace
> "free, attribution required" with an exact per-dataset metadata check.
> EMODnet Quality Index / source reference — useful input for **confidence**, not
> for depth. BlueTopo per-node vertical uncertainty (RAT) — a natural public source
> for the confidence field.

### 11.2. AIS (routing, Stage 5)

| Source | Format / schema | Licence | URL |
|--------|-----------------|---------|-----|
| **Marine Cadastre / NOAA OCM** | daily `AIS_YYYY_MM_DD.zip` (CSV: MMSI, BaseDateTime, LAT, LON, SOG, COG, Heading, VesselName, IMO, CallSign, VesselType, Status, Length, Width, Draft, Cargo, TransceiverClass); from 2024 — GeoParquet | **US Gov open data, no restrictions** (the "CC0" label — confirm per terms, see below) | coast.noaa.gov/htdata/CMSP/AISDataHandler/2024/index.html; marinecadastre.gov/ais |
| **Danish DMA** | CSV, historical (PSI act no. 596) | free under PSI act | dma.dk/safety-at-sea/navigational-information/download-data; web.ais.dk/aisdata |
| **Kystverket / BarentsWatch (Norway)** | API/streams; excludes vessels <15 m fishing and <45 m recreational | NLOD | kystverket.no/.../access-to-ais-data; developer.barentswatch.no/docs/category/ais |

> **Note:** the exact "CC0" label for Marine Cadastre AIS was **not** confirmed
> verbatim during verification (sources say "open / no restrictions / NOAA open
> data"). Use "US Gov open data, no restrictions" or cite the current terms text;
> do not assert "CC0" without verification.

### 11.3. Regions for the main figure (narrow fairway DEPARE 10–20 + strong relief)

1. **Columbia River entrance (OR/WA, USA)** — dredged bar-channel (~2640 ft),
   sharp channel/bank/ebb-delta contrast. **Unified US public-domain stack:**
   NCEI BAG/MBES + NOAA ENC (US5/US4) + Marine Cadastre AIS. **Recommended as
   primary** (one region, one geography).
2. **Drøbak Sound / inner Oslofjord (Norway)** — narrows ~500–700 m,
   natural-engineered sill (Drøbak Sill ~19.5 m). EMODnet HR-DTM + Norwegian AIS
   (BarentsWatch/NLOD). European fallback (mixed licences CC BY 4.0 + NLOD).

### 11.4. Public sources (data)

- **IHO — S-57** Ed. 3.1 (Main + Appendix A Object Catalogue).
  iho.int/uploads/user/pubs/standards/s-57/31Main.pdf; …/31ApAch1.pdf. (verified —
  DEPARE/DEPCNT/SOUNDG/coastline; COMF/SOMF.)
- **GEBCO Compilation Group (2024).** GEBCO_2024 Grid.
  DOI:10.5285/1c44ce99-0a0d-5f4f-e063-7086abc0ea0f. (verified)
- **NOAA Office of Coast Survey — BlueTopo / NBS; NCEI Viewer; AWS NOAA
  Bathymetry.** (verified — GeoTIFF+RAT with per-cell vertical uncertainty; BAG/MBES —
  upstream sources, not BlueTopo deliverables.)
- **Marine Cadastre (BOEM/NOAA/USCG) — AIS Vessel Traffic.** (verified — CSV +
  GeoParquet; confirm licence label.)
- **Danish Maritime Authority — AIS (PSI act).** (verified — format/PSI confirmed;
  "~3 TB" not independently verified.)
- **Kystverket / BarentsWatch — Access to AIS data (NLOD).** (verified)
- **EMODnet Bathymetry — DTM 2024 release; Terms of Use.** (see 11.1; **as stated
  in the original source — rejected**: resolution ~1/16 arcmin, not "1/32..1/512";
  licence is per-dataset, not a blanket CC BY 4.0. After correction — valid source.)

### 11.5. Clean-room note (data)

Data: EMODnet per-dataset (often CC BY 4.0), GEBCO/NOAA/Marine Cadastre public
domain, DMA PSI, BarentsWatch NLOD — all permissive, compatible with the portfolio
goal when correctly attributed (for CC BY 4.0 and NLOD attribution is **required** —
record in `THIRD_PARTY.md`). Reproducibility: prefer direct deterministic URLs
(NOAA bulk by date, AWS S3 for NOAA bathymetry, OGC WCS for EMODnet) + sha256 in
manifest; do not hard-code interactive download apps in scripts.
If download domains are blocked — generate an analytic seabed
(channel + bank + slope + quay wall) for offline tests (known ground truth for
unit checks of slope/aspect/thalwegs/confidence).

### 11.6. Pitfalls (data)

- EMODnet is **not** public domain (CC BY 4.0 per-dataset): the requirement is
  understated in current DATA_SOURCES.md → fix it.
- EMODnet HR-DTM — different licence per-provider; check metadata for each tile.
- Raster bathymetry — **only** held-out truth, **never** input. Input is S-57.
- Exact predicates — for sign decisions (CDT, flow edge side), not for geomorphometry
  (which is double).
- AIS tracks are noisy (duplicate MMSI, jumps, stops SOG≈0, MMSI changes) →
  filter BEFORE overlay (preprocessing, not geometry core).
- Incompatible geographies (EMODnet Europe + Marine Cadastre USA) — one region per
  figure.
- Reproducibility: direct URLs + sha256, not interactive applets.

---

## 12. Summary table: method → public source → leadline stage

| Method | Main public source | Stage |
|--------|--------------------|-------|
| Per-face slope/aspect (cross-product normal) | OneStopGIS; de Smith et al.; ITC (uncertain) | 4 |
| Vertex normal (area/angle/Max-1999) | Max 1999; Thürmer–Wüthrich 1998; Jin et al. 2005 | 4 |
| Raster slope (validation) | Horn 1981; Zevenbergen–Thorne 1987 | validation |
| Profile/plan/tangential curvature | Peckham 2011; Evans 1980; Krcho 1991 / Mitášová–Hofierka 1993 (tangential) | 4 |
| Discrete operators (cot-Laplacian, Gaussian) | Meyer et al. 2003; Pinkall–Polthier 1993 | 4 |
| Principal curvatures + directions | Rusinkiewicz 2004 | 4 |
| Ridge/valley (extremality) | Ohtake–Belyaev–Seidel 2004; Peucker–Douglas 1975 | 4 |
| Per-face gradient (DDG) | Botsch et al. 2010; de Goes et al. 2013/2016 | 4 |
| D8 / D-infinity | O'Callaghan–Mark 1984; Tarboton 1997 | 4 |
| MFD | Quinn 1991; Freeman 1991; Holmgren 1994 | 4 |
| Surface steepest-descent on TIN | Jones–Wright–Maidment 1990; Driemel et al. 2012; Yu–van Kreveld–Snoeyink 1996 | 4 / 5 |
| Accumulation master recursion (TIN) | Tarboton & Baker 2008; Mark 1988 | 4 |
| Facet-Flow Network (SCA on TIN) | Rheinwalt et al. 2019 | 4 |
| SCA = A/b | Moore, Grayson & Ladson 1991 | 4 |
| Channel-initiation (A/b)·S² | Montgomery–Dietrich 1988, 1992 | 4 |
| Constant-stream-drop threshold | Tarboton, Bras & Rodriguez-Iturbe 1991 | 4 |
| Thalwegs/ridges / surface networks | Cayley 1859; Maxwell 1870; Pfaltz 1976; Werner 1988; Moretti–Orlandini 2023 | 4 |
| Smooth tracing (D8-LTD) | Orlandini et al. 2003; Orlandini–Moretti 2014 | 4 |
| Drainage enforcement (descending chain, tolerance) | Hutchinson 1989; Hutchinson, Xu & Stein 2011; ESRI Topo to Raster | 4 |
| Carving / breaching | Soille et al. 2003; Lindsay 2016; Barnes et al. 2014 | 4 |
| Flat handling | Garbrecht–Martz 1997; Zhang et al. 2018 | 4 |
| TIN drainage-constrained routing | Zhang et al. 2018 | 4 |
| Geometric anisotropy | Isaaks–Srivastava 1989; Goovaerts 1997 | 3 / 4 |
| Steering / gradient-guided kernel | Takeda et al. 2007; Takeda 2010 | 3 / 4 |
| LVA kriging (non-Euclidean) | Boisvert–Deutsch 2011; Boisvert, Manchuk & Deutsch 2009 | 3 / 4 |
| P1 constant gradient | Nentchev §4.1.3; Guermond (uncertain) | 3 / 4 |
| Kriging variance (confidence) | Cressie 1993; Goovaerts 1997; Coastal Wiki | 3 / 4 |
| Interpolation variance (data-dependent) | Yamamoto 2000 | 3 / 4 |
| Cross-validation error-distance (TIN confidence) | Etherington 2020 | 3 / 4 |
| Bathymetry uncertainty drivers | Amante & Eakins 2016 | 3 / 4 |
| Per-cell uncertainty (domain language) | Calder & Mayer 2003 (CUBE) | 3 / 4 |
| Linear barycentric (Stage-3 reference) | Möbius (fundamental); Farin 2002 | 3 |
| Clough-Tocher C1 | Clough–Tocher 1965; Farin 2002 | 3 / 4 |
| Natural neighbor (Sibson) | Sibson 1980, 1981; Farin 1990 (C1) | 3 (with caveats) |
| Per-face slicing + face-marching contouring | Peucker et al. 1978; van Kreveld 1997; de Berg et al. 2008 | 3 |
| Marching cubes (ancestor) | Lorensen–Cline 1987 | 3 |
| Simulation of Simplicity (degeneracies) | Edelsbrunner–Mücke 1990 | 3 (contouring) |
| Exact predicates orient2d/inCircle | Shewchuk 1997 | all (topology) |
| Chart input (S-57) | IHO S-57 Ed. 3.1 | ingest |
| Held-out bathymetry | GEBCO 2024; EMODnet; NOAA BlueTopo/NCEI | validation |
| AIS (routing) | Marine Cadastre; DMA; Kystverket/BarentsWatch | 5 |
| Flat-triangle correction | Ware 1998; Edelsbrunner–Mücke 1990 | 3 / 4 |
| Closed contour → bank/pit (geomorphometric extremum) | Wood 1996; USGS topo symbols | 4 |
| Coons patch (transfinite interpolant) | Coons 1967; Farin 2002; PLOS One 2020 (triangular) | 4 (hypothesis) |
| Contour smoothing (post-v1) | axial splines IJGIS 2023 | §8.3 / post-v1 |
| TPI/BPI slope-position classes | Weiss 2001; Lundblad 2006; Walbridge 2018; Kattilakoski 2024 | validation |
| Geomorphons | Jasiewicz & Stepinski 2013; PLOS ONE 2020 | rejected as class detector (§15.2) |
| Shoal bias (sounding selection) | IHO S-4; Kastrisios 2023; Peters et al. 2013 | validation |

---

## 13. Open questions / stop-flags (clean-room) — summary

Places where a source was rejected, not confirmed verbatim, or where a specific sub-step lacks
a public citation. Before implementing the corresponding step — find a source or
agree with the author; **do not invent**:

1. **FFN multi-edge SCA split (section 5):** exact split weights among multiple
   downslope edges are behind a paywall; either obtain the full Rheinwalt 2019 or
   design from first principles and cite the construction.
2. **Tangential curvature (section 3/6):** do not attribute to ZT 1987; source is
   Krcho 1991 / Mitášová–Hofierka 1993.
3. **C1 natural-neighbor (section 9):** entry «Bobach, Farin, Hansford, Umlauf»
   rejected; use Sibson 1981 (C1 interpolant), Farin 1990 (BB-cubic),
   Hiyoshi–Sugihara 2004 (C2).
4. **Per-face gradient DDG (section 3):** «Crane et al. 2016» rejected; use
   de Goes et al. 2013/2016, Crane 2019.
5. **Heller 1990 (section 10):** content not confirmed from the primary source;
   rely on van Kreveld 1997 / Peucker 1978.
6. **Moretti–Orlandini 2023 (section 6):** terms «LANDMARK», «average rejunction
   length» and the exact thalweg definition not confirmed verbatim (paywall);
   verify against the open-access PDF.
7. **Hormann 1969 (section 6):** German original without accessible text (uncertain).
8. **Blending function `a(c)` iso↔aniso (section 7):** specific form has no
   source → calibrate/cite.
9. **Confidence heuristic `C(v)` (section 8):** exp-decay composition d/ρ/κ —
   engineering heuristic, not a published method; calibrate against held-out DTM.
10. **EMODnet license/resolution (section 11):** per-dataset, ~1/16 arcmin —
    check metadata; update DATA_SOURCES.md.
11. **Marine Cadastre AIS «CC0» (section 11):** label not confirmed verbatim;
    use «US Gov open data».
12. **Steering kernel patents (section 7):** do not copy production code from
    Milanfar/Takeda; implement from IEEE TIP 2007; commercial use — consult a lawyer.
13. **CGAL / TauDEM / RichDEM / SAGA code:** GPL — **do not open or copy**;
    published formulas only.
14. **Constructing exit / intersection points (sections 4, 9, 10):** constructing
    new points on edges/intersections is out of scope for v1 (BRIEF §8) — STOP and
    agree.
15. **Contour-artefacts via constrained edges (section 14.1):** adjacent work in
    *Computers & Geosciences* (2009) — author/DOI not confirmed verbatim; verify
    before relying on it. Primary flat-triangle method is Ware 1998 (verified).
16. **Triangular Coons (section 14.3):** Side-Vertex/Side-Side operators from PLOS One
    2020 — verify the formula against the text before implementing. «Where the patch is safe»
    criterion (face quality) is own public heuristic (min-angle / aspect ratio); without a source
    do not present it as a published method; calibrate against held-out DTM.
17. **Contour smoothing (section 14.4):** post-v1 (BRIEF §8.3 «hydrographer's
    look») — do NOT start in v1; source recorded here for future reference.

**Resolved 2026-06-27** (see `DECISIONS.md` 2026-06-27 + `backlog/citation_decisions.md`):
task-level `needs-citation` stop-points lifted for 034 (PIANC Report 121), 035 (He et al.
2024 + Mannarini VISIR-I 2016; TIN cost-surface is own advisory construct), 054 (Hugentobler
2004 / Petrie & Kennie 1987 breakline-discontinuity), 055 (Botsch & Kobbelt 2004 crease;
Farin 2002 / Du & Schmitt 1990 C1 stitching), 092 (Christiansen & Sederberg 1978 + Fuchs et
al. 1977 correspondence; Dakowicz & Gold 2003 slope-skeleton; Gale–Shapley 1962 stable
matching). **032** stays a documented frontier heuristic (no discriminator source; S-4/S-57/
Guilbert 2016/Skopeliti 2021 as background). **036** thresholds are a product DECISION, not a
citable method.

---

## 14. Cartographic post-operations on TIN and contours (flat-triangle, closed contour, smoothing, Coons)

A group of long-published cartographic / geomorphometric techniques. Each is a
publicly documented problem + public method + citation. Where a method has no
verified public source for a specific sub-step (threshold, quality criterion) —
it is marked with a stop-flag (§13) and calibrated as an engineering heuristic, not taken
as ready-made.

### 14.1. Flat-triangle correction

**Problem.** A triangle with all three vertices at the same elevation (one contour / equal z) is
«flat». No cross-section can be drawn through it (no intersection of the face plane with
a horizontal — a degeneracy, the same class as a wall-face with zero plan area, §10.4).
Produces false «terraces»/plateaux on the surface and dead-end flow paths.

**Method (Ware 1998).** Detect flat faces; eliminate by **edge-swap** of the shared
diagonal of a face pair so that the result introduces a vertex at a different elevation. Where swap does not
help (a closed flat «pocket») — candidate for vertex insertion (§9 / task 040).

**TIN implementation in leadline.** Machinery already exists: exact `inCircle` (Delaunay-swap) +
degenerate-face branch (§10.4). `flat` = three integer z values are equal (exact comparison, not
epsilon). Swap is legal only if NOT on a constrained edge, NOT through a wall (DCEL adjacency
barrier); originals immutable; bracket holds.

**Sources.**
- Ware, J.M. (1998). A procedure for automatically correcting invalid flat triangles
  occurring in triangulated contour data. *Computers & Geosciences* 24(2):141–150.
  DOI:10.1016/S0098-3004(97)00088-5. (verified — title/journal/volume/pages)
- (adjacent) Eliminating contour line artefacts by using constrained edges.
  *Computers & Geosciences* (2009). https://www.sciencedirect.com/science/article/abs/pii/S0098300409001587
  (**author/DOI — verify**, stop-flag §13.15)
- §10.4 (Edelsbrunner–Mücke 1990, Simulation of Simplicity) — degeneracy discipline.

**Clean-room / pitfalls.** Method is public, with DOI (Ware 1998). z-equality threshold —
integer (z on grid), not epsilon. Swap does not break a wall or constrained edge. TIN-only:
everything via DCEL/half-edge.

### 14.2. Bank/pit detection via closed contour (geomorphometric extremum)

**Fact (cartography/geomorphometry).** A closed contour (or one enclosing a point) marks
a local extremum: without hachures — rise (bank/summit); with inward hachures —
depression (pit). Point terrain features (peak/pit/pass/channel/ridge/planar)
are classified by local surface form (Wood 1996) — a signal **independent** of
signed curvature.

**TIN implementation.** Two mutually confirming signals: (1) signed `planCurvatureAt`
(kc>0 bank / kc<0 pit, §3) — already present; (2) isobath topology: closed loop + sign
of enclosed soundings relative to the ring level. Agreement → accept; disagreement → leave
unchanged. Rise/depression amplitude — **from soundings inside the loop only** (measurement);
no soundings → geometric fallback with low confidence or naive. Bracket-clamp,
originals-exact.

**Sources.**
- Wood, J. (1996). The Geomorphological Characterisation of Digital Elevation Models. PhD
  thesis, Univ. of Leicester. (verified — peak/pit/pass/channel/ridge/planar classification
  by local quadric; open access)
- USGS Topographic Map Symbols — closed-contour rule and depression hachures.
  (verified — standard cartography)
- §3 (signed curvature, Peckham 2011) — second independent signal.

**Clean-room / pitfalls.** Extremum detection is public (Wood 1996 + closed-contour /
depression hachures rule). Narrow triangles at a bank foot are handled by 14.1
(flat/swap). Amplitude — measured from soundings, not invented; no soundings → low
confidence / naive.

### 14.3. Coons patch as face interpolant (hypothesis vs P1)

**Method.** Bilinearly-blended / transfinite Coons patch: surface over four boundary
curves via Boolean sum (Coons 1967; Farin 2002, §9.5). **Interpolating** at the boundary
(does not blur it) — unlike approximating kernel-mean/MLS, which naive beat
(DECISIONS 2026-06-20).

**Status — OPEN HYPOTHESIS, not a given.** P1 on Delaunay-TIN is near-optimal. Coons is
a different class (transfinite, interpolating), so it deserves **a separate controlled
test** against P1, but without promises. Either outcome is a result.

**Triangle vs quad (the snag).** Classical Coons requires a 4-sided patch; we have
triangulation. Two paths: (a) triangular Coons (Side-Vertex/Side-Side operators, PLOS One
2020); (b) assemble a quad from a pair of adjacent faces. Adjacent patches must agree on
the shared seam (C0/C1), otherwise a crease is visible — see §3 (continuity) and task 055.

**Sources.**
- Coons, S.A. (1967). Surfaces for Computer-Aided Design of Space Forms. MIT Project MAC,
  MAC-TR-41. (verified — primary source)
- Farin, G. (2002). Curves and Surfaces for CAGD, 5th ed. Morgan Kaufmann. (verified — already
  in §9; bilinearly-blended Coons)
- C1 triangular Coons surface construction … Side-Side/Side-Vertex operators. *PLOS One*
  (2020). DOI:10.1371/journal.pone.0231617. (verified — CC-BY, open access; triangular variant)

**Clean-room / pitfalls.** Coons is public-domain CAGD classic, patent-clean;
implement from the formula. «Where the patch is safe» criterion — own public heuristic (min-angle /
aspect ratio); without a source do not present as a published method (stop-flag §13.16). Bracket,
originals-exact; on linear data Coons == P1.

### 14.4. Contour smoothing / «no sharp corners» — DEFERRED (BRIEF §8.3)

**Fact.** Natural terrain does not produce sharp corners; angularity in isobaths is an artefact
of discretisation/linear interpolation. Cured by spline smoothing/contour generalisation
(B-splines for isobaths — classic technique).

**Status — POST-v1.** «Hydrographer's look», explicitly out of v1 scope (BRIEF §8.3, CLAUDE.md).
Source recorded here so the method is already available when v1 is exceeded; task 044 is
**parked**.

**Sources.**
- Simplification of contour lines, based on axial splines, with high-quality results.
  *Int. J. Geographical Information Science* (2023). DOI:10.1080/13658816.2023.2193969. (verified)
- (classic) B-spline modelling of isobaths / cartographic generalisation;
  locally-adjusted curve approximation (JOSIS) — overview.

**Clean-room / pitfalls.** Smooth **only the output** synthetic isobaths;
source vertices immutable; bracket holds (a smoothed 12-m line does not leave [10,15]).
Excessive smoothing destroys narrow channels/ridges — balance required, hence cosmetic and post-v1.

---

## 15. Morphometric region classification: TPI/BPI, geomorphons, shoal bias

Literature checked 2026-12-18 for the chart-region classification question
([RESEARCH_LOOP.md](RESEARCH_LOOP.md), [GEOMORPH_PRINCIPLES.md](GEOMORPH_PRINCIPLES.md)). Methods
below operate on gridded or TIN-derived depth, with z positive down here (published tables are
elevation-positive; flip signs). Status tags are as recorded in the source survey.

### 15.1 TPI / BPI and slope-position classes

- TPI = focal z minus mean z over an annulus (inner r, outer R); positive = deeper than surroundings
  in depth-positive convention (Weiss 2001; Lundblad et al. 2006).
- Weiss 6-class slope-position: thresholds in units of local SD of TPI (deep/valley < -1 SD, lower
  slope -1..-0.5, flat +-0.5 split by slope 5 deg, upper slope +0.5..+1, ridge/crest > +1).
- Weiss 10-class two-scale table: depression vs channel is separated by comparing small-neighbourhood
  and large-neighbourhood TPI (incised canyon = low SN and low LN; shallow valley on slope = low SN,
  mid LN; upland drainage = low SN, high LN).
- DEV normalisation (local neighbourhood SD, De Reu 2013) suits spatially varying relief better than
  global SD. Kattilakoski 2024: outer radius dominates; radius x cell = target morphology scale;
  annulus vs circle matters little (broad ir=10/or=100 cells, fine ir=10/or=25).
- Minimum attribute set from Lecours 2016/2017: relative deviation from mean (BPI-like), SD/rugosity,
  local mean, slope; rugosity = surface/planar area ratio is free on a TIN.
- Sources: Weiss TPI poster <https://www.jennessent.com/downloads/TPI-poster-TNC_18x22.pdf>; Weiss
  class tables <https://www.jennessent.com/topographic-analysis/landform-classification.html>;
  Kattilakoski 2024 <https://doi.org/10.1016/j.acags.2024.100168>; Benthic Terrain Modeler
  (Walbridge 2018) <https://www.mdpi.com/2076-3263/8/3/94>; Lundblad 2006
  <http://www.botany.hawaii.edu/basch/uhnpscesu/pdfs/sam/Lundblad2006AS.pdf>; NOAA BTM tutorial
  <https://coast.noaa.gov/data/digitalcoast/pdf/btm-tutorial.pdf>; NZ BPI application
  <https://www.doc.govt.nz/globalassets/documents/science-and-technical/drds367entire.pdf>;
  Lecours 2016 <https://hess.copernicus.org/articles/20/3207/2016/>; Lecours 2017
  <https://doi.org/10.1371/journal.pone.0167128>; R landform package
  <https://gianmarcoalberti.github.io/landform/>.

### 15.2 Geomorphons

Jasiewicz & Stepinski 2013: per cell, 8 compass rays to radius L, record zenith and nadir angle,
ternary digit from (Z - N) against a flatness threshold; 10 forms (flat, peak, ridge, shoulder,
spur, slope, hollow, footslope, valley, pit). Parameters: search radius L, skip distance, flatness
angle (0.1-1 deg in bathymetry examples). Implementable on a TIN by walking edges along the 8
directions. A PLOS ONE application on 75 m EBK-interpolated sparse soundings reports Spearman
rho = 0.99 against independent depths.

- Sources: Jasiewicz & Stepinski 2013 <https://doi.org/10.1016/j.geomorph.2012.11.005>; GRASS
  `r.geomorphon` <https://grass.osgeo.org/grass-stable/manuals/r.geomorphon.html>; GEUS Bulletin
  marine application <https://geusbulletin.org/index.php/geusb/article/view/8337>; PLOS ONE sparse
  soundings <https://journals.plos.org/plosone/article?id=10.1371/journal.pone.0216792>; R
  `rgeomorphon` <https://github.com/brownag/rgeomorphon>.

**Measured negative result (2026-12-18, chart-region probe).** Geomorphon forms were implemented
and calibrated (sanity: peak form 2, inverted form 10, mirror symmetry across all forms). As direct
class masks they fail against the existing detectors at every L tested: on chart GR5QQK the
geomorphon valley-form mask and the channel mask share **0 cells**. Mechanism: geomorphon "valley"
means locally incised relative to its horizon, disjoint from a chart corridor that is an absolute-depth
depression bounded by contours. Bank forms (peak/ridge/spur/shoulder) cover non-shoal shelf.
One positive signal: DEPARE attribution intersected with convex geomorphon forms passed the bank
closure battery on 4/5 high-relief real charts; it fails on a flat shoal (flat chirp on US5BALAD).
Geomorphons are a terrain descriptor, not a class detector.

### 15.3 Shoal bias and chart-noise ceiling

Charted soundings are an upper envelope of true depth: charted depths may never appear deeper than
measured, so deeps, channel thalwegs and depressions can be missing while shoals are over-represented
(Kastrisios 2023; Peters, Ledoux & Billen 2014; IHO S-4). Absence of a depression on a chart does not
falsify it; validation must treat negative relief as a lower bound.

TIN noise floor measured in the probe: in-channel shoals and slope pits that differ by ~1-2 m from
surroundings sit at the reconstruction noise of the chart TIN at usable scales; no tested detector
(TPI/BPI, top-hat, hysteresis, geomorphons) separates them reliably. This is a ceiling of the input,
recorded with its measurements rather than patched by thresholds.

- Sources: Kastrisios 2023 <https://www.tandfonline.com/doi/full/10.1080/10095020.2023.2266222>;
  Peters, Ledoux & Billen <https://www.gdmc.nl/publications/2013/Safe_depth-contours_hydrographic_charts.pdf>;
  IHR compilation <https://ihr.iho.int/articles/the-bathymetric-compilation-a-true-challenge-in-the-nautical-chart-generation-process/>;
  Geo-Seas BPI-to-IHO correspondence
  <https://www.geo-seas.eu/documents/geoseas/html_page/d10-5B_gs_wp10_seabed-habitat-mapping_part-terrain_final.pdf>.

### 15.4 Shape criteria and ground-truth catalogs (not adopted yet)

- Elongation of connected negative-BPI components separates channel/trough from basin/pit (Cookbook
  sea channel L:W > 3:1); cross-profile vs along-profile gradient ratio; side slope >= 4 % -> trough,
  gentler -> valley (Geo-Seas).
- Public catalogs: GEBCO Gazetteer of Undersea Feature Names (~4000 named features; FeatureServer
  REST verified live 2026-12-18: 2646 point features, fields NAME/TYPE/FEATURE_ID,
  <https://services2.arcgis.com/C8EMgrsFcRFL6LrL/arcgis/rest/services/Undersea_Features/FeatureServer>);
  GSFM (Harris 2014, 131k polygons, 29 categories, <https://catalogue.odis.org/view/915>);
  EMODnet <https://emodnet.ec.europa.eu>; Harris 2014
  <https://doi.org/10.1016/j.margeo.2014.01.011>; Dove 2020
  <https://doi.org/10.5281/zenodo.4071939>; MAREANO
  <https://static.ngu.no/Mareano/Landforms.html>; AusSeabed
  <https://doi.org/10.3389/fmars.2023.1302108>; GMRT <https://gmrt.org>. Use only when a chart has
  georeferencing; the probe charts lack lat/lon, so this direction is deferred.
