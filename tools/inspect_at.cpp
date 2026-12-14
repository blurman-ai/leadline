// Agent section probe (#103): emit RAW local seabed data around a world point so the agent judges the
// classification himself. The author shift-clicks the suspicious spot in /view (tools/viewer/serve.py
// appends the click's world x,y, in the SAME world/grid frame as the chart, to tools/viewer/feedback.json),
// then runs either:
//   ./inspect_at --at-world <x> <y>   [--chart <path>] [--run-id <id>]
//   ./inspect_at --feedback <file>    [--chart <path>] [--run-id <id>]   (uses the LAST recorded click)
// The program serves raw numbers and DOES NOT name the shape. It also shows the pipeline's CLAIMED geomorph
// label (089) for cross-checking — that is a claim to verify, not a verdict by the probe.
//
// Region around the point scales to local source-data density (task #103, variant C):
//   any source contour present: window side = 4*s,  s = vertex step of nearest source isobath
//   contour-free chart         : window side = 4*d,  d = distance to nearest source datum (vertex/sounding)
// Layers: z-grid (naive+geomorph+diff), per-node normals (central differences), edge sharpness (dihedral).
#include <sys/stat.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "contour_extract.h"
#include "contour_tin.h"
#include "dcel_ops.h"
#include "geomorph/channel_init.h"
#include "geomorph/corridor.h"
#include "geomorph/feature_coherence.h"
#include "geomorph/feature_label.h"
#include "geomorph/flow_accum.h"
#include "geomorph/skeleton.h"
#include "geomorph/thalweg.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "predicates.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "sounding.h"
#include "stage4.h"
#include "stage4_sampler.h"
#include "tin_face.h"
#include "validate/faces_csv.h"
#include "validate/label_components.h"
#include "validate/section_probe.h"
#include "validate/surface_diag.h"

using namespace leadline;

