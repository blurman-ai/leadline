// Agent section probe (#103): emit RAW local seabed data around a world point so the agent judges the
// classification himself. The author shift-clicks the suspicious spot in /view (world x,y in the prompt /
// feedback.json), then runs:
//   ./inspect_at --at-world <x> <y> [--run-id <id>]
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
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "contour_extract.h"
#include "contour_tin.h"
#include "geomorph/channel_init.h"
#include "geomorph/corridor.h"
#include "geomorph/feature_label.h"
#include "geomorph/flow_accum.h"
#include "geomorph/thalweg.h"
#include "interpolate/sample.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"
#include "validate/label_components.h"
#include "validate/section_probe.h"
#include "validate/surface_diag.h"

using namespace leadline;

namespace
{

constexpr int kGridN = 10;                 // 10x10 samples (task #103)
constexpr double kDeg = 57.29577951308232; // 180/pi
constexpr double kSliverMinAngle = 5.0;    // dihedral skipped below this min-angle (matches surfaceDiagnostics)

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

double gridToWorldX(const Quantizer &q, double gx) { return q.originX() + gx / q.scale(); }
double gridToWorldY(const Quantizer &q, double gy) { return q.originY() + gy / q.scale(); }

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
  const double step = (p.side / q.scale()) / (kFine - 1);
  TruthField field(GridSpec{kFine, kFine, x0, y0, step, step});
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
  return labels;
}

// --- orchestration helpers (keep main small) ---

struct Args
{
  double wx = 0.0, wy = 0.0;
  std::string runId = "synth";
  std::string chart;   // real ENC .chart path; empty -> synthetic analytic seabed
  std::string mapdump; // dir to dump faces.csv (per-face world triangle + classifier label) for a top-down map
  bool census = false;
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
  double wx, wy, scale;
  ProbeRegion reg;
  const char *claimed;
  LabelComponent comp;
  PatchStats ps;
  EdgeStats es;
  CorridorProbe cor; // raw closure numbers behind the CLAIMED label (#103: see WHY, not trust the enum)
};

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

// Сырьё за CLAIMED: знаковая кривизна, центр, профиль closure-drop в 8 направлениях (drop>0 =
// «закрывается» в эту сторону) + агрегаты closureStats: сколько противоположных пар замкнуто и
// насколько изотропно замыкание (aniso=min/max). Все пары замкнуты и aniso высок => яма/банка;
// есть открытая пара / aniso низок => канал/гребень. Это и есть дискриминатор формы, видимый числами.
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
  const double sc = r.scale;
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
  const double sc = r.scale;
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
                mesh.quant.scale(),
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

void runCensus(const Stage4Mesh &mesh)
{
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  printHistogram(labels);
  for (const BathyFeature f : {BathyFeature::Channel, BathyFeature::Pit, BathyFeature::Bank, BathyFeature::Ridge})
  {
    sampleLabel(mesh, labels, f);
  }
  printOtherClassifiers(mesh);
}

// Dump every TIN face as a world-space triangle + its classifier label, for a top-down chart map.
void writeFacesCsv(const std::string &dir, const Stage4Mesh &mesh)
{
  makeDirs(dir);
  const std::vector<BathyFeature> labels = classifyAll(mesh);
  std::FILE *f = std::fopen((dir + "/faces.csv").c_str(), "w");
  if (!f)
  {
    return;
  }
  std::fprintf(f, "ax,ay,bx,by,cx,cy,label\n");
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  for (int i = 0; i < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++i)
  {
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(i)];
    std::fprintf(f, "%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%s\n", mesh.quant.toWorldX(v[t.a].x), mesh.quant.toWorldY(v[t.a].y),
                 mesh.quant.toWorldX(v[t.b].x), mesh.quant.toWorldY(v[t.b].y), mesh.quant.toWorldX(v[t.c].x),
                 mesh.quant.toWorldY(v[t.c].y), featureName(labels[static_cast<std::size_t>(i)]));
  }
  std::fclose(f);
  std::printf("wrote %s/faces.csv (%zu faces)\n", dir.c_str(), mesh.tin.ct.mesh.triangles.size());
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
  const ProbeResult pr = buildProbe(mesh, wf, args, center, face);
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
    std::fprintf(stderr, "usage: inspect_at (--at-world <x> <y> | --census) [--chart <path>] [--run-id <id>]\n");
    return 2;
  }
  const Stage4Mesh mesh = buildMesh(args);
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  if (!args.mapdump.empty())
  {
    writeFacesCsv(args.mapdump, mesh);
    return 0;
  }
  if (args.census)
  {
    std::printf("=== census: %s ===\n", args.chart.empty() ? "(synthetic)" : args.chart.c_str());
    runCensus(mesh);
    return 0;
  }
  return runPointProbe(mesh, wf, args);
}
