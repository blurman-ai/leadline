#pragma once

#include <array>
#include <vector>

#include "debug/probe.h"
#include "evidence_class.h"
#include "stage4_mesh.h"
#include "truth_field.h"

namespace leadline
{

struct ChartForms;
struct SurfaceBuild;

// Display mesh vertex (world coordinates). z_naive and z_geomorph COINCIDE at original nodes
// (CONSISTENCY) and diverge in face interiors — so mesh is refined, else toggle "dead".
// zThal — SEPARATE "thalweg" layer: naive + deflection to deep-anchor (naive untouched, feature = own layer).
struct ViewerVertex
{
  double x;
  double y;
  double zNaive;
  double zGeo;
  double zThal;
  double conf; // of zNaive, with its evidence class (#257)
  EvidenceClass evidence;
};

// Base CDT edge for skeleton overlay: indices in tinNodes, type 0=normal/1=constrained/2=wall.
struct ViewerEdge
{
  int a;
  int b;
  int type;
};

// Source isobath segment (world coordinates) with level — for sparse layer.
struct ViewerSeg
{
  double ax;
  double ay;
  double bx;
  double by;
  double level;
  bool restored = false;
};

struct ViewerSounding
{
  double x;
  double y;
  double depth;
  bool support = false; // true = neatline support of triangulation (separate layer), not cartographic mark (095)
};

using ViewerPt = std::array<double, 2>;

// Display-ready viewer data (passive data carrier, all in world coordinates). Rendering only:
// serialized to VTK (050) and JSON (051), does not reconstruct geometry.
struct ViewerData
{
  std::vector<ViewerVertex> surface;    // refined mesh vertices
  std::vector<std::array<int, 3>> tris; // triangles (indices into surface)
  std::vector<double> triSlopeDeg;      // slope of base face (degrees), parallel to tris
  std::vector<double> triAspectDeg;     // compass aspect of base face [0,360); -1=flat
  std::vector<double> triConfidence;    // of zNaive at the centroid (#257), parallel to tris
  std::vector<double> triEvidence;      // EvidenceClass as its integer, parallel to tris
  std::vector<ViewerPt> tinNodes;       // base CDT nodes (world)
  std::vector<double> tinNodeZ;         // CDT node depth (= z_naive == z_geomorph there)
  // Vertex provenance (#115/#148): nodes [0, originalNodeCount) are source chart vertices, the tail
  // is Inserted Steiner nodes. -1 = untracked (legacy paths): every node treated as chart data, so
  // emitExtremaSoundings scans all — byte-identical to the pre-provenance behaviour.
  int originalNodeCount = -1;
  std::vector<ViewerEdge> edges;            // base CDT edges with type
  std::vector<ViewerSeg> contours;          // source isobaths
  std::vector<ViewerSounding> soundings;    // source soundings
  std::vector<std::vector<ViewerPt>> walls; // walls as polylines
  GridSpec truthSpec;                       // downsampled truth grid
  std::vector<double> truthZ;               // row-major (j outer, i inner)
  std::array<double, 6> bbox;               // xmin,xmax,ymin,ymax,zmin,zmax
};

// Display data build options (rare — in struct, not positional args):
struct ViewerOptions
{
  int refine = 4;                      // k×k subdivision of each face (k>=1)
  int truthStride = 2;                 // thinning of truth grid (>=1)
  std::string surfaceName = "surface"; // label for surface layer
  bool fullScene = true;               // (deprecated) does not affect content — base always naive+contours+dem
  bool extremaSoundings = true;        // emit map/soundings-pits/-banks from this mesh's nodes; off
                                       // when a strip-aware scene re-emits them provenance-guarded
};

// Collect display data from Stage4Mesh. Deterministic. probe (085): pipeline draws THROUGH probe the ENTIRE scene
// (surface + chart + geomorph debug) — default NullProbe -> output byte-identical. ViewerData still
// returned (for vtk/golden).
// `forms` is the classification of mesh.chart; mesh.tin must be the triangulation it was made on.
// BASE: source DEM (grid) + contours + naive (on original grid). Without upscale. Deterministic.
[[nodiscard]] ViewerData buildViewerData(const Stage4Mesh &mesh, const ChartForms &forms, const TruthField &truth,
                                         const ViewerOptions &opts = {}, Probe &probe = nullProbe());

// UPSCALE PHASE (optional): geomorph/thalweg surfaces (on dense grid) + soundings/walls/edges +
// landmarks. Didn't call it — doesn't exist, base works alone. Emits to probe (SceneProbe); NullProbe -> no-op.
void emitUpscaleScene(const Stage4Mesh &mesh, const ChartForms &forms, const TruthField &truth, Probe &probe,
                      bool includeLabSurfaces = true);

// Raw (un-generalized) source isobaths as a dim overlay layer "map/contours-raw" — the 086 gate:
// toggle against the bright kept subset "map/contours" to SEE what Douglas-Peucker removed. Pass a mesh
// built with targetScaleDenom=0. Emits to probe (ingest stage); NullProbe -> no-op.
void emitRawContours(Probe &probe, const Stage4Mesh &raw);

// Contour correspondence (092 step-2 gate): between each pair of adjacent isobath levels, draw the
// slope-line correspondences of all three methods as separate layers "corr/nearest",
// "corr/normal-ray", "corr/mutual", plus "corr/ray-miss" where the normal ray finds no partner
// (marked, not fabricated). Toggle a method to see where the three diverge. NullProbe -> no-op.
void emitCorrespondence(Probe &probe, const Stage4Mesh &mesh);

// Contour slope-lines (092 step-3 gate): from each contour vertex, trace steepest descent over the
// DCEL to the next-deeper contour (SSSC). Layers "slopeline/arrived" (reached the deeper isobath) and
// "slopeline/stalled" (flow barriered on a flat/pit/valley before arriving — the sparse-TIN reality).
void emitSlopeLines(Probe &probe, const Stage4Mesh &mesh);

// #148 strip-aware scene layers alongside surface/naive (call after buildViewerData). `surface` must be
// the registry-built strip SurfaceBuild whose isobaths were sliced by the shared product tail; this
// exporter copies that object and never rebuilds the mesh or re-slices the contours.
// - "surface/strip-tin (lab)": true vertex count N_orig + N_ins, z = the relaxed P1 depth; NOT a dense
//   k-lattice, so `Section L` slices the triangles the registry surface carries.
// - "contours/strip-densified": the matching `SurfaceBuild.isobaths` (product adaptive/masked slicing).
// - "map/soundings-pits"/"-banks": extrema soundings re-emitted from the strip TIN's nodes with the
//   provenance guard (only [0, originalNodeCount) may be drawn as chart soundings, #115).
void emitStripScene(Probe &probe, const SurfaceBuild &surface, const SparseChart &chart, const Quantizer &quant);

// #120 scaffold thalweg as its own layer "thalweg/scaffold" (083's named промер: the skeleton is
// judged in the 3D gate). Geometry from the soundings-free scaffold (thalwegFromChart, pruned at
// the skeleton_gate defaults 20 m / 2 m); z = the PRODUCT mesh's naive read at each vertex, so the
// line lies on the displayed surface.
void emitThalweg(Probe &probe, const Stage4Mesh &mesh);

} // namespace leadline