namespace
{

constexpr int kGridN = 10;                 // 10x10 samples (task #103)
constexpr double kDeg = 57.29577951308232; // 180/pi
constexpr double kSliverMinAngle = 5.0;    // dihedral skipped below this min-angle (matches surfaceDiagnostics)
// --density diagnostic ONLY: a global edge-anomaly factor (× chart median edge). Kept to CONTRAST a
// slope-contaminated global cap against the slope-independent bracket measure; NOT used for the map.
constexpr double kGiantEdgeFactor = 8.0;
// Map feature support (slope-INDEPENDENT; S-44 depth-scaled interval + leadline bracket invariant): a
// Channel/Ridge face is vertically supported only if its depth is bracketed by source contours whose
// interval <= this factor x the chart's median inter-contour gap. Flags features floating in an
// anomalously coarse depth interval or extrapolated beyond the contours. Relative per chart; tunable.
constexpr double kGapFactor = 4.0;
// Contour crenulation (rule of V's). Significance via Discrete Curve Evolution relevance (Latecki &
// Lakaemper 1999): turn_angle x harmonic-mean of incident edge lengths (m). Below this -> a digitizing
// wiggle between long straight runs, not a feature. Tunable. kCrenStep = perpendicular sample step in
// mean-incident-segment lengths (corridor probe scale) to find which side is deeper.
constexpr double kCrenRelevance = 10.0;
constexpr double kCrenStep = 1.5;
// Sounding-only support (no source contours to bracket): a feature is data-supported if a real sounding
// lies within this factor x the chart's MEDIAN face-edge (the typical sample spacing) of the face — i.e.
// the feature sits on data, not in an interpolated gap. Global reference (median edge), not the local
// edge, so sparse gaps actually fail. Tobler (1987, "Measuring Spatial Resolution": resolvable ~ 2x
// spacing) + S-44 density adequacy. Relative per chart; tunable.
constexpr double kSoundingSupportFactor = 2.0;

// --- small geometry helpers (grid units, double) ---

double compassAspectDeg(double gx, double gy)
{
  if (std::hypot(gx, gy) < 1e-12)
  {
    return -1.0; // flat: no direction
  }
  double a = std::atan2(gx, gy) * kDeg; // compass: N(+y)=0, E(+x)=90; downhill = depth-increase dir
  return a < 0.0 ? a + 360.0 : a;
}

// --- grid sampling ---

struct Grids
{
  std::vector<double> zNaive; // row-major j*N+i
  std::vector<double> zGeo;
  std::vector<char> valid;
  std::vector<double> wx; // node world x per i
  std::vector<double> wy; // node world y per j
  std::vector<int> faces; // unique TIN faces the grid nodes fall into (deterministic, sorted)
};

double frac(int k) { return (static_cast<double>(k) - 0.5 * (kGridN - 1)) / (kGridN - 1); } // -0.5..0.5

struct NodeSample
{
  double zNaive, zGeo;
  int face; // -1 if off-mesh
};

NodeSample sampleNode(const Stage4Mesh &mesh, const WallField &wf, Point q, int prev)
{
  const int face = locateFace(mesh.dcel, q, prev);
  if (face < 0)
  {
    return {std::nan(""), std::nan(""), -1};
  }
  return {baryDepth(mesh.tin, face, q), geomorphDepthAt(mesh, wf, face, q), face};
}

Grids makeGrids()
{
  Grids g;
  g.zNaive.assign(kGridN * kGridN, std::nan(""));
  g.zGeo.assign(kGridN * kGridN, std::nan(""));
  g.valid.assign(kGridN * kGridN, 0);
  g.wx.assign(kGridN, 0.0);
  g.wy.assign(kGridN, 0.0);
  return g;
}

Grids sampleGrids(const Stage4Mesh &mesh, const WallField &wf, Point center, double side)
{
  Grids g = makeGrids();
  int prev = 0;
  for (int j = 0; j < kGridN; ++j)
  {
    for (int i = 0; i < kGridN; ++i)
    {
      const Point q{center.x + static_cast<std::int64_t>(std::llround(frac(i) * side)),
                    center.y + static_cast<std::int64_t>(std::llround(frac(j) * side))};
      g.wx[i] = mesh.quant.toWorldX(q.x);
      g.wy[j] = mesh.quant.toWorldY(q.y);
      const NodeSample ns = sampleNode(mesh, wf, q, prev);
      const std::size_t k = static_cast<std::size_t>(j * kGridN + i);
      if (ns.face < 0)
      {
        continue;
      }
      prev = ns.face;
      g.zNaive[k] = ns.zNaive;
      g.zGeo[k] = ns.zGeo;
      g.valid[k] = 1;
      g.faces.push_back(ns.face);
    }
  }
  std::sort(g.faces.begin(), g.faces.end());
  g.faces.erase(std::unique(g.faces.begin(), g.faces.end()), g.faces.end());
  return g;
}

// --- edge sharpness (dihedral) over the patch bbox ---

struct EdgeRow
{
  int h;
  double mx, my;         // midpoint world
  double ax, ay, bx, by; // endpoints world (for drawing the edge)
  const char *kind;
  bool ok;
  double geoDeg, naiveDeg;
};

// Unique interior edges (canonical half-edge id = min of the twin pair) bounding the given faces.
std::vector<int> coveredEdges(const std::vector<HalfEdge> &he, const std::vector<int> &faces)
{
  std::vector<int> canon;
  for (int f : faces)
  {
    for (int k = 0; k < 3; ++k)
    {
      const int h = 3 * f + k;
      const int tw = he[static_cast<std::size_t>(h)].twin;
      if (tw >= 0)
      {
        canon.push_back(std::min(h, tw));
      }
    }
  }
  std::sort(canon.begin(), canon.end());
  canon.erase(std::unique(canon.begin(), canon.end()), canon.end());
  return canon;
}

// Edges that bound the TIN faces the patch grid actually covers — the surface UNDER the patch. Few for
// a coarse area (big triangles), many for a fine one. Each interior edge reported once.
std::vector<EdgeRow> collectEdges(const Stage4Mesh &mesh, const WallField &wf, const std::vector<int> &faces)
{
  std::vector<EdgeRow> out;
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  for (int h : coveredEdges(he, faces))
  {
    const HalfEdge &e = he[static_cast<std::size_t>(h)];
    const Point a = v[static_cast<std::size_t>(e.origin)];
    const Point b = v[static_cast<std::size_t>(halfEdgeDest(mesh.dcel, h))];
    const std::optional<std::pair<double, double>> d = edgeDihedral(mesh, wf, h, kSliverMinAngle);
    out.push_back({h, mesh.quant.toWorldX((a.x + b.x) / 2), mesh.quant.toWorldY((a.y + b.y) / 2),
                   mesh.quant.toWorldX(a.x), mesh.quant.toWorldY(a.y), mesh.quant.toWorldX(b.x),
                   mesh.quant.toWorldY(b.y), e.wall ? "wall" : (e.constrained ? "contour" : "free"), d.has_value(),
                   d ? d->first : 0.0, d ? d->second : 0.0});
  }
  return out;
}

// --- writers ---

void makeDirs(const std::string &path)
{
  std::string acc;
  for (std::size_t i = 0; i < path.size(); ++i)
  {
    acc.push_back(path[i]);
    if ((path[i] == '/' || i + 1 == path.size()) && acc != "/" && !acc.empty())
    {
      ::mkdir(acc.c_str(), 0777);
    }
  }
}

void writeGridCsv(const std::string &dir, const Grids &g)
{
  std::FILE *f = std::fopen((dir + "/grid.csv").c_str(), "w");
  if (!f)
  {
    return;
  }
  std::fprintf(f, "i,j,x,y,z_naive,z_geomorph,diff_geo_minus_naive,valid\n");
  for (int j = 0; j < kGridN; ++j)
  {
    for (int i = 0; i < kGridN; ++i)
    {
      const std::size_t k = static_cast<std::size_t>(j * kGridN + i);
      std::fprintf(f, "%d,%d,%.2f,%.2f,%.4f,%.4f,%.4f,%d\n", i, j, g.wx[i], g.wy[j], g.zNaive[k], g.zGeo[k],
                   g.zGeo[k] - g.zNaive[k], g.valid[k] ? 1 : 0);
    }
  }
  std::fclose(f);
}

// One normals.csv row: raw gradient + slope°/aspect° for naive then geo; nan where the node is off-mesh.
void writeNormalRow(std::FILE *f, const Grids &g, int i, int j)
{
  const Grad2 n = centralGradient(GridView{g.zNaive, g.valid, kGridN, g.wx, g.wy}, i, j);
  const Grad2 gg = centralGradient(GridView{g.zGeo, g.valid, kGridN, g.wx, g.wy}, i, j);
  if (!n.ok && !gg.ok)
  {
    return;
  }
  std::fprintf(f, "%d,%d,%.2f,%.2f,", i, j, g.wx[i], g.wy[j]);
  if (n.ok)
  {
    std::fprintf(f, "%.5f,%.5f,%.2f,%.1f,", n.gx, n.gy, std::atan(std::hypot(n.gx, n.gy)) * kDeg,
                 compassAspectDeg(n.gx, n.gy));
  }
  else
  {
    std::fprintf(f, "nan,nan,nan,nan,");
  }
  if (gg.ok)
  {
    std::fprintf(f, "%.5f,%.5f,%.2f,%.1f\n", gg.gx, gg.gy, std::atan(std::hypot(gg.gx, gg.gy)) * kDeg,
                 compassAspectDeg(gg.gx, gg.gy));
  }
  else
  {
    std::fprintf(f, "nan,nan,nan,nan\n");
  }
}

void writeNormalsCsv(const std::string &dir, const Grids &g)
{
  std::FILE *f = std::fopen((dir + "/normals.csv").c_str(), "w");
  if (!f)
  {
    return;
  }
  std::fprintf(f, "i,j,x,y,gx_naive,gy_naive,slope_naive_deg,aspect_naive_deg,gx_geo,gy_geo,slope_geo_deg,"
                  "aspect_geo_deg\n");
  for (int j = 0; j < kGridN; ++j)
  {
    for (int i = 0; i < kGridN; ++i)
    {
      writeNormalRow(f, g, i, j);
    }
  }
  std::fclose(f);
}

void writeEdgesCsv(const std::string &dir, const std::vector<EdgeRow> &edges, double cx, double cy)
{
  std::FILE *f = std::fopen((dir + "/edges.csv").c_str(), "w");
  if (!f)
  {
    return;
  }
  std::fprintf(f, "edge_id,mid_x,mid_y,dist_from_center_m,kind,dihedral_geo_deg,dihedral_naive_deg,ax,ay,bx,by,note\n");
  for (const EdgeRow &r : edges)
  {
    const double dist = std::hypot(r.mx - cx, r.my - cy);
    const char *g = r.ok ? "" : "nan";
    if (r.ok)
    {
      std::fprintf(f, "%d,%.2f,%.2f,%.1f,%s,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,\n", r.h, r.mx, r.my, dist, r.kind, r.geoDeg,
                   r.naiveDeg, r.ax, r.ay, r.bx, r.by);
    }
    else
    {
      std::fprintf(f, "%d,%.2f,%.2f,%.1f,%s,%s,%s,%.2f,%.2f,%.2f,%.2f,sliver\n", r.h, r.mx, r.my, dist, r.kind, g, g,
                   r.ax, r.ay, r.bx, r.by);
    }
  }
  std::fclose(f);
}

// --- horizontal sections (isobaths) over the patch ---

// 135: per-axis — grid x uses scaleX, grid y scaleY (double gx here is a sub-grid section coord,
// so toWorldX/Y's integer overload does not fit).
double gridToWorldX(const Quantizer &q, double gx) { return q.originX() + gx / q.scaleX(); }
double gridToWorldY(const Quantizer &q, double gy) { return q.originY() + gy / q.scaleY(); }

bool nearSourceLevel(double level, const std::vector<double> &chartLevels)
{
  for (double cl : chartLevels)
  {
    if (std::fabs(level - cl) < 0.4)
    {
      return true;
    }
  }
  return false;
}

// 6 auto-local levels over the patch z-range; flag those matching a real source isobath.
std::vector<std::pair<double, bool>> autoLevels(double zmin, double zmax, const std::vector<double> &chartLevels)
{
  std::vector<std::pair<double, bool>> out;
  if (zmax - zmin < 0.1)
  {
    return out;
  }
  for (int k = 1; k <= 6; ++k)
  {
    const double L = zmin + (static_cast<double>(k) / 7.0) * (zmax - zmin);
    out.push_back({L, nearSourceLevel(L, chartLevels)});
  }
  return out;
}

struct Patch
{
  Point center;
  double side;
};

// Naive isobaths: exact face-marching of the TIN, clipped to the patch bbox.
void appendNaiveSections(std::FILE *f, const Stage4Mesh &mesh, const Patch &p,
                         const std::vector<std::pair<double, bool>> &levels)
{
  const Quantizer &q = mesh.quant;
  const double half = 0.5 * p.side;
  for (const auto &lv : levels)
  {
    const IsoLevel iso = contourLevel(mesh.tin, lv.first);
    for (const IsoSeg &s : iso.segs)
    {
      const double mx = 0.5 * (s.ax + s.bx), my = 0.5 * (s.ay + s.by);
      if (std::fabs(mx - p.center.x) > half || std::fabs(my - p.center.y) > half)
      {
        continue;
      }
      std::fprintf(f, "naive,%.3f,%d,%.2f,%.2f,%.2f,%.2f\n", lv.first, lv.second ? 1 : 0, gridToWorldX(q, s.ax),
                   gridToWorldY(q, s.ay), gridToWorldX(q, s.bx), gridToWorldY(q, s.by));
    }
  }
}

// Sample the geomorph field on a fine sub-grid over the patch; nullopt if any node is off-mesh (then geo
// sections are skipped rather than drawing boundary artifacts — geo is a field, not a piecewise TIN).
std::optional<TruthField> sampleGeoField(const Stage4Mesh &mesh, const WallField &wf, const Patch &p)
{
  const Quantizer &q = mesh.quant;
  constexpr int kFine = 41;
  const double x0 = gridToWorldX(q, p.center.x - 0.5 * p.side), y0 = gridToWorldY(q, p.center.y - 0.5 * p.side);
  // 135: a square patch in grid units is a rectangle in world when the grid is anisotropic, so the
  // sample step is per-axis (p.side/scaleX in x, p.side/scaleY in y).
  const double stepX = (p.side / q.scaleX()) / (kFine - 1);
  const double stepY = (p.side / q.scaleY()) / (kFine - 1);
  TruthField field(GridSpec{kFine, kFine, x0, y0, stepX, stepY});
  int prev = 0;
  for (int jj = 0; jj < kFine; ++jj)
  {
    for (int ii = 0; ii < kFine; ++ii)
    {
      const Point pt = q.toGrid(field.worldX(ii), field.worldY(jj));
      const int face = locateFace(mesh.dcel, pt, prev);
      if (face < 0)
      {
        return std::nullopt;
      }
      prev = face;
      field.set(ii, jj, geomorphDepthAt(mesh, wf, face, pt));
    }
  }
  return field;
}

// Geomorph isobaths from the sampled field; one Contour per requested level (extractContours contract).
void appendGeoSections(std::FILE *f, const Quantizer &q, const TruthField &field,
                       const std::vector<std::pair<double, bool>> &levels)
{
  std::vector<double> lvls;
  for (const auto &lv : levels)
  {
    lvls.push_back(lv.first);
  }
  const std::vector<Contour> cs = extractContours(field, lvls, q);
  for (std::size_t i = 0; i < cs.size() && i < levels.size(); ++i)
  {
    for (const Segment &s : cs[i].segments)
    {
      std::fprintf(f, "geo,%.3f,%d,%.2f,%.2f,%.2f,%.2f\n", cs[i].level, levels[i].second ? 1 : 0,
                   gridToWorldX(q, s.a.x), gridToWorldY(q, s.a.y), gridToWorldX(q, s.b.x), gridToWorldY(q, s.b.y));
    }
  }
}

int writeSections(const std::string &dir, const Stage4Mesh &mesh, const WallField &wf, const Patch &p,
                  const std::vector<std::pair<double, bool>> &levels)
{
  std::FILE *f = std::fopen((dir + "/sections.csv").c_str(), "w");
  if (!f)
  {
    return 0;
  }
  std::fprintf(f, "surface,level,coincides_source,ax,ay,bx,by\n");
  appendNaiveSections(f, mesh, p, levels);
  const std::optional<TruthField> field = sampleGeoField(mesh, wf, p);
  if (field)
  {
    appendGeoSections(f, mesh.quant, *field, levels);
  }
  std::fclose(f);
  return field ? 1 : 0;
}

// --- stdout summary (what the agent reads to judge) ---

void printZGrid(const char *title, const Grids &g, const std::vector<double> &z)
{
  std::printf("%s (rows = +y north downward in print; deeper = larger):\n", title);
  for (int j = kGridN - 1; j >= 0; --j) // print north (high y) on top
  {
    std::printf("  ");
    for (int i = 0; i < kGridN; ++i)
    {
      const std::size_t k = static_cast<std::size_t>(j * kGridN + i);
      if (g.valid[k])
      {
        std::printf("%6.2f ", z[k]);
      }
      else
      {
        std::printf("   .   ");
      }
    }
    std::printf("\n");
  }
}

std::vector<BathyFeature> classifyAll(const Stage4Mesh &mesh)
{
  std::vector<BathyFeature> labels;
  const FeatureLabelView view{mesh.tin, mesh.dcel, mesh.af};
  const auto &v = mesh.tin.ct.mesh.vertices;
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    const Point c{(v[t.a].x + v[t.b].x + v[t.c].x) / 3, (v[t.a].y + v[t.b].y + v[t.c].y) / 3};
    labels.push_back(classifyFace(view, f, c));
  }
  // Prune noisy Channel/Ridge scatter (corridor per-face on plan-curvature): demote small/round
  // components to Slope. NB: duplicate of library classifyAll (feature_support.cpp) — local stack
  // inspect_at should be removed in favor of feature_support.h (separate cleanup).
  return coherentFeatureLabels(mesh.tin, mesh.dcel, labels);
}

// --- orchestration helpers (keep main small) ---

// Last {"x":...,"y":...} record from a viewer feedback file (tools/viewer/serve.py appends one JSON
// object per line, world/grid coords — same units as --at-world; producer: tools/viewer/viewer.js:225-234).
// Not a general JSON parser: the producer's key order is fixed (x,y,depth,note), so a plain scan of the
// last non-empty line for the "x"/"y" keys is exact and keeps this an entry point, not a second probe.
std::optional<std::pair<double, double>> lastFeedbackPoint(const std::string &path)
{
  std::ifstream in(path);
  std::string line, last;
  while (std::getline(in, line))
  {
    if (!line.empty())
    {
      last = line;
    }
  }
  const std::size_t xp = last.find("\"x\"");
  const std::size_t yp = last.find("\"y\"");
  if (xp == std::string::npos || yp == std::string::npos)
  {
    return std::nullopt;
  }
  return std::make_pair(std::atof(last.c_str() + last.find(':', xp) + 1),
                        std::atof(last.c_str() + last.find(':', yp) + 1));
}

struct Args
{
  double wx = 0.0, wy = 0.0;
  std::string runId = "synth";
  std::string chart;   // real ENC .chart path; empty -> synthetic analytic seabed
  std::string mapdump; // dir to dump faces.csv (per-face world triangle + classifier label) for a top-down map
  bool census = false;
  bool density = false;    // characterize source-data density vs depth and check corridor adequacy against it
  std::string crenulation; // dir to dump crenulations.csv (data-direct channel/ridge from contour bends); empty=off
  std::string skeleton;    // dir to dump skeleton.csv (contour medial axis, 083); empty=off
  bool ok = false;
};

Args parseArgs(int argc, char **argv)
{
  Args a;
  for (int i = 1; i < argc; ++i)
  {
    const std::string s = argv[i];
    if (s == "--at-world" && i + 2 < argc)
    {
      a.wx = std::atof(argv[i + 1]);
      a.wy = std::atof(argv[i + 2]);
      a.ok = true;
    }
    else if (s == "--feedback" && i + 1 < argc)
    {
      const std::optional<std::pair<double, double>> pt = lastFeedbackPoint(argv[i + 1]);
      if (pt)
      {
        a.wx = pt->first;
        a.wy = pt->second;
        a.ok = true;
      }
      else
      {
        std::fprintf(stderr, "inspect_at: --feedback %s has no readable {x,y} record\n", argv[i + 1]);
      }
    }
    else if (s == "--run-id" && i + 1 < argc)
    {
      a.runId = argv[i + 1];
    }
    else if (s == "--chart" && i + 1 < argc)
    {
      a.chart = argv[i + 1];
    }
    else if (s == "--census")
    {
      a.census = true;
      a.ok = true;
    }
    else if (s == "--density")
    {
      a.density = true;
      a.ok = true;
    }
    else if (s == "--crenulation")
    {
      a.crenulation = (i + 1 < argc && argv[i + 1][0] != '-') ? argv[i + 1] : ".";
      a.ok = true;
    }
    else if (s == "--skeleton")
    {
      a.skeleton = (i + 1 < argc && argv[i + 1][0] != '-') ? argv[i + 1] : ".";
      a.ok = true;
    }
    else if (s == "--mapdump" && i + 1 < argc)
    {
      a.mapdump = argv[i + 1];
      a.ok = true;
    }
  }
  return a;
}

struct PatchStats
{
  double zmin = 1e300, zmax = -1e300, maxAbsDiff = 0.0;
};

PatchStats patchStats(const Grids &g)
{
  PatchStats s;
  for (std::size_t k = 0; k < g.zGeo.size(); ++k)
  {
    if (!g.valid[k])
    {
      continue;
    }
    s.zmin = std::min(s.zmin, g.zGeo[k]);
    s.zmax = std::max(s.zmax, g.zGeo[k]);
    s.maxAbsDiff = std::max(s.maxAbsDiff, std::fabs(g.zGeo[k] - g.zNaive[k]));
  }
  return s;
}

struct EdgeStats
{
  int nFree = 0, nContour = 0, nWall = 0, nSliver = 0;
  double worstGeo = 0.0, worstNaive = 0.0, worstDist = 0.0;
};

EdgeStats edgeStats(const std::vector<EdgeRow> &edges, double wx, double wy)
{
  EdgeStats s;
  for (const EdgeRow &r : edges)
  {
    const std::string kind = r.kind;
    s.nFree += kind == "free";
    s.nContour += kind == "contour";
    s.nWall += kind == "wall";
    if (!r.ok)
    {
      ++s.nSliver;
    }
    else if (kind == "free" && r.geoDeg > s.worstGeo)
    {
      s.worstGeo = r.geoDeg;
      s.worstNaive = r.naiveDeg;
      s.worstDist = std::hypot(r.mx - wx, r.my - wy);
    }
  }
  return s;
}

std::vector<double> diffGrid(const Grids &g)
{
  std::vector<double> d(g.zGeo.size());
  for (std::size_t k = 0; k < d.size(); ++k)
  {
    d[k] = g.zGeo[k] - g.zNaive[k];
  }
  return d;
}

std::vector<double> chartLevelsUnique(const SparseChart &chart)
{
  std::vector<double> lv;
  for (const Contour &c : chart.contours)
  {
    lv.push_back(c.level);
  }
  std::sort(lv.begin(), lv.end());
  lv.erase(std::unique(lv.begin(), lv.end()), lv.end());
  return lv;
}

// Computed scalars about one probe (the pipeline's CLAIM + raw stats), shared by stdout + meta.txt.
struct Report
{
  double wx, wy, gridPerM; // conservative finer-axis scale for the isotropic probe window/radius readout
  ProbeRegion reg;
  const char *claimed;
  LabelComponent comp;
  PatchStats ps;
  EdgeStats es;
  CorridorProbe cor;   // raw closure numbers behind the CLAIMED label (#103: see WHY, not trust the enum)
  int sliverFaces = 0; // faces of the probe patch (Grids::faces) below kSliverMinAngle — set after buildProbe,
  int patchFaces = 0;  // once triMinAngleDeg is in scope (see patchSliverCount); 0 until runPointProbe fills it.
};

// Majority of the patch's own faces are needle-thin: a mesh-quality signal ("don't trust dihedral/curvature
// reads here"), NOT a shape verdict — kept next to the raw numbers, not folded into CLAIMED (#103).
bool sliverDominated(const Report &r) { return r.patchFaces > 0 && r.sliverFaces * 2 > r.patchFaces; }

// One probe's sampled layers + computed report (bundled to keep writer/printer signatures small).
struct ProbeResult
{
  Grids g;
  std::vector<EdgeRow> edges;
  Report r;
};

const char *corridorName(Corridor c)
{
  switch (c)
  {
  case Corridor::Channel:
    return "Channel";
  case Corridor::Pit:
    return "Pit";
  case Corridor::Ridge:
    return "Ridge";
  case Corridor::Bank:
    return "Bank";
  case Corridor::Slope:
  default:
    return "Slope";
  }
}

const char *coverageName(ProbeCoverage c)
{
  switch (c)
  {
  case ProbeCoverage::Full:
    return "full";
  case ProbeCoverage::Weak:
    return "weak";
  default:
    return "partial";
  }
}

// Raw data behind CLAIMED: signed curvature, center, closure-drop profile in 8 directions (drop>0 =
// "closes" in that direction) + closureStats aggregates: how many opposite pairs closed and
// how isotropic the closure (aniso=min/max). All pairs closed and aniso high => pit/bank;
// open pair or aniso low => channel/ridge. This is the shape discriminator visible in numbers.
void printCorridor(const CorridorProbe &c)
{
  const ClosureStats s = closureStats(c);
  std::printf("corridor: %s  kc=%+.4f zc=%.2f step=%.0f  closedPairs=%d/%d aniso=%.2f  drops[", corridorName(c.label),
              c.kc, c.zc, c.step, s.nClosedPairs, s.nPairs, s.aniso);
  for (int k = 0; k < kCorridorDirs; ++k)
  {
    const double d = c.drop[static_cast<std::size_t>(k)];
    if (std::isfinite(d))
    {
      std::printf("%+.2f ", d);
    }
    else
    {
      std::printf("n/a ");
    }
  }
  std::printf("]\n");
}

void printSummary(const ProbeResult &pr, double zc)
{
  const Report &r = pr.r;
  const Grids &g = pr.g;
  const std::vector<EdgeRow> &edges = pr.edges;
  const double sc = r.gridPerM;
  std::printf("region: mode=%s  s=%.1fm  d=%.1fm  -> side=%.1fm (half=%.1fm), grid %dx%d\n",
              r.reg.contourMode ? "contour" : "fallback", r.reg.sGrid / sc, r.reg.dGrid / sc, r.reg.side / sc,
              0.5 * r.reg.side / sc, kGridN, kGridN);
  std::printf("CLAIMED label at center: %s   (z_naive=%.2f)\n", r.claimed, zc);
  printCorridor(r.cor);
  std::printf("component: faces=%d label=%s touchesFrame=%s touchesWall=%s oneFaceWide=%s elong=%.2f\n", r.comp.faces,
              featureName(r.comp.label), r.comp.touchesDomainFrame ? "y" : "n", r.comp.touchesWall ? "y" : "n",
              r.comp.oneFaceWide ? "y" : "n", r.comp.elongation);
  std::printf("geo z-range over patch: [%.2f, %.2f] (relief %.2f m)   max|geo-naive|=%.3f m\n", r.ps.zmin, r.ps.zmax,
              r.ps.zmax - r.ps.zmin, r.ps.maxAbsDiff);
  std::printf("edges in patch: %zu (free=%d contour=%d wall=%d sliver=%d)  worst FREE dihedral geo=%.1f° "
              "naive=%.1f° @%.0fm from center\n",
              edges.size(), r.es.nFree, r.es.nContour, r.es.nWall, r.es.nSliver, r.es.worstGeo, r.es.worstNaive,
              r.es.worstDist);
  std::printf("slivers: %d/%d faces (%.1f%%) in probe region%s\n", r.sliverFaces, r.patchFaces,
              100.0 * r.sliverFaces / std::max(1, r.patchFaces), sliverDominated(r) ? " [dominated]" : "");
  printZGrid("z_geomorph", g, g.zGeo);
  printZGrid("diff (geo - naive)", g, diffGrid(g));
}

void writeMeta(const std::string &dir, const Report &r, const ProbeTrust &trust)
{
  std::FILE *m = std::fopen((dir + "/meta.txt").c_str(), "w");
  if (!m)
  {
    return;
  }
  const double sc = r.gridPerM;
  std::fprintf(m, "center_x,%.2f\ncenter_y,%.2f\nmode,%s\ns_m,%.2f\nd_m,%.2f\nside_m,%.2f\n", r.wx, r.wy,
               r.reg.contourMode ? "contour" : "fallback", r.reg.sGrid / sc, r.reg.dGrid / sc, r.reg.side / sc);
  std::fprintf(m, "claimed_label,%s\ncomp_faces,%d\ncomp_label,%s\ntouches_frame,%d\ntouches_wall,%d\n", r.claimed,
               r.comp.faces, featureName(r.comp.label), r.comp.touchesDomainFrame ? 1 : 0, r.comp.touchesWall ? 1 : 0);
  std::fprintf(m, "one_face_wide,%d\nelong,%.2f\nzmin,%.2f\nzmax,%.2f\nmax_abs_diff,%.3f\n", r.comp.oneFaceWide ? 1 : 0,
               r.comp.elongation, r.ps.zmin, r.ps.zmax, r.ps.maxAbsDiff);
  std::fprintf(m, "worst_free_geo,%.2f\nworst_free_naive,%.2f\nworst_free_dist_m,%.1f\n", r.es.worstGeo,
               r.es.worstNaive, r.es.worstDist);
  std::fprintf(m, "n_free,%d\nn_contour,%d\nn_wall,%d\nn_sliver,%d\n", r.es.nFree, r.es.nContour, r.es.nWall,
               r.es.nSliver);
  std::fprintf(m, "sliver_faces,%d\nsliver_faces_total,%d\nsliver_dominated,%d\n", r.sliverFaces, r.patchFaces,
               sliverDominated(r) ? 1 : 0);
  std::fprintf(m,
               "coverage_status,%s\nonmesh_nodes,%d\ntotal_nodes,%d\nmeasured_edges,%d\ntotal_edges,%d\n"
               "geo_sections_full,%d\ninterpretation_status,agent_required\n",
               coverageName(trust.coverage), trust.gridValid, trust.gridTotal, trust.measuredEdges, trust.totalEdges,
               trust.geoSectionsFull ? 1 : 0);
  std::fclose(m);
}

} // namespace

// Write all artifacts (CSV layers + meta); returns whether geo sections were emitted. Keeps main lean.
int writeArtifacts(const std::string &dir, const Stage4Mesh &mesh, const WallField &wf, const ProbeResult &pr)
{
  const Report &r = pr.r;
  const auto levels = autoLevels(r.ps.zmin, r.ps.zmax, chartLevelsUnique(mesh.chart));
  makeDirs(dir);
  writeGridCsv(dir, pr.g);
  writeNormalsCsv(dir, pr.g);
  writeEdgesCsv(dir, pr.edges, r.wx, r.wy);
  const Patch patch{mesh.quant.toGrid(r.wx, r.wy), r.reg.side};
  const int geoSec = writeSections(dir, mesh, wf, patch, levels);
  int gridValid = 0;
  for (char v : pr.g.valid)
  {
    gridValid += (v != 0);
  }
  const int totalEdges = static_cast<int>(pr.edges.size());
  const ProbeTrust trust =
      probeTrust(gridValid, kGridN * kGridN, totalEdges - pr.r.es.nSliver, totalEdges, geoSec != 0);
  writeMeta(dir, r, trust);
  std::printf("sections: %zu auto-levels, naive=exact, geo=%s\n", levels.size(),
              geoSec ? "fine-grid" : "skipped (patch not fully on-mesh)");
  std::printf("trust: coverage=%s (on-mesh %d/%d, geo-sections=%s, edges-measured %d/%d)  "
              "interpretation_status=agent_required\n",
              coverageName(trust.coverage), trust.gridValid, trust.gridTotal,
              trust.geoSectionsFull ? "full" : "skipped", trust.measuredEdges, trust.totalEdges);
  return geoSec;
}

// Sample all layers + assemble the report for one probe centre (face already located).
ProbeResult buildProbe(const Stage4Mesh &mesh, const WallField &wf, const Args &args, Point center, int face)
{
  const ProbeRegion reg = probeRegion(mesh.chart, center);
  ProbeResult pr;
  pr.g = sampleGrids(mesh, wf, center, reg.side);
  pr.edges = collectEdges(mesh, wf, pr.g.faces);
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  pr.r = Report{args.wx,
                args.wy,
                std::max(mesh.quant.scaleX(), mesh.quant.scaleY()),
                reg,
                featureName(labels[static_cast<std::size_t>(face)]),
                componentAt(mesh.tin, mesh.dcel, labels, face),
                patchStats(pr.g),
                edgeStats(pr.edges, args.wx, args.wy),
                classifyCorridorProbe(CorridorView{mesh.tin, mesh.dcel, mesh.af}, face, center)};
  return pr;
}

std::string probeDir(const Args &args)
{
  return "build/audit/" + args.runId + "/probe/x" + std::to_string(static_cast<long long>(std::llround(args.wx))) +
         "_y" + std::to_string(static_cast<long long>(std::llround(args.wy)));
}

// --- census: classify the whole mesh, show the label mix + sample feature faces with their numbers ---

constexpr int kCensusSamples = 4; // feature faces sampled per label (just to eyeball the claim)

void printHistogram(const std::vector<BathyFeature> &labels)
{
  int hist[8] = {0};
  for (const BathyFeature f : labels)
  {
    ++hist[static_cast<int>(f)];
  }
  const int total = std::max(1, static_cast<int>(labels.size()));
  std::printf("faces=%d  ", static_cast<int>(labels.size()));
  for (int i = 0; i < 8; ++i)
  {
    if (hist[i] > 0)
    {
      std::printf("%s=%d(%.1f%%) ", featureName(static_cast<BathyFeature>(i)), hist[i], 100.0 * hist[i] / total);
    }
  }
  std::printf("\n");
}

Point faceCentroidGrid(const Stage4Mesh &mesh, int f)
{
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  return Point{(v[t.a].x + v[t.b].x + v[t.c].x) / 3, (v[t.a].y + v[t.b].y + v[t.c].y) / 3};
}

// First kCensusSamples faces carrying `want`: world centroid + closure numbers behind the claim.
void sampleLabel(const Stage4Mesh &mesh, const std::vector<BathyFeature> &labels, BathyFeature want)
{
  int shown = 0;
  for (int f = 0; f < static_cast<int>(labels.size()) && shown < kCensusSamples; ++f)
  {
    if (labels[static_cast<std::size_t>(f)] != want)
    {
      continue;
    }
    const Point c = faceCentroidGrid(mesh, f);
    const CorridorProbe p = classifyCorridorProbe(CorridorView{mesh.tin, mesh.dcel, mesh.af}, f, c);
    const ClosureStats s = closureStats(p);
    std::printf("  %-7s @world(%.0f,%.0f) kc=%+.3f step=%.0f closedPairs=%d/%d aniso=%.2f\n", featureName(want),
                mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y), p.kc, p.step, s.nClosedPairs, s.nPairs, s.aniso);
    ++shown;
  }
}

// Other classifiers, same census way: Morse critical points (thalweg/ridge seeds) and slope-area channels.
void printOtherClassifiers(const Stage4Mesh &mesh)
{
  int pit = 0, peak = 0, saddle = 0;
  for (const CriticalPoint &c : classifyCritical(mesh.tin, mesh.dcel))
  {
    pit += c.kind == CriticalKind::Pit;
    peak += c.kind == CriticalKind::Peak;
    saddle += c.kind == CriticalKind::Saddle;
  }
  std::printf("critical (thalweg, vertices=%zu): Pit=%d Peak=%d Saddle=%d\n", mesh.tin.ct.mesh.vertices.size(), pit,
              peak, saddle);
  const std::vector<char> ch = classifyChannels(flowAccumulate(mesh.tin, mesh.dcel));
  int chan = 0;
  for (const char c : ch)
  {
    chan += c ? 1 : 0;
  }
  std::printf("channels (slope-area, faces=%zu): channel=%d (%.1f%%)\n", ch.size(), chan,
              100.0 * chan / std::max<std::size_t>(1, ch.size()));
}

// Defined after the support machinery (Support/featureSupported), reused here with the labels we already
// have (no second classifyAll). Operationalizes the #5 "uncertain" deep-dive in the base tool.
void printSupportCensus(const Stage4Mesh &mesh, const std::vector<BathyFeature> &labels);

void runCensus(const Stage4Mesh &mesh)
{
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  printHistogram(labels);
  for (const BathyFeature f : {BathyFeature::Channel, BathyFeature::Pit, BathyFeature::Bank, BathyFeature::Ridge})
  {
    sampleLabel(mesh, labels, f);
  }
  printOtherClassifiers(mesh);
  printSupportCensus(mesh, labels);
}

// --- density vs corridors (#103, per author request): characterize SOURCE density FIELD by contour
//     segment lengths and depth, then check if corridor labels are adequate to this spatial
//     scale. Goal: not "anomaly by global median" but deviation from EXPECTED at this depth
//     density (large face deep/where no one swims — normal, not anomaly) ---
namespace
{

// q-quantile (copy is sorted; diagnostic sizes are small).
double quantile(std::vector<double> v, double q)
{
  if (v.empty())
  {
    return 0.0;
  }
  std::sort(v.begin(), v.end());
  const std::size_t i = static_cast<std::size_t>(q * static_cast<double>(v.size() - 1) + 0.5);
  return v[std::min(i, v.size() - 1)];
}

double faceDepthMean(const Stage4Mesh &mesh, int f)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<double> &d = mesh.tin.depth;
  return (d[static_cast<std::size_t>(t.a)] + d[static_cast<std::size_t>(t.b)] + d[static_cast<std::size_t>(t.c)]) / 3.0;
}

struct LevelDensity
{
  double level, medLen, p10, p90;
  int n;
};

// Length of segments of each source contour (m), grouped by level-depth -> density(depth).
std::vector<LevelDensity> contourDensity(const SparseChart &chart, const Quantizer &quant)
{
  std::map<double, std::vector<double>> byLevel;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      byLevel[c.level].push_back(
          strip_detail::worldLen(quant, static_cast<double>(s.b.x - s.a.x), static_cast<double>(s.b.y - s.a.y)));
    }
  }
  std::vector<LevelDensity> out;
  for (const std::pair<const double, std::vector<double>> &kv : byLevel)
  {
    out.push_back({kv.first, quantile(kv.second, 0.5), quantile(kv.second, 0.1), quantile(kv.second, 0.9),
                   static_cast<int>(kv.second.size())});
  }
  return out;
}

// Expected local data step at depth = median length of segments of NEAREST-level contour.
double expectedSpacing(const std::vector<LevelDensity> &dens, double depth, double fallback)
{
  double best = fallback, bd = 1e300;
  for (const LevelDensity &l : dens)
  {
    if (std::fabs(l.level - depth) < bd)
    {
      bd = std::fabs(l.level - depth);
      best = l.medLen;
    }
  }
  return best;
}

void printSegLenByLevel(const std::vector<LevelDensity> &dens)
{
  std::printf("source contour-segment length by level [density-by-depth], m:\n");
  for (const LevelDensity &l : dens)
  {
    std::printf("  level=%-7.1f n=%-6d median=%-7.1f p10=%-7.1f p90=%-7.1f\n", l.level, l.n, l.medLen, l.p10, l.p90);
  }
}

void printLabelSizeDepth(const Stage4Mesh &mesh, const std::vector<BathyFeature> &labels)
{
  std::array<std::vector<double>, 8> edge, depth;
  for (int f = 0; f < static_cast<int>(labels.size()); ++f)
  {
    const std::size_t li = static_cast<std::size_t>(labels[static_cast<std::size_t>(f)]);
    edge[li].push_back(strip_detail::faceMeanEdgeM(mesh.tin, f, mesh.quant));
    depth[li].push_back(faceDepthMean(mesh, f));
  }
  std::printf("face size & depth by corridor label:\n");
  for (int i = 0; i < 8; ++i)
  {
    if (!edge[static_cast<std::size_t>(i)].empty())
    {
      std::printf("  %-8s n=%-6zu medEdge=%-7.1fm medDepth=%-7.1fm\n", featureName(static_cast<BathyFeature>(i)),
                  edge[static_cast<std::size_t>(i)].size(), quantile(edge[static_cast<std::size_t>(i)], 0.5),
                  quantile(depth[static_cast<std::size_t>(i)], 0.5));
    }
  }
}

void printDepthBandMix(const Stage4Mesh &mesh, const std::vector<BathyFeature> &labels)
{
  std::vector<double> ds;
  for (int f = 0; f < static_cast<int>(labels.size()); ++f)
  {
    ds.push_back(faceDepthMean(mesh, f));
  }
  if (ds.empty())
  {
    return;
  }
  const double e[5] = {quantile(ds, 0.0), quantile(ds, 0.25), quantile(ds, 0.5), quantile(ds, 0.75), quantile(ds, 1.0)};
  int band[4][8] = {{0}}, bandN[4] = {0};
  for (int f = 0; f < static_cast<int>(labels.size()); ++f)
  {
    const double d = faceDepthMean(mesh, f);
    const int b = d <= e[1] ? 0 : d <= e[2] ? 1 : d <= e[3] ? 2 : 3;
    ++band[b][static_cast<int>(labels[static_cast<std::size_t>(f)])];
    ++bandN[b];
  }
  std::printf("depth-band x label (face %%) [bands = depth quartiles]:\n");
  for (int b = 0; b < 4; ++b)
  {
    std::printf("  %5.0f-%-5.0fm n=%-5d: ", e[b], e[b + 1], bandN[b]);
    for (int i = 0; i < 8; ++i)
    {
      if (band[b][i])
      {
        std::printf("%s=%.0f%% ", featureName(static_cast<BathyFeature>(i)),
                    100.0 * band[b][i] / std::max(1, bandN[b]));
      }
    }
    std::printf("\n");
  }
}

// Reevaluate "anomalously large" face: global cap (× median of all edges) vs DEPTH-DEPENDENT
// (× expected step at this depth). differ = where verdicts diverge (global cap lies about deep/sparse).
void printAnomalyReframe(const Stage4Mesh &mesh, const std::vector<BathyFeature> &labels,
                         const std::vector<LevelDensity> &dens)
{
  std::vector<double> allEdge;
  for (int f = 0; f < static_cast<int>(labels.size()); ++f)
  {
    allEdge.push_back(strip_detail::faceMeanEdgeM(mesh.tin, f, mesh.quant));
  }
  const double medEdge = quantile(allEdge, 0.5), globalCap = kGiantEdgeFactor * medEdge;
  std::printf("oversized feature faces: global cap=%.0fm (x%.0f * median edge %.0fm) vs depth-aware cap:\n", globalCap,
              kGiantEdgeFactor, medEdge);
  for (const BathyFeature lab : {BathyFeature::Channel, BathyFeature::Pit, BathyFeature::Bank, BathyFeature::Ridge})
  {
    int n = 0, g = 0, da = 0, differ = 0;
    for (int f = 0; f < static_cast<int>(labels.size()); ++f)
    {
      if (labels[static_cast<std::size_t>(f)] != lab)
      {
        continue;
      }
      ++n;
      const double ed = strip_detail::faceMeanEdgeM(mesh.tin, f, mesh.quant);
      const bool gf = ed > globalCap,
                 df = ed > kGiantEdgeFactor * expectedSpacing(dens, faceDepthMean(mesh, f), medEdge);
      g += gf;
      da += df;
      differ += (gf != df);
    }
    if (n)
    {
      std::printf("  %-8s n=%-5d global-flagged=%-4d depth-aware-flagged=%-4d differ=%d\n", featureName(lab), n, g, da,
                  differ);
    }
  }
}

// All source datums (contour vertices + soundings) in grid coordinates — for slope-INDEPENDENT measure
// of support: face proximity to real data (cross-contour distance = 1/slope doesn't follow regulation,
// so edge size is a poor measure; distance to datum is good).
std::vector<Point> collectDatums(const SparseChart &chart)
{
  std::vector<Point> d;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      d.push_back(s.a);
      d.push_back(s.b);
    }
  }
  for (const Sounding &s : chart.soundings)
  {
    d.push_back(s.pos);
  }
  return d;
}

double nearestDatumM(const std::vector<Point> &datums, Point c, const Quantizer &quant)
{
  double best = 1e300;
  for (const Point &p : datums)
  {
    best =
        std::min(best, strip_detail::worldLen(quant, static_cast<double>(p.x - c.x), static_cast<double>(p.y - c.y)));
  }
  return datums.empty() ? 0.0 : best;
}

// Verify author's correction: is a large cross-slope edge a gentle slope (data nearby) or a gap (no data)?
// For each feature label, compare distance-to-datum for small- vs large-edge halves. If
// it doesn't grow for large ones — size pulls slope, not gap (so measure by datum-distance, not edge).
void printDatumDistVsSize(const Stage4Mesh &mesh, const std::vector<BathyFeature> &labels)
{
  const std::vector<Point> datums = collectDatums(mesh.chart);
  std::printf("feature face dist-to-nearest-datum (m) by edge-size half [slope-vs-gap test, datums=%zu]:\n",
              datums.size());
  for (const BathyFeature lab : {BathyFeature::Channel, BathyFeature::Ridge, BathyFeature::Bank, BathyFeature::Pit})
  {
    std::vector<double> edge, dist;
    for (int f = 0; f < static_cast<int>(labels.size()); ++f)
    {
      if (labels[static_cast<std::size_t>(f)] == lab)
      {
        edge.push_back(strip_detail::faceMeanEdgeM(mesh.tin, f, mesh.quant));
        dist.push_back(nearestDatumM(datums, faceCentroidGrid(mesh, f), mesh.quant));
      }
    }
    if (edge.empty())
    {
      continue;
    }
    const double emed = quantile(edge, 0.5);
    std::vector<double> small, big;
    for (std::size_t k = 0; k < edge.size(); ++k)
    {
      (edge[k] > emed ? big : small).push_back(dist[k]);
    }
    std::printf("  %-8s n=%-5zu medEdge=%-6.0fm  small-edge medDist=%-6.0f  large-edge medDist=%-6.0f\n",
                featureName(lab), edge.size(), emed, quantile(small, 0.5), quantile(big, 0.5));
  }
}

// Vertical bracketing gap for depth d: interval between neighboring SOURCE contour levels
// spanning d (slope-INDEPENDENT — about depth, not horizontal). -1 = beyond contours
// (extrapolation, no support). This is our bracket-invariant as a measure of vertical support.
double bracketGap(const std::vector<double> &lv, double d)
{
  if (lv.empty() || d < lv.front() || d > lv.back())
  {
    return -1.0;
  }
  for (std::size_t i = 1; i < lv.size(); ++i)
  {
    if (d <= lv[i])
    {
      return lv[i] - lv[i - 1];
    }
  }
  return -1.0;
}

void printBracketSupport(const Stage4Mesh &mesh, const std::vector<BathyFeature> &labels)
{
  const std::vector<double> lv = chartLevelsUnique(mesh.chart);
  std::printf("source contour levels (m): ");
  for (const double l : lv)
  {
    std::printf("%.0f ", l);
  }
  std::printf("\n  inter-contour gaps (m): ");
  for (std::size_t i = 1; i < lv.size(); ++i)
  {
    std::printf("%.0f ", lv[i] - lv[i - 1]);
  }
  std::printf("\nfeature VERTICAL support (slope-independent) — bracketing source-contour gap:\n");
  for (const BathyFeature lab : {BathyFeature::Channel, BathyFeature::Ridge, BathyFeature::Bank, BathyFeature::Pit})
  {
    std::vector<double> gaps;
    int n = 0, unbr = 0;
    for (int f = 0; f < static_cast<int>(labels.size()); ++f)
    {
      if (labels[static_cast<std::size_t>(f)] != lab)
      {
        continue;
      }
      ++n;
      const double g = bracketGap(lv, faceDepthMean(mesh, f));
      if (g < 0.0)
      {
        ++unbr;
      }
      else
      {
        gaps.push_back(g);
      }
    }
    if (n)
    {
      std::printf("  %-8s n=%-5d medBracketGap=%-6.0fm  unbracketed(extrapolated)=%d%%\n", featureName(lab), n,
                  quantile(gaps, 0.5), 100 * unbr / n);
    }
  }
}

void runDensity(const Stage4Mesh &mesh)
{
  // 137: density readouts are world metres per axis — contour segments and datum distances are
  // direction-dependent, and a face's mean edge is the mean of its three per-axis world edge lengths.
  printSegLenByLevel(contourDensity(mesh.chart, mesh.quant));
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  printLabelSizeDepth(mesh, labels);
  printDepthBandMix(mesh, labels);
  printAnomalyReframe(mesh, labels, contourDensity(mesh.chart, mesh.quant));
  printDatumDistVsSize(mesh, labels);
  printBracketSupport(mesh, labels);
}

} // namespace

namespace
{

// Minimum interior angle of face (degrees) from three vertices — local sliver detector (tool-only,
// to avoid exporting private faceMinAngleDeg from surface_diag).
double triMinAngleDeg(const Point &a, const Point &b, const Point &c)
{
  const double lab = std::hypot(static_cast<double>(b.x - a.x), static_cast<double>(b.y - a.y));
  const double lbc = std::hypot(static_cast<double>(c.x - b.x), static_cast<double>(c.y - b.y));
  const double lca = std::hypot(static_cast<double>(a.x - c.x), static_cast<double>(a.y - c.y));
  const auto angle = [](double opp, double s1, double s2)
  {
    if (s1 < 1e-9 || s2 < 1e-9)
    {
      return 0.0;
    }
    const double cosv = std::max(-1.0, std::min(1.0, (s1 * s1 + s2 * s2 - opp * opp) / (2.0 * s1 * s2)));
    return std::acos(cosv) * kDeg;
  };
  return std::min({angle(lbc, lab, lca), angle(lca, lab, lbc), angle(lab, lbc, lca)});
}

// Faces the probe patch actually covers (Grids::faces) that are slivers by kSliverMinAngle — feeds
// Report::sliverFaces/patchFaces for the summary line (#103 "sliver visibility"). Reuses triMinAngleDeg,
// the same test edgeDihedral already skips on, instead of a second angle formula.
std::pair<int, int> patchSliverCount(const Stage4Mesh &mesh, const std::vector<int> &faces)
{
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  int sliver = 0;
  for (int f : faces)
  {
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    sliver += triMinAngleDeg(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                             v[static_cast<std::size_t>(t.c)]) < kSliverMinAngle;
  }
  return {sliver, static_cast<int>(faces.size())};
}

// Feature support criteria (pass as batch to avoid parameter proliferation). levels/maxGap —
// bracket by source contours; soundingRadius (>0) enables fallback by sounding density when
// contours absent (levels empty).
struct Support
{
  const std::vector<double> &levels;
  double maxGap;
  double soundingRadius;
};

// Typical spacing of ORIGINAL soundings (grid): median nearest-neighbor distances. Reference for data density —
// NOT mesh edge (densify fills points within features and underestimates it). O(n²), but only for
// sounding-only charts (small). 0 if soundings < 2.
double medianSoundingSpacingGrid(const SparseChart &chart)
{
  const std::vector<Sounding> &snd = chart.soundings;
  std::vector<double> nn;
  for (std::size_t i = 0; i < snd.size(); ++i)
  {
    double best = -1.0;
    for (std::size_t j = 0; j < snd.size(); ++j)
    {
      if (i == j)
      {
        continue;
      }
      const double dx = static_cast<double>(snd[i].pos.x - snd[j].pos.x);
      const double dy = static_cast<double>(snd[i].pos.y - snd[j].pos.y);
      best = (best < 0.0) ? dx * dx + dy * dy : std::min(best, dx * dx + dy * dy);
    }
    if (best >= 0.0)
    {
      nn.push_back(std::sqrt(best));
    }
  }
  return nn.empty() ? 0.0 : quantile(nn, 0.5);
}

// Sounding-only fallback: real sounding within radius (grid) from face centroid — feature sits on
// data, not in interpolated gap (Tobler 1987 / S-44, see kSoundingSupportFactor).
bool soundingSupported(const Stage4Mesh &mesh, int f, double radius)
{
  if (radius <= 0.0 || mesh.chart.soundings.empty())
  {
    return false;
  }
  const Point c = faceCentroidGrid(mesh, f);
  const double r2 = radius * radius;
  for (const Sounding &s : mesh.chart.soundings)
  {
    const double dx = static_cast<double>(s.pos.x - c.x);
    const double dy = static_cast<double>(s.pos.y - c.y);
    if (dx * dx + dy * dy <= r2)
    {
      return true;
    }
  }
  return false;
}

// Channel/Ridge face "supported" by data via SLOPE-INDEPENDENT signs: not sliver AND EITHER vertically
// bracketed by source contours (interval ≤ maxGap) OR — without contours — sits on soundings
// (soundingSupported). Edge size as bracket NOT used: cross-contour distance = 1/slope, not
// data measure (test --density, negative result). Source: S-44, bracket-invariant leadline, Tobler 1987.
bool featureSupported(const Stage4Mesh &mesh, int f, const Support &sup)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  if (triMinAngleDeg(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                     v[static_cast<std::size_t>(t.c)]) < kSliverMinAngle)
  {
    return false;
  }
  if (sup.levels.size() < 2) // <2 levels can't bracket (need ≥2 neighbors) -> support by sounding density
  {
    return soundingSupported(mesh, f, sup.soundingRadius);
  }
  const double g = bracketGap(sup.levels, faceDepthMean(mesh, f));
  return g >= 0.0 && g <= sup.maxGap;
}

} // namespace

// Pit/Bank — point features (Wood 1996), caught by POINT detector — Morse critical points
// (classifyCritical, Peucker & Douglas 1975), NOT corridor (areal probe structurally blind to pits: marks
// Pit ~0 faces, while Morse finds dozens — census check 2026-06-26). elevation=−depth: Morse Pit =
// local maximum of depth (pit bottom); Peak = local minimum (bank crest). Vertex-based, dedup by index.
void writePointsCsv(const std::string &dir, const Stage4Mesh &mesh)
{
  std::map<int, BathyFeature> pts;
  for (const CriticalPoint &c : classifyCritical(mesh.tin, mesh.dcel))
  {
    if (c.kind == CriticalKind::Pit)
    {
      pts[c.vertex] = BathyFeature::Pit;
    }
    else if (c.kind == CriticalKind::Peak)
    {
      pts[c.vertex] = BathyFeature::Bank;
    }
  }
  std::FILE *f = std::fopen((dir + "/points.csv").c_str(), "w");
  if (!f)
  {
    return;
  }
  std::fprintf(f, "x,y,label\n");
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  for (const std::pair<const int, BathyFeature> &kv : pts)
  {
    const Point p = v[static_cast<std::size_t>(kv.first)];
    std::fprintf(f, "%.2f,%.2f,%s\n", mesh.quant.toWorldX(p.x), mesh.quant.toWorldY(p.y), featureName(kv.second));
  }
  std::fclose(f);
  std::printf("wrote %s/points.csv (%zu pit/bank vertices)\n", dir.c_str(), pts.size());
}

namespace
{

// Channel/ridge DIRECTLY from source isobath geometry (rule of V's, depth-inverted for bathymetry):
// where contour BENDS, concave side toward DEEP = channel (trough), toward SHALLOW = ridge (shoal/spur).
// Slope-independent (pure contour planform + depth side), data-direct (source, not interpolation).
struct Crenulation
{
  Point gv;        // grid vertex of bend
  double level;    // isobath level (m)
  double angleDeg; // exterior bend angle (sharpness)
  bool channel;    // true=channel (concave to deep), false=ridge
  double dCc, dCx; // depth on CONCAVE / CONVEX side (for consistency check)
};

// TIN depth at a world-metre offset along world-unit normal (nx,ny) from contour vertex; nullopt off-mesh.
std::optional<double> sideDepthWorld(const Stage4Mesh &mesh, Point v, double nx, double ny, double distM)
{
  const Point p{v.x + static_cast<std::int64_t>(std::llround(nx * distM * mesh.quant.scaleX())),
                v.y + static_cast<std::int64_t>(std::llround(ny * distM * mesh.quant.scaleY()))};
  return sampleDepth(mesh.tin, mesh.dcel, p, 0);
}

std::vector<Crenulation> detectCrenulations(const Stage4Mesh &mesh)
{
  std::vector<Crenulation> out;
  const Quantizer &q = mesh.quant;
  for (const Contour &c : mesh.chart.contours)
  {
    std::map<std::pair<std::int64_t, std::int64_t>, std::vector<Point>> adj;
    for (const Segment &s : c.segments)
    {
      adj[{s.a.x, s.a.y}].push_back(s.b);
      adj[{s.b.x, s.b.y}].push_back(s.a);
    }
    for (const std::pair<const std::pair<std::int64_t, std::int64_t>, std::vector<Point>> &kv : adj)
    {
      if (kv.second.size() != 2) // only regular degree-2 vertices (not junctions/branches)
      {
        continue;
      }
      const Point v{kv.first.first, kv.first.second};
      const Point a = kv.second[0], b = kv.second[1];
      const int s = orient2d(a, v, b); // EXACT bend sign: >0 left turn -> concave left
      if (s == 0)
      {
        continue;
      }
      const double e1x = static_cast<double>(v.x - a.x), e1y = static_cast<double>(v.y - a.y);
      const double e2x = static_cast<double>(b.x - v.x), e2y = static_cast<double>(b.y - v.y);
      if (std::hypot(e1x, e1y) < 1.0 || std::hypot(e2x, e2y) < 1.0)
      {
        continue;
      }
      const double e1xw = e1x / q.scaleX(), e1yw = e1y / q.scaleY();
      const double e2xw = e2x / q.scaleX(), e2yw = e2y / q.scaleY();
      const double l1 = std::hypot(e1xw, e1yw), l2 = std::hypot(e2xw, e2yw);
      const double cosTurn = std::max(-1.0, std::min(1.0, (e1xw * e2xw + e1yw * e2yw) / (l1 * l2)));
      const double turnRad = std::acos(cosTurn);              // [0,pi]: 0=straight, large=sharp bend
      const double relevance = turnRad * l1 * l2 / (l1 + l2); // DCE relevance (m)
      if (relevance < kCrenRelevance)
      {
        continue;
      }
      const double tx = static_cast<double>(b.x - a.x), ty = static_cast<double>(b.y - a.y);
      if (std::hypot(tx, ty) < 1.0)
      {
        continue;
      }
      const double txw = tx / q.scaleX(), tyw = ty / q.scaleY();
      const double tlw = std::hypot(txw, tyw);
      const double nlx = -tyw / tlw, nly = txw / tlw; // world left normal (orient2d>0 side)
      const double h = kCrenStep * 0.5 * (l1 + l2);
      const std::optional<double> dL = sideDepthWorld(mesh, v, nlx, nly, h);
      const std::optional<double> dR = sideDepthWorld(mesh, v, -nlx, -nly, h);
      if (!dL || !dR || (*dL - c.level) * (*dR - c.level) >= 0.0)
      {
        continue; // no data / no clean level crossing (transit/noise) -> skip
      }
      const double dCc = (s > 0) ? *dL : *dR;                           // concave side
      const double dCx = (s > 0) ? *dR : *dL;                           // convex
      out.push_back({v, c.level, turnRad * kDeg, dCc > dCx, dCc, dCx}); // concave deeper -> channel
    }
  }
  return out;
}

void writeCrenulationsCsv(const std::string &dir, const Stage4Mesh &mesh, const std::vector<Crenulation> &crens)
{
  makeDirs(dir);
  std::FILE *f = std::fopen((dir + "/crenulations.csv").c_str(), "w");
  if (!f)
  {
    return;
  }
  std::fprintf(f, "x,y,type,level,angle\n");
  for (const Crenulation &c : crens)
  {
    std::fprintf(f, "%.2f,%.2f,%s,%.1f,%.1f\n", mesh.quant.toWorldX(c.gv.x), mesh.quant.toWorldY(c.gv.y),
                 c.channel ? "Channel" : "Ridge", c.level, c.angleDeg);
  }
  std::fclose(f);
}

// Detect + cross-check with corridor: do crenulations land on faces of same label (channel↔Channel/Pit,
// ridge↔Ridge/Bank)? High agreement => two independent signals (contour geometry and probe surface) converge.
void runCrenulation(const Stage4Mesh &mesh, const std::string &dir)
{
  const std::vector<Crenulation> crens = detectCrenulations(mesh);
  int nCh = 0, nRi = 0;
  for (const Crenulation &c : crens)
  {
    c.channel ? ++nCh : ++nRi;
  }
  std::printf("crenulations (DCE relevance>=%.1fm): channel=%d ridge=%d  (%zu contour levels; all straddle level)\n",
              kCrenRelevance, nCh, nRi, mesh.chart.contours.size());
  std::printf("hand-check (channel => concaveDepth>level>convexDepth; ridge => convex deeper):\n");
  int shown = 0;
  for (const Crenulation &c : crens)
  {
    if (shown++ >= 6)
    {
      break;
    }
    std::printf("  %-7s @world(%.0f,%.0f) level=%.0f bend=%.0f° concaveDepth=%.1f convexDepth=%.1f\n",
                c.channel ? "Channel" : "Ridge", mesh.quant.toWorldX(c.gv.x), mesh.quant.toWorldY(c.gv.y), c.level,
                c.angleDeg, c.dCc, c.dCx);
  }
  if (!dir.empty())
  {
    writeCrenulationsCsv(dir, mesh, crens);
    std::printf("wrote %s/crenulations.csv\n", dir.c_str());
  }
}

// Contour skeleton (medial axis between isobaths, 083): cross-contour structure bypassing single-contour meandering.
// Step 1 — count raw material (contourSkeleton → prune → polylines) and output for inspection,
// before typing channel/ridge. Parameters scaled to median contour segment.
// Type medial axis segment via PERPENDICULAR depth test along CORRECT locus (corridor center,
// not single contour). Medial deeper than both perpendicular sides = trough bottom (channel); shallower = ridge; else
// transitional slope. Shoreline meander filtered: its axis runs ALONG between contours → sides straddle → transit.
const char *typeAxisSegment(const Stage4Mesh &mesh, const AxisSegment &s)
{
  const Point m{(s.a.x + s.b.x) / 2, (s.a.y + s.b.y) / 2};
  const double dx = static_cast<double>(s.b.x - s.a.x), dy = static_cast<double>(s.b.y - s.a.y);
  const double dl = std::hypot(dx, dy);
  if (dl < 1.0)
  {
    return "transit";
  }
  const double nx = -dy / dl, ny = dx / dl;
  const double h = s.face >= 0 ? faceMeanEdge(mesh.tin, s.face) : dl;
  const Point pl{m.x + static_cast<std::int64_t>(std::llround(nx * h)),
                 m.y + static_cast<std::int64_t>(std::llround(ny * h))};
  const Point pr{m.x - static_cast<std::int64_t>(std::llround(nx * h)),
                 m.y - static_cast<std::int64_t>(std::llround(ny * h))};
  const std::optional<double> dm = sampleDepth(mesh.tin, mesh.dcel, m, s.face >= 0 ? s.face : 0);
  const std::optional<double> dL = sampleDepth(mesh.tin, mesh.dcel, pl, 0);
  const std::optional<double> dR = sampleDepth(mesh.tin, mesh.dcel, pr, 0);
  if (!dm || !dL || !dR)
  {
    return "transit";
  }
  if (*dm > *dL && *dm > *dR)
  {
    return "Channel"; // medial deeper than both sides = trough bottom
  }
  if (*dm < *dL && *dm < *dR)
  {
    return "Ridge"; // shallower than both = ridge
  }
  return "transit";
}

void runSkeleton(const Stage4Mesh &mesh, const std::string &dir)
{
  std::vector<double> seglen;
  for (const Contour &c : mesh.chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      seglen.push_back(std::hypot(static_cast<double>(s.b.x - s.a.x), static_cast<double>(s.b.y - s.a.y)));
    }
  }
  std::sort(seglen.begin(), seglen.end());
  const double med = seglen.empty() ? 50.0 : seglen[seglen.size() / 2];
  const std::vector<AxisSegment> segs = pruneSkeletonComponents(contourSkeleton(mesh.tin, mesh.dcel), 4.0 * med);
  std::vector<std::string> types(segs.size());
  int nCh = 0, nRi = 0, nTr = 0;
  for (std::size_t i = 0; i < segs.size(); ++i)
  {
    types[i] = typeAxisSegment(mesh, segs[i]);
    nCh += types[i] == "Channel";
    nRi += types[i] == "Ridge";
    nTr += types[i] == "transit";
  }
  std::printf("skeleton: %zu axis segs -> channel=%d ridge=%d transit=%d (medChord=%.0f grid)\n", segs.size(), nCh, nRi,
              nTr, med);
  // Cross-check with corridor: does typed axis land on face of same label? Two INDEPENDENT methods
  // (contour medial vs surface probe) — high agreement = signal reliable.
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  int agree = 0, tot = 0;
  for (std::size_t i = 0; i < segs.size(); ++i)
  {
    if (types[i] == "transit")
    {
      continue;
    }
    const Point m{(segs[i].a.x + segs[i].b.x) / 2, (segs[i].a.y + segs[i].b.y) / 2};
    const int f = locateFace(mesh.dcel, m, segs[i].face >= 0 ? segs[i].face : 0);
    if (f < 0)
    {
      continue;
    }
    ++tot;
    const BathyFeature lb = labels[static_cast<std::size_t>(f)];
    const bool isCh = lb == BathyFeature::Channel || lb == BathyFeature::Pit;
    const bool isRi = lb == BathyFeature::Ridge || lb == BathyFeature::Bank;
    agree += (types[i] == "Channel" && isCh) || (types[i] == "Ridge" && isRi);
  }
  std::printf("cross-check vs corridor: %d/%d typed axis-segs land on matching label (%.0f%%)\n", agree, tot,
              100.0 * agree / std::max(1, tot));
  if (dir.empty())
  {
    return;
  }
  makeDirs(dir);
  std::FILE *f = std::fopen((dir + "/skeleton.csv").c_str(), "w");
  if (!f)
  {
    return;
  }
  std::fprintf(f, "ax,ay,bx,by,type\n");
  for (std::size_t i = 0; i < segs.size(); ++i)
  {
    std::fprintf(f, "%.2f,%.2f,%.2f,%.2f,%s\n", mesh.quant.toWorldX(segs[i].a.x), mesh.quant.toWorldY(segs[i].a.y),
                 mesh.quant.toWorldX(segs[i].b.x), mesh.quant.toWorldY(segs[i].b.y), types[i].c_str());
  }
  std::fclose(f);
  std::printf("wrote %s/skeleton.csv\n", dir.c_str());
}

} // namespace

// Gather support criteria from chart. levels counted by caller (Support holds reference to them — return
// Support safely only while passed levels is alive). Without contours soundingRadius>0 enables
// density-fallback (kSoundingSupportFactor × typical sounding step); with contours — bracket by maxGap.
Support makeSupport(const Stage4Mesh &mesh, const std::vector<double> &levels)
{
  std::vector<double> gaps;
  for (std::size_t i = 1; i < levels.size(); ++i)
  {
    gaps.push_back(levels[i] - levels[i - 1]);
  }
  const double maxGap = kGapFactor * quantile(gaps, 0.5);
  const double soundingRadius =
      levels.size() < 2 ? kSoundingSupportFactor * medianSoundingSpacingGrid(mesh.chart) : 0.0;
  return Support{levels, maxGap, soundingRadius};
}

// Top-down map dump: faces (Slope/Flat + supported Channel/Ridge fills) + points (Pit/Bank vertices).
// Channel/Ridge "supported" by the slope-independent bracket test (or sounding density when no contours).
void writeMapDump(const std::string &dir, const Stage4Mesh &mesh)
{
  makeDirs(dir);
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  const std::vector<double> levels = chartLevelsUnique(mesh.chart);
  const Support sup = makeSupport(mesh, levels);
  std::vector<std::string> labelStrs;
  std::vector<bool> supportedFlags;
  labelStrs.reserve(labels.size());
  supportedFlags.reserve(labels.size());
  for (std::size_t i = 0; i < labels.size(); ++i)
  {
    labelStrs.push_back(featureName(labels[i]));
    supportedFlags.push_back(featureSupported(mesh, static_cast<int>(i), sup));
  }
  writeFacesCsv(dir, mesh, labelStrs, supportedFlags); // shared writer (validate/faces_csv.h, #110/#103)
  writePointsCsv(dir, mesh);
}

// #5b — feature support census: uncertain as fraction OF ALL faces + absolute feature count, slivers separate,
// and what it rests on (contour-bracket vs sounding density). Thus near-featureless chart stops reading
// as "100% uncertain" (tiny denominator from #5-report) — honest picture in tool, not scratch.
void printSupportCensus(const Stage4Mesh &mesh, const std::vector<BathyFeature> &labels)
{
  const std::vector<double> levels = chartLevelsUnique(mesh.chart);
  const Support sup = makeSupport(mesh, levels);
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  int feat = 0, supported = 0, sliver = 0;
  for (int f = 0; f < static_cast<int>(labels.size()); ++f)
  {
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    if (triMinAngleDeg(v[t.a], v[t.b], v[t.c]) < kSliverMinAngle)
    {
      ++sliver;
    }
    const BathyFeature lab = labels[static_cast<std::size_t>(f)];
    if (lab == BathyFeature::Channel || lab == BathyFeature::Ridge)
    {
      ++feat;
      supported += featureSupported(mesh, f, sup) ? 1 : 0;
    }
  }
  const int total = std::max(1, static_cast<int>(labels.size()));
  std::printf("support: features(ch+ri)=%d supported=%d uncertain=%d (%.1f%% of all faces) slivers=%d (%.1f%%) "
              "basis=%s\n",
              feat, supported, feat - supported, 100.0 * (feat - supported) / total, sliver, 100.0 * sliver / total,
              levels.size() < 2 ? "sounding-density" : "contour-bracket");
}

Stage4Mesh buildMesh(const Args &args)
{
  if (!args.chart.empty())
  {
    return buildMeshFromChart(readChart(args.chart));
  }
  return buildStage4Mesh(sampleSeabed(SeabedParams{}, GridSpec{201, 201, 0.0, 0.0, 5.0, 5.0}));
}

// Single-point probe: locate the face, dump the 4 raw layers + summary, write CSV artifacts.
int runPointProbe(const Stage4Mesh &mesh, const WallField &wf, const Args &args)
{
  const Point center = mesh.quant.toGrid(args.wx, args.wy);
  const int face = locateFace(mesh.dcel, center, 0);
  std::printf("=== probe at world (%.1f, %.1f) -> grid (%lld, %lld) ===\n", args.wx, args.wy,
              static_cast<long long>(center.x), static_cast<long long>(center.y));
  if (face < 0)
  {
    std::printf("point is outside the mesh — no face located\n");
    return 0;
  }
  ProbeResult pr = buildProbe(mesh, wf, args, center, face);
  const std::pair<int, int> sliv = patchSliverCount(mesh, pr.g.faces);
  pr.r.sliverFaces = sliv.first;
  pr.r.patchFaces = sliv.second;
  const std::optional<double> zc = sampleDepth(mesh.tin, mesh.dcel, center, face);
  printSummary(pr, zc ? *zc : 0.0);
  const std::string dir = probeDir(args);
  writeArtifacts(dir, mesh, wf, pr);
  std::printf("files: %s/{grid,normals,edges,sections}.csv\n", dir.c_str());
  return 0;
}

int main(int argc, char **argv)
{
  const Args args = parseArgs(argc, argv);
  if (!args.ok)
  {
    std::fprintf(stderr, "usage: inspect_at (--at-world <x> <y> | --feedback <file> | --census) [--chart <path>] "
                         "[--run-id <id>]\n");
    return 2;
  }
  const Stage4Mesh mesh = buildMesh(args);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  if (!args.mapdump.empty())
  {
    writeMapDump(args.mapdump, mesh);
    return 0;
  }
  if (args.census)
  {
    std::printf("=== census: %s ===\n", args.chart.empty() ? "(synthetic)" : args.chart.c_str());
    runCensus(mesh);
    return 0;
  }
  if (args.density)
  {
    std::printf("=== density vs corridors: %s ===\n", args.chart.empty() ? "(synthetic)" : args.chart.c_str());
    runDensity(mesh);
    return 0;
  }
  if (!args.crenulation.empty())
  {
    std::printf("=== contour crenulation (rule of V's): %s ===\n",
                args.chart.empty() ? "(synthetic)" : args.chart.c_str());
    runCrenulation(mesh, args.crenulation);
    return 0;
  }
  if (!args.skeleton.empty())
  {
    std::printf("=== contour skeleton / medial axis (083): %s ===\n",
                args.chart.empty() ? "(synthetic)" : args.chart.c_str());
    runSkeleton(mesh, args.skeleton);
    return 0;
  }
  return runPointProbe(mesh, wf, args);
}
