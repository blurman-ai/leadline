// PATCH LAB (elastic-kinks, backlog/glm/elastic_kinks): crop a small patch from a real chart or
// the curvy analytic scene, and measure it with text eyes:
//   ENERGY  - 2D edge-kink tension tau(e) = |z_B - z_A| * phi(e) / d_e across FREE interior edges,
//             phi(e) = 1 - (g1.g2)/(|g1||g2| + eps^2), gradients in WORLD metres (per-axis quant).
//             phi ~ theta^2/2 is the quadratic bending term (sum theta^2/ds ~ int kappa^2 ds).
//             Constrained edges, wall edges and every face touching the crop boundary are FROZEN
//             (excluded) - a crop must not create kinks. Flat faces carry zero tension by
//             construction; flat_faces is the standing eye against plateau escapes.
//   ISO     - extracted-isobath fairness per level: mean/max turn, kinks > 30/45 deg, zig-zag
//             sign-change density over stitched polylines.
//   TRUTH   - grid-truth surface RMSE, Band-5 SOUNDG RMSE, or held-out rung plan deviation.
//   TAU     - top-k worst edges with distance to the nearest source contour corner.
//
// Usage:
//   patch_lab curvy [--wx X0 X1 --wy Y0 Y1] [flags]
//   patch_lab --chart PATH [--truth-chart PATH | --truth-grid PATH] [--wx X0 X1 --wy Y0 Y1] [flags]
// Flags: --strip (production opt-in strip path as the baseline), --holdout L, --eps S, --topk K,
//        --levels "L1,L2", --step M (holdout sampling step, m).
// All rows deterministic; repeated runs are byte-identical.
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "contour_generalize.h"
#include "contour_tin.h"
#include "densify.h"
#include "geomorph/feature_support.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/sample.h"
#include "interpolate/strip_refine.h"
#include "interpolate/strip_relax.h"
#include "land_mask.h"
#include "predicates.h"
#include "quantizer.h"
#include "stage4.h"
#include "tin_build.h"
#include "truth_field.h"
#include "validate/georef.h"
#include "validate/isobath_invariants.h"
#include "validate/strip_bench.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kFlatEps = 1e-9; // gradient magnitude (m/m) treated as exactly flat
constexpr double kCornerMinDeg = 45.0;
constexpr double kCornerM = 100.0; // KINK card: kinks farther than this from a source corner are unjustified

double deg(double rad) { return rad * 180.0 / kPi; }

struct Win
{
  double x0 = 0.0;
  double x1 = 0.0;
  double y0 = 0.0;
  double y1 = 0.0;
  bool have = false;
  [[nodiscard]] bool inside(double wx, double wy) const
  {
    return !have || (wx >= x0 && wx <= x1 && wy >= y0 && wy <= y1);
  }
};

struct LabArgs
{
  std::string scene; // "curvy" or "chart"
  std::string chartPath;
  std::string truthChartPath; // Band-5 SOUNDG truth (world positions)
  std::string truthGridPath;  // text TruthField (curvy / trench_80 class)
  Win win;
  double eps = 1e-6;    // flat-guard in gradient units (m per m)
  double holdout = 0.0; // hold out this level for the fidelity card
  double stepM = 10.0;  // holdout plan-deviation sampling step
  int topk = 12;        // tau cards to print
  bool strip = false;   // production opt-in strip path as the baseline
  double probeX = 0.0;  // --probe WX WY: sample the patch surface at this world point
  double probeY = 0.0;
  bool haveProbe = false;
  int ctK = 0; // --ct K: also march a K-lattice Clough-Tocher display surface (baseline)
  std::string levelsCsv;
  bool invariants = false; // --inv: print the #151 isobath invariant card
  std::string isoOut;      // --iso-out PATH: write the patch isobaths for the renderer gate
};

struct CornerSrc
{
  double wx = 0.0;
  double wy = 0.0;
  double deg = 0.0;
};

struct LabInput
{
  SparseChart chart;                                    // possibly thinned by --holdout
  SparseChart fullChart;                                // pre-holdout (corner source)
  TruthField truth{GridSpec{1, 1, 0.0, 0.0, 1.0, 1.0}}; // valid when truthGrid
  SparseChart truthChart;
  bool truthGrid = false;
  GeorefAffine truthToCoarse; // truth world -> patch-chart world (GEOREF; identity fallback)
  double holdout = 0.0;
  std::vector<Segment> refSegs; // held-out rung segments (thinned-chart grid == full-chart grid)
  Quantizer quant{1.0, 0.0, 0.0};
  std::vector<CornerSrc> corners;
};

// Cropped sub-TIN with the frozen/crop classification the energy needs (passive data carrier).
struct Patch
{
  Quantizer quant{1.0, 0.0, 0.0};
  std::vector<Point> verts; // patch-local integer vertices
  std::vector<double> z;    // depths (m), aligned with verts
  std::vector<Triangle> tris;
  std::vector<std::array<int, 3>> tE;    // face -> its 3 edge ids
  std::vector<int> eU, eV;               // edge endpoints (patch-local)
  std::vector<int> eF1, eF2;             // edge -> adjacent faces; eF2 < 0 = crop side
  std::vector<unsigned char> eCon;       // constrained edge (source chart)
  std::vector<unsigned char> eWall;      // wall edge (source chart)
  std::vector<unsigned char> fCrop;      // face touches the crop boundary -> frozen
  std::set<std::pair<int, int>> conSet;  // canonical constrained pairs (patch-local)
  std::set<std::pair<int, int>> wallSet; // canonical wall pairs (patch-local)
  int origCount = 0;                     // verts [0, origCount) = pinned source chart vertices
  std::vector<double> vLo, vHi;          // depth bracket per FREE vertex (strict inside)
  std::vector<double> vPrior;            // P1 height at insertion (tether target / fidelity anchor)
  std::vector<double> vTether;           // per-vertex prior weight (1/m^2; 0 = free)
  [[nodiscard]] TinField tin() const
  {
    return buildTinField(ConstrainedTriangulation{Triangulation{verts, tris}, {}}, z);
  }
};

// Built once per patch: the marchable/sampled view (TinField + Dcel) over the patch geometry.
struct PatchView
{
  TinField tin;
  Dcel dcel;
};

[[nodiscard]] PatchView buildView(const Patch &p)
{
  return PatchView{p.tin(), buildDcel(ConstrainedTriangulation{Triangulation{p.verts, p.tris}, {}})};
}

struct Grad2
{
  double gx = 0.0;
  double gy = 0.0;
  double mag = 0.0;
};

struct EdgeKink
{
  double tau = 0.0;  // |dz| * phi / d (the historical normalised tension)
  double tauU = 0.0; // |dz| * phi (unnormalised angular kink energy; the greedy-split objective)
  double phi = 0.0;
  double phiDeg = 0.0;
  double dz = 0.0;
  double dM = 0.0;
  int f1 = -1;
  int f2 = -1;
};

struct EnergyStats
{
  double total = 0.0;
  double totalU = 0.0;
  double maxTau = 0.0;
  double meanTau = 0.0;
  double p90Tau = 0.0;
  int edges = 0;  // counted (free, interior, non-frozen) edges
  int kinked = 0; // counted edges with tau > 0
  int flatFaces = 0;
  int slivers = 0;      // faces with min interior angle < 5 deg
  int microSlivers = 0; // faces with min interior angle < 1 deg (the Goodhart micro-sliver eye)
  int faces = 0;
};

struct IsoCard
{
  double level = 0.0;
  int comps = 0;
  int turns = 0;
  int kink30 = 0;
  int kink45 = 0;
  int zig = 0;
  double lenM = 0.0;
  double meanTurnDeg = 0.0;
  double maxTurnDeg = 0.0;
  double zigPer100 = 0.0;
};

void usage(const char *prog)
{
  std::fprintf(stderr,
               "usage: %s curvy [--wx X0 X1 --wy Y0 Y1] [--strip] [--holdout L] [--eps S] "
               "[--topk K] [--levels L1,L2]\n"
               "       %s --chart PATH [--truth-chart PATH | --truth-grid PATH] [same flags]\n",
               prog, prog);
}

// --- args ----------------------------------------------------------------------

bool parseWin(LabArgs &a, int argc, char **argv, int &i)
{
  const std::string arg = argv[i];
  if (arg != "--wx" && arg != "--wy")
  {
    return false;
  }
  if (i + 2 >= argc)
  {
    return false;
  }
  if (arg == "--wx")
  {
    a.win.x0 = std::atof(argv[++i]);
    a.win.x1 = std::atof(argv[++i]);
  }
  else
  {
    a.win.y0 = std::atof(argv[++i]);
    a.win.y1 = std::atof(argv[++i]);
  }
  a.win.have = true;
  return true;
}

bool parseFlag(LabArgs &a, const std::string &arg, int argc, char **argv, int &i)
{
  if (arg == "--truth-chart" && i + 1 < argc)
  {
    a.truthChartPath = argv[++i];
  }
  else if (arg == "--truth-grid" && i + 1 < argc)
  {
    a.truthGridPath = argv[++i];
  }
  else if (arg == "--holdout" && i + 1 < argc)
  {
    a.holdout = std::atof(argv[++i]);
  }
  else if (arg == "--eps" && i + 1 < argc)
  {
    a.eps = std::atof(argv[++i]);
  }
  else if (arg == "--topk" && i + 1 < argc)
  {
    a.topk = std::atoi(argv[++i]);
  }
  else if (arg == "--step" && i + 1 < argc)
  {
    a.stepM = std::atof(argv[++i]);
  }
  else if (arg == "--levels" && i + 1 < argc)
  {
    a.levelsCsv = argv[++i];
  }
  else if (arg == "--strip")
  {
    a.strip = true;
  }
  else if (arg == "--probe" && i + 2 < argc)
  {
    a.probeX = std::atof(argv[++i]);
    a.probeY = std::atof(argv[++i]);
    a.haveProbe = true;
  }
  else if (arg == "--ct" && i + 1 < argc)
  {
    a.ctK = std::atoi(argv[++i]);
  }
  else if (arg == "--inv")
  {
    a.invariants = true;
  }
  else if (arg == "--iso-out" && i + 1 < argc)
  {
    a.isoOut = argv[++i];
  }
  else
  {
    return false;
  }
  return true;
}

bool parseArgs(int argc, char **argv, LabArgs &a)
{
  if (argc < 2)
  {
    return false;
  }
  int i = 1;
  if (std::string(argv[i]) == "--chart" && i + 1 < argc)
  {
    a.scene = "chart";
    a.chartPath = argv[++i];
  }
  else if (std::string(argv[i]) == "curvy")
  {
    a.scene = "curvy";
  }
  else
  {
    return false;
  }
  for (++i; i < argc;)
  {
    if (parseWin(a, argc, argv, i))
    {
      ++i;
      continue;
    }
    if (!parseFlag(a, std::string(argv[i]), argc, argv, i))
    {
      return false;
    }
    ++i;
  }
  return true;
}

std::vector<double> parseLevels(const std::string &csv)
{
  std::vector<double> out;
  std::size_t pos = 0;
  while (pos < csv.size())
  {
    const std::size_t comma = csv.find(',', pos);
    out.push_back(std::atof(csv.substr(pos, comma - pos).c_str()));
    if (comma == std::string::npos)
    {
      break;
    }
    pos = comma + 1;
  }
  return out;
}

// --- scene loading -------------------------------------------------------------

// Direction change > kCornerMinDeg at a charted contour vertex shared by consecutive segments.
std::vector<CornerSrc> sourceCorners(const SparseChart &chart, const Quantizer &quant)
{
  std::vector<CornerSrc> out;
  for (const Contour &c : chart.contours)
  {
    for (std::size_t k = 0; k + 1 < c.segments.size(); ++k)
    {
      if (!(c.segments[k].b == c.segments[k + 1].a))
      {
        continue;
      }
      const double ax = quant.toWorldX(c.segments[k].a.x);
      const double ay = quant.toWorldY(c.segments[k].a.y);
      const double bx = quant.toWorldX(c.segments[k].b.x);
      const double by = quant.toWorldY(c.segments[k].b.y);
      const double cx = quant.toWorldX(c.segments[k + 1].b.x);
      const double cy = quant.toWorldY(c.segments[k + 1].b.y);
      const double a1 = std::atan2(cy - by, cx - bx);
      const double a2 = std::atan2(by - ay, bx - ax);
      double d = std::fabs(a1 - a2);
      d = d > kPi ? 2.0 * kPi - d : d;
      if (deg(d) > kCornerMinDeg)
      {
        out.push_back(CornerSrc{bx, by, deg(d)});
      }
    }
  }
  return out;
}

LabInput loadInput(const LabArgs &a)
{
  LabInput in;
  if (a.scene == "curvy")
  {
    const CurvyScene scene = buildCurvyScene();
    in.fullChart = scene.chart;
    in.truth = scene.truth;
    in.truthGrid = true;
  }
  else
  {
    in.fullChart = readChart(a.chartPath);
    if (!a.truthGridPath.empty())
    {
      in.truth = TruthField::readText(a.truthGridPath);
      in.truthGrid = true;
    }
  }
  if (!a.truthChartPath.empty())
  {
    in.truthChart = readChart(a.truthChartPath);
    ChartGeoref gCoarse;
    ChartGeoref gTruth;
    if (readChartGeoref(a.chartPath, gCoarse) && readChartGeoref(a.truthChartPath, gTruth))
    {
      // georefAffine(to=truth, from=coarse) maps COARSE world -> TRUTH world (georef.h); storing it,
      // truthSoundCard inverts it per sounding back into patch-chart world.
      in.truthToCoarse = georefAffine(gTruth, gCoarse);
    }
  }
  in.chart = in.fullChart;
  in.holdout = a.holdout;
  if (a.holdout > 0.0)
  {
    const HoldoutChart hc = holdOutLevel(in.fullChart, a.holdout);
    in.chart = hc.chart;
    in.refSegs = hc.referenceSegments;
  }
  in.quant = Quantizer(in.chart.scaleX, in.chart.scaleY, in.chart.originX, in.chart.originY);
  in.corners = sourceCorners(in.fullChart, in.quant);
  return in;
}

// --- variant -------------------------------------------------------------------

// Production opt-in strip path (#146 refine + #147 relax, ears-only default) on the full chart.
// Mirrors buildDensifiedMesh (strip_bench.cpp): same unresolved CdtInput for refine, and relax gets
// originalNodeCount so the Original prefix stays pinned.
Stage4Mesh buildStripMesh(const SparseChart &chart, const Quantizer &quant)
{
  const CdtInput in = cdtInputFromChart(chart);
  const Stage4Mesh base = buildMeshFromCdtInput(in, quant, chart);
  const StripRefineResult rr = stripRefine(base.tin, in, chart, StripRefineParams{});
  StripRelaxParams rp;
  rp.originalNodeCount = rr.originalNodeCount;
  const StripRelaxResult rl = stripRelax(rr.tin, rr.input, chart, rp);
  return buildMeshFromCdtInput(rl.input, quant, chart);
}

Stage4Mesh buildVariantMesh(const LabInput &in, const LabArgs &a)
{
  if (!a.strip)
  {
    return buildMeshFromChart(in.chart);
  }
  return buildStripMesh(in.chart, in.quant);
}

// --- patch crop ----------------------------------------------------------------

// Map old vertex idx to a patch-local index, appending verts/z exactly once per unique vertex.
int remapVert(Patch &p, std::map<int, int> &remap, const TinField &src, int idx)
{
  const auto it = remap.find(idx);
  if (it != remap.end())
  {
    return it->second;
  }
  const int next = static_cast<int>(remap.size());
  remap.emplace(idx, next);
  p.verts.push_back(src.ct.mesh.vertices[static_cast<std::size_t>(idx)]);
  p.z.push_back(src.depth[static_cast<std::size_t>(idx)]);
  return next;
}

int edgeId(std::map<std::pair<int, int>, int> &edgeOf, Patch &p, int u, int v, int face)
{
  const auto key = std::make_pair(std::min(u, v), std::max(u, v));
  const auto it = edgeOf.find(key);
  if (it != edgeOf.end())
  {
    p.eF2[static_cast<std::size_t>(it->second)] = face;
    return it->second;
  }
  const int id = static_cast<int>(p.eU.size());
  edgeOf.emplace(key, id);
  p.eU.push_back(u);
  p.eV.push_back(v);
  p.eF1.push_back(face);
  p.eF2.push_back(-1);
  p.eCon.push_back(0);
  p.eWall.push_back(0);
  return id;
}

// Rebuild the edge table + frozen flags from the triangle list. Flips preserve the triangulated
// REGION (its boundary), so this is the single source of truth after every mutation.
void rebuildEdges(Patch &p)
{
  p.eU.clear();
  p.eV.clear();
  p.eF1.clear();
  p.eF2.clear();
  p.eCon.clear();
  p.eWall.clear();
  p.tE.clear();
  p.fCrop.assign(p.tris.size(), 0);
  std::map<std::pair<int, int>, int> edgeOf;
  for (std::size_t f = 0; f < p.tris.size(); ++f)
  {
    const Triangle &t = p.tris[f];
    const int fid = static_cast<int>(f);
    const int e0 = edgeId(edgeOf, p, t.a, t.b, fid);
    const int e1 = edgeId(edgeOf, p, t.b, t.c, fid);
    const int e2 = edgeId(edgeOf, p, t.c, t.a, fid);
    p.tE.push_back({e0, e1, e2});
  }
  for (std::size_t e = 0; e < p.eU.size(); ++e)
  {
    const auto key = std::make_pair(std::min(p.eU[e], p.eV[e]), std::max(p.eU[e], p.eV[e]));
    const bool wall = p.wallSet.count(key) > 0;
    p.eWall[e] = wall ? 1 : 0;
    p.eCon[e] = (wall || p.conSet.count(key) > 0) ? 1 : 0; // walls are constrained too -> excluded
    if (p.eF2[e] < 0)
    {
      p.fCrop[static_cast<std::size_t>(p.eF1[e])] = 1;
    }
  }
}

Patch cropPatch(const Stage4Mesh &mesh, const Win &win)
{
  const TinField &tin = mesh.tin;
  const auto &trisAll = tin.ct.mesh.triangles;
  const auto &vertsAll = tin.ct.mesh.vertices;
  Patch p;
  p.quant = mesh.quant;
  std::vector<unsigned char> sel(trisAll.size(), 0);
  for (std::size_t f = 0; f < trisAll.size(); ++f)
  {
    const Triangle &t = trisAll[f];
    const bool a = win.inside(mesh.quant.toWorldX(vertsAll[static_cast<std::size_t>(t.a)].x),
                              mesh.quant.toWorldY(vertsAll[static_cast<std::size_t>(t.a)].y));
    const bool b = win.inside(mesh.quant.toWorldX(vertsAll[static_cast<std::size_t>(t.b)].x),
                              mesh.quant.toWorldY(vertsAll[static_cast<std::size_t>(t.b)].y));
    const bool c = win.inside(mesh.quant.toWorldX(vertsAll[static_cast<std::size_t>(t.c)].x),
                              mesh.quant.toWorldY(vertsAll[static_cast<std::size_t>(t.c)].y));
    sel[f] = (a && b && c) ? 1 : 0;
  }
  std::map<int, int> remap;
  for (std::size_t f = 0; f < trisAll.size(); ++f)
  {
    if (sel[f] == 0)
    {
      continue;
    }
    const Triangle &t = trisAll[f];
    const Triangle q{remapVert(p, remap, tin, t.a), remapVert(p, remap, tin, t.b), remapVert(p, remap, tin, t.c)};
    p.tris.push_back(q);
  }
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    const auto ru = remap.find(c.u);
    const auto rv = remap.find(c.v);
    if (ru == remap.end() || rv == remap.end())
    {
      continue;
    }
    (c.wall ? p.wallSet : p.conSet).emplace(std::min(ru->second, rv->second), std::max(ru->second, rv->second));
  }
  p.origCount = static_cast<int>(p.verts.size()); // every cropped vertex is a pinned chart datum
  // Bracket arrays are per-vertex (previously only inserted vertices were pushed, so indexing by
  // the global vertex id was out of bounds). Originals get a zero-width bracket = pinned.
  p.vPrior = p.z;
  p.vLo = p.z;
  p.vHi = p.z;
  p.vTether.assign(p.z.size(), 0.0);
  rebuildEdges(p);
  return p;
}

// --- physics -------------------------------------------------------------------

double wxAt(const Patch &p, int i) { return p.quant.toWorldX(p.verts[static_cast<std::size_t>(i)].x); }
double wyAt(const Patch &p, int i) { return p.quant.toWorldY(p.verts[static_cast<std::size_t>(i)].y); }

Grad2 faceGrad3(const Patch &p, int a, int b, int c)
{
  const double ax = wxAt(p, a), ay = wyAt(p, a);
  const double bx = wxAt(p, b), by = wyAt(p, b);
  const double cx = wxAt(p, c), cy = wyAt(p, c);
  const double ux = bx - ax, uy = by - ay, vx = cx - ax, vy = cy - ay;
  const double du = p.z[static_cast<std::size_t>(b)] - p.z[static_cast<std::size_t>(a)];
  const double dv = p.z[static_cast<std::size_t>(c)] - p.z[static_cast<std::size_t>(a)];
  const double det = ux * vy - uy * vx;
  if (det == 0.0)
  {
    return Grad2{};
  }
  const double gx = (du * vy - dv * uy) / det;
  const double gy = (ux * dv - vx * du) / det;
  return Grad2{gx, gy, std::hypot(gx, gy)};
}

Grad2 faceGrad(const Patch &p, int f)
{
  const Triangle &t = p.tris[static_cast<std::size_t>(f)];
  return faceGrad3(p, t.a, t.b, t.c);
}

bool edgeFrozen(const Patch &p, int e)
{
  const int f1 = p.eF1[static_cast<std::size_t>(e)];
  const int f2 = p.eF2[static_cast<std::size_t>(e)];
  if (f2 < 0 || p.eCon[static_cast<std::size_t>(e)] != 0)
  {
    return true;
  }
  return p.fCrop[static_cast<std::size_t>(f1)] != 0 || p.fCrop[static_cast<std::size_t>(f2)] != 0;
}

EdgeKink edgeKink(const Patch &p, int e, double /*eps*/)
{
  EdgeKink k;
  k.f1 = p.eF1[static_cast<std::size_t>(e)];
  k.f2 = p.eF2[static_cast<std::size_t>(e)];
  const int u = p.eU[static_cast<std::size_t>(e)];
  const int v = p.eV[static_cast<std::size_t>(e)];
  k.dz = std::fabs(p.z[static_cast<std::size_t>(u)] - p.z[static_cast<std::size_t>(v)]);
  k.dM = std::hypot(wxAt(p, u) - wxAt(p, v), wyAt(p, u) - wyAt(p, v));
  if (edgeFrozen(p, e) || k.dM <= 0.0)
  {
    return k;
  }
  const Grad2 g1 = faceGrad(p, k.f1);
  const Grad2 g2 = faceGrad(p, k.f2);
  if (g1.mag < kFlatEps || g2.mag < kFlatEps)
  {
    return k; // a flat side is smooth by definition; flat_faces is the standing eye
  }
  const double dot = g1.gx * g2.gx + g1.gy * g2.gy;
  const double cosT = std::clamp(dot / (g1.mag * g2.mag), -1.0, 1.0);
  k.phiDeg = deg(std::acos(cosT));
  // eps^2 bias removed: with the flat guard in place, exactly parallel gradients must give phi == 0.
  k.phi = 1.0 - dot / (g1.mag * g2.mag);
  k.tauU = k.dz * std::max(0.0, k.phi);
  k.tau = k.tauU / k.dM;
  return k;
}

double minAngleDeg(const Patch &p, int f)
{
  const Triangle &t = p.tris[static_cast<std::size_t>(f)];
  const double ax = wxAt(p, t.a), ay = wyAt(p, t.a);
  const double bx = wxAt(p, t.b), by = wyAt(p, t.b);
  const double cx = wxAt(p, t.c), cy = wyAt(p, t.c);
  const double a = std::hypot(bx - cx, by - cy);
  const double b = std::hypot(ax - cx, ay - cy);
  const double c = std::hypot(ax - bx, ay - by);
  const auto ang = [a, b, c](double opp, double s1, double s2)
  {
    return (opp > 0.0 && s1 > 0.0 && s2 > 0.0)
               ? std::acos(std::clamp((s1 * s1 + s2 * s2 - opp * opp) / (2.0 * s1 * s2), -1.0, 1.0))
               : kPi;
  };
  double best = ang(a, b, c);
  best = std::min(best, ang(b, a, c));
  return deg(std::min(best, ang(c, a, b)));
}

EnergyStats energyStats(const Patch &p, double eps)
{
  EnergyStats st;
  st.faces = static_cast<int>(p.tris.size());
  std::vector<double> taus;
  for (std::size_t e = 0; e < p.eU.size(); ++e)
  {
    const EdgeKink k = edgeKink(p, static_cast<int>(e), eps);
    if (edgeFrozen(p, static_cast<int>(e)))
    {
      continue;
    }
    ++st.edges;
    if (k.tau <= 0.0)
    {
      continue;
    }
    ++st.kinked;
    st.total += k.tau;
    st.totalU += k.tauU;
    st.maxTau = std::max(st.maxTau, k.tau);
    taus.push_back(k.tau);
  }
  if (!taus.empty())
  {
    std::sort(taus.begin(), taus.end());
    st.meanTau = st.total / static_cast<double>(taus.size());
    st.p90Tau = taus[static_cast<std::size_t>(0.9 * static_cast<double>(taus.size() - 1))];
  }
  for (std::size_t f = 0; f < p.tris.size(); ++f)
  {
    if (faceGrad(p, static_cast<int>(f)).mag < kFlatEps)
    {
      ++st.flatFaces;
    }
    const double amin = minAngleDeg(p, static_cast<int>(f));
    if (amin < 5.0)
    {
      ++st.slivers;
    }
    if (amin < 1.0)
    {
      ++st.microSlivers;
    }
  }
  return st;
}

void printEnergy(const Patch &p, double eps)
{
  const EnergyStats st = energyStats(p, eps);
  std::printf("ENERGY E=%.6g EU=%.6g edges=%d kinked=%d mean=%.6g max=%.6g p90=%.6g flat_faces=%d/%d slivers=%d "
              "micro=%d\n",
              st.total, st.totalU, st.edges, st.kinked, st.meanTau, st.maxTau, st.p90Tau, st.flatFaces, st.faces,
              st.slivers, st.microSlivers);
}

double nearestCornerM(const std::vector<CornerSrc> &corners, double wx, double wy, double *outDeg)
{
  double best = -1.0;
  *outDeg = 0.0;
  for (const CornerSrc &c : corners)
  {
    const double d = std::hypot(c.wx - wx, c.wy - wy);
    if (best < 0.0 || d < best)
    {
      best = d;
      *outDeg = c.deg;
    }
  }
  return best;
}

void printTauTop(const Patch &p, double eps, int k, const std::vector<CornerSrc> &corners)
{
  std::vector<std::pair<double, int>> order;
  for (std::size_t e = 0; e < p.eU.size(); ++e)
  {
    const EdgeKink kk = edgeKink(p, static_cast<int>(e), eps);
    if (!edgeFrozen(p, static_cast<int>(e)) && kk.tau > 0.0)
    {
      order.emplace_back(kk.tau, static_cast<int>(e));
    }
  }
  std::sort(order.begin(), order.end(), [](const auto &x, const auto &y) { return x.first > y.first; });
  const int n = std::min<int>(k, static_cast<int>(order.size()));
  for (int r = 0; r < n; ++r)
  {
    const int e = order[static_cast<std::size_t>(r)].second;
    const EdgeKink kk = edgeKink(p, e, eps);
    const double mx = 0.5 * (wxAt(p, p.eU[static_cast<std::size_t>(e)]) + wxAt(p, p.eV[static_cast<std::size_t>(e)]));
    const double my = 0.5 * (wyAt(p, p.eU[static_cast<std::size_t>(e)]) + wyAt(p, p.eV[static_cast<std::size_t>(e)]));
    double cdeg = 0.0;
    const double cd = nearestCornerM(corners, mx, my, &cdeg);
    std::printf("TAU k=%d e=%d tau=%.6g theta=%.2fdeg phi=%.5f dz=%.3fm d=%.1fm mid=(%.1f,%.1f) corner=%.1fm@%.0fdeg\n",
                r + 1, e, kk.tau, kk.phiDeg, kk.phi, kk.dz, kk.dM, mx, my, cd, cdeg);
  }
}

// --- cycle 3: per-level crossed-edge kink eye ----------------------------------------------

// Every edge whose endpoint depths straddle level L is crossed by the L-isobath; its plan turn is
// theta(e). This is the DIRECT objective (no marching, no stitching): count/max/mean turns per
// level, split justified/unjustified by distance to the nearest charted source corner.
struct KinkCard
{
  double level = 0.0;
  int crossed = 0;
  int k30 = 0;
  int k45 = 0;
  int u30 = 0;
  int u45 = 0;
  int u45m = 0; // mid-edge crossings only (t in [0.2, 0.8]): these become stitched polyline turns
  double maxTheta = 0.0;
  double meanTheta = 0.0;
};

KinkCard kinkCardAt(const Patch &p, double level, double eps, const std::vector<CornerSrc> &corners, double cornerM)
{
  KinkCard c;
  c.level = level;
  double thetaSum = 0.0;
  for (std::size_t e = 0; e < p.eU.size(); ++e)
  {
    const EdgeKink k = edgeKink(p, static_cast<int>(e), eps);
    if (edgeFrozen(p, static_cast<int>(e)) || (k.tau <= 0.0 && k.phiDeg <= 0.0))
    {
      continue;
    }
    const int u = p.eU[e], v = p.eV[e];
    const double za = p.z[static_cast<std::size_t>(u)];
    const double zb = p.z[static_cast<std::size_t>(v)];
    const double zlo = std::min(za, zb);
    const double zhi = std::max(za, zb);
    if (!(zlo <= level && level < zhi)) // half-open: a vertex sitting exactly ON the level counts
    {
      continue; // the isobath never crosses this edge
    }
    ++c.crossed;
    thetaSum += k.phiDeg;
    c.maxTheta = std::max(c.maxTheta, k.phiDeg);
    c.k30 += k.phiDeg > 30.0 ? 1 : 0;
    c.k45 += k.phiDeg > 45.0 ? 1 : 0;
    double cd = -1.0;
    if (!corners.empty())
    {
      const double mx = 0.5 * (wxAt(p, u) + wxAt(p, v));
      const double my = 0.5 * (wyAt(p, u) + wyAt(p, v));
      double cdDummy = 0.0;
      cd = nearestCornerM(corners, mx, my, &cdDummy);
    }
    const bool unjustified = cd < 0.0 || cd > cornerM;
    c.u30 += (k.phiDeg > 30.0 && unjustified) ? 1 : 0;
    c.u45 += (k.phiDeg > 45.0 && unjustified) ? 1 : 0;
    const double tCross = (level - zlo) / (zhi - zlo);
    c.u45m += (k.phiDeg > 45.0 && unjustified && tCross >= 0.2 && tCross <= 0.8) ? 1 : 0;
  }
  c.meanTheta = c.crossed > 0 ? thetaSum / static_cast<double>(c.crossed) : 0.0;
  return c;
}

void printKinkCards(const Patch &p, double eps, const std::vector<double> &levels,
                    const std::vector<CornerSrc> &corners, double cornerM)
{
  for (const double lv : levels)
  {
    const KinkCard c = kinkCardAt(p, lv, eps, corners, cornerM);
    std::printf("KINK L=%g crossed=%d k30=%d k45=%d u30=%d u45=%d u45m=%d max=%.2fdeg mean=%.2fdeg\n", c.level,
                c.crossed, c.k30, c.k45, c.u30, c.u45, c.u45m, c.maxTheta, c.meanTheta);
  }
}

double turnSigned(const Point &p0, const Point &p1, const Point &p2)
{
  const double a1 = std::atan2(static_cast<double>(p1.y - p0.y), static_cast<double>(p1.x - p0.x));
  const double a2 = std::atan2(static_cast<double>(p2.y - p1.y), static_cast<double>(p2.x - p1.x));
  double d = a2 - a1;
  if (d > kPi)
  {
    d -= 2.0 * kPi;
  }
  if (d < -kPi)
  {
    d += 2.0 * kPi;
  }
  return d;
}

IsoCard isoCardAt(const TinField &tin, const Quantizer &quant, double level)
{
  const IsoLevel iso = contourLevel(tin, level);
  const std::vector<Segment> segs = toSegments(iso);
  const std::vector<std::vector<Point>> polys = stitchSegments(segs);
  IsoCard c;
  c.level = level;
  c.comps = static_cast<int>(polys.size());
  double turnSum = 0.0;
  int turnN = 0;
  int lastSign = 0;
  for (const std::vector<Point> &poly : polys)
  {
    for (std::size_t i = 0; i + 1 < poly.size(); ++i)
    {
      c.lenM +=
          std::hypot(static_cast<double>(poly[i + 1].x - poly[i].x), static_cast<double>(poly[i + 1].y - poly[i].y)) /
          quant.scaleX();
    }
    for (std::size_t i = 1; i + 1 < poly.size(); ++i)
    {
      const double t = turnSigned(poly[i - 1], poly[i], poly[i + 1]);
      const double a = std::fabs(t);
      turnSum += a;
      ++turnN;
      c.maxTurnDeg = std::max(c.maxTurnDeg, deg(a));
      c.kink30 += deg(a) > 30.0 ? 1 : 0;
      c.kink45 += deg(a) > 45.0 ? 1 : 0;
      if (deg(a) > 5.0)
      {
        const int s = t > 0.0 ? 1 : -1;
        if (lastSign != 0 && s != lastSign)
        {
          ++c.zig;
        }
        lastSign = s;
      }
    }
  }
  c.turns = turnN;
  c.meanTurnDeg = turnN > 0 ? deg(turnSum / static_cast<double>(turnN)) : 0.0;
  c.zigPer100 = turnN > 0 ? 100.0 * static_cast<double>(c.zig) / static_cast<double>(turnN) : 0.0;
  return c;
}

void printIsoCards(const Patch &p, const std::vector<double> &levels)
{
  const TinField tin = p.tin();
  for (const double lv : levels)
  {
    const IsoCard c = isoCardAt(tin, p.quant, lv);
    std::printf(
        "ISO L=%g comps=%d len=%.1fm turns=%d meanTurn=%.2fdeg maxTurn=%.2fdeg kink30=%d kink45=%d zig=%d (%.1f/100)\n",
        c.level, c.comps, c.lenM, c.turns, c.meanTurnDeg, c.maxTurnDeg, c.kink30, c.kink45, c.zig, c.zigPer100);
  }
}

// --- truth cards ---------------------------------------------------------------

struct TruthStats
{
  int n = 0;
  double rmse = 0.0;
  double mean = 0.0;
  double maxAbs = 0.0;
};

void truthAccum(TruthStats &st, double err)
{
  ++st.n;
  st.rmse += err * err;
  st.mean += err;
  st.maxAbs = std::max(st.maxAbs, std::fabs(err));
}

TruthStats truthFinish(TruthStats st)
{
  if (st.n > 0)
  {
    st.rmse = std::sqrt(st.rmse / static_cast<double>(st.n));
    st.mean /= static_cast<double>(st.n);
  }
  return st;
}

void printTruth(const TruthStats &st, const char *kind)
{
  std::printf("TRUTH %s n=%d rmse=%.4f mean=%+.4f maxAbs=%.4f\n", kind, st.n, st.rmse, st.mean, st.maxAbs);
}

std::optional<double> viewSample(const PatchView &v, Point q) { return sampleDepth(v.tin, v.dcel, q); }

TruthStats truthGridCard(const Patch &p, const PatchView &v, const TruthField &truth, const Win &win)
{
  TruthStats st;
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      const double wx = truth.worldX(i);
      const double wy = truth.worldY(j);
      if (!win.inside(wx, wy))
      {
        continue;
      }
      const auto z = viewSample(v, p.quant.toGrid(wx, wy));
      if (z.has_value())
      {
        truthAccum(st, *z - truth.at(i, j));
      }
    }
  }
  return truthFinish(st);
}

TruthStats truthSoundCard(const Patch &p, const PatchView &v, const SparseChart &tc, const GeorefAffine &aff,
                          const Win &win)
{
  TruthStats st;
  const Quantizer tq(tc.scaleX, tc.scaleY, tc.originX, tc.originY);
  for (const Sounding &s : tc.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const double twx = tq.toWorldX(s.pos.x);
    const double twy = tq.toWorldY(s.pos.y);
    const double wx = (twx - aff.tx) / aff.sx; // invert coarse->truth affine: truth world -> coarse
    const double wy = (twy - aff.ty) / aff.sy;
    if (!win.inside(wx, wy))
    {
      continue;
    }
    const auto z = viewSample(v, p.quant.toGrid(wx, wy));
    if (z.has_value())
    {
      truthAccum(st, *z - s.depth);
    }
  }
  return truthFinish(st);
}

// Originals-exact eye: sample the patch surface at charted contour vertices inside the window;
// every error must be exactly 0. Vertices that coincide EXACTLY with a charted sounding position
// are skipped: cdtInputFromChart adds soundings first, so a merged node legitimately keeps the
// SOUNDING depth (pipeline data convention, not an originals violation).
// Prints the worst 3 samples as ORIGQ rows (positions in world metres).
TruthStats truthOrigCard(const Patch &p, const PatchView &v, const SparseChart &chart, const Win &win)
{
  struct Bad
  {
    double err = 0.0;
    double wx = 0.0;
    double wy = 0.0;
    double z = 0.0;
    double level = 0.0;
    std::int64_t gx = 0;
    std::int64_t gy = 0;
  };
  std::set<std::pair<std::int64_t, std::int64_t>> sndPos;
  for (const Sounding &s : chart.soundings)
  {
    sndPos.emplace(s.pos.x, s.pos.y);
  }
  // A position charted by contours of TWO different levels merges into one mesh node whose depth
  // is the first level processed (cdtInputFromChart order) — also a data convention, not an error.
  std::map<std::pair<std::int64_t, std::int64_t>, std::set<double>> posLevels;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      posLevels[{s.a.x, s.a.y}].insert(c.level);
      posLevels[{s.b.x, s.b.y}].insert(c.level);
    }
  }
  TruthStats st;
  std::vector<Bad> worst;
  for (const Contour &c : chart.contours)
  {
    std::vector<Point> seen;
    for (const Segment &s : c.segments)
    {
      for (const Point *q : {&s.a, &s.b})
      {
        const double wx = p.quant.toWorldX(q->x);
        const double wy = p.quant.toWorldY(q->y);
        if (!win.inside(wx, wy))
        {
          continue;
        }
        if (std::find(seen.begin(), seen.end(), *q) != seen.end())
        {
          continue;
        }
        seen.push_back(*q);
        if (sndPos.count({q->x, q->y}) > 0 || posLevels[{q->x, q->y}].size() > 1)
        {
          continue;
        }
        const auto z = viewSample(v, *q);
        if (z.has_value())
        {
          truthAccum(st, *z - c.level);
          if (std::fabs(*z - c.level) > 1e-12)
          {
            worst.push_back({*z - c.level, wx, wy, *z, c.level, q->x, q->y});
          }
        }
      }
    }
  }
  std::sort(worst.begin(), worst.end(), [](const Bad &a, const Bad &b) { return std::fabs(a.err) > std::fabs(b.err); });
  for (std::size_t i = 0; i < worst.size() && i < 3; ++i)
  {
    std::printf("ORIGQ err=%+.4f wx=%.2f wy=%.2f grid=(%lld,%lld) sampled=%.4f level=%.4f\n", worst[i].err, worst[i].wx,
                worst[i].wy, static_cast<long long>(worst[i].gx), static_cast<long long>(worst[i].gy), worst[i].z,
                worst[i].level);
  }
  return truthFinish(st);
}

std::vector<Segment> segsInWindow(const std::vector<Segment> &segs, const Quantizer &quant, const Win &win)
{
  std::vector<Segment> out;
  for (const Segment &s : segs)
  {
    const double mx = 0.5 * (quant.toWorldX(s.a.x) + quant.toWorldX(s.b.x));
    const double my = 0.5 * (quant.toWorldY(s.a.y) + quant.toWorldY(s.b.y));
    if (win.inside(mx, my))
    {
      out.push_back(s);
    }
  }
  return out;
}

void holdoutCard(const Patch &p, const LabInput &in, const LabArgs &a)
{
  const IsoLevel iso = contourLevel(p.tin(), in.holdout);
  const std::vector<Segment> recon = segsInWindow(toSegments(iso), p.quant, a.win);
  const std::vector<Segment> ref = segsInWindow(in.refSegs, p.quant, a.win);
  const StripDevStats dev = deviationStats(recon, ref, p.quant, a.stepM);
  // Subdivision-invariant twin: ref points are fixed, the nearest distance to a polyline does not
  // depend on how that polyline is split. The recon->ref sampling above does (each segment restarts
  // its own step), so split-only — a surface-invariant refinement — moved it 50.98 -> 46.23 on P2.
  const StripDevStats dev2 = deviationStats(ref, recon, p.quant, a.stepM);
  std::printf("HOLD L=%g recon_n=%d ref_n=%d mean=%.3f p95=%.3f max=%.3f worst=(%.1f,%.1f)\n", in.holdout, dev.n,
              static_cast<int>(ref.size()), dev.mean, dev.p95, dev.max, dev.worstX, dev.worstY);
  std::printf("HOLDREF L=%g n=%d mean=%.3f p95=%.3f max=%.3f\n", in.holdout, dev2.n, dev2.mean, dev2.p95, dev2.max);
}

// --- cycle 5: Clough-Tocher display-surface baseline -----------------------------------------

// Barycentric K-lattice over every patch face, sampled through the C1 Clough-Tocher display
// surface (the product path's smooth view). Marched with the SAME iso cards for the CT row.
TinField ctLatticeTin(const Patch &p, int k)
{
  const TinField tin = p.tin();
  const Dcel dcel = buildDcel(ConstrainedTriangulation{Triangulation{p.verts, p.tris}, {}});
  AnisoParams ap;
  ap.method = SurfaceMethod::CloughTocher;
  ap.tension = true;
  const AnisoField af = buildAnisoField(tin, dcel, ap);
  Triangulation t;
  std::vector<double> depth;
  for (std::size_t f = 0; f < p.tris.size(); ++f)
  {
    const Triangle &tri = p.tris[f];
    const int base = static_cast<int>(t.vertices.size());
    for (int i = 0; i <= k; ++i)
    {
      for (int j = 0; j <= k - i; ++j)
      {
        const double l1 = static_cast<double>(i) / k;
        const double l2 = static_cast<double>(j) / k;
        const double l0 = 1.0 - l1 - l2;
        const Point q{static_cast<std::int64_t>(std::llround(l0 * p.verts[static_cast<std::size_t>(tri.a)].x +
                                                             l1 * p.verts[static_cast<std::size_t>(tri.b)].x +
                                                             l2 * p.verts[static_cast<std::size_t>(tri.c)].x)),
                      static_cast<std::int64_t>(std::llround(l0 * p.verts[static_cast<std::size_t>(tri.a)].y +
                                                             l1 * p.verts[static_cast<std::size_t>(tri.b)].y +
                                                             l2 * p.verts[static_cast<std::size_t>(tri.c)].y))};
        t.vertices.push_back(q);
        depth.push_back(cloughTocherAt(tin, af.vgrad, static_cast<int>(f), q));
      }
    }
    const auto at = [base, k](int i, int j) { return base + i * (k + 1) - i * (i - 1) / 2 + j; };
    for (int i = 0; i < k; ++i)
    {
      for (int j = 0; j < k - i; ++j)
      {
        t.triangles.push_back(Triangle{at(i, j), at(i + 1, j), at(i, j + 1)});
        if (i + j < k - 1)
        {
          t.triangles.push_back(Triangle{at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)});
        }
      }
    }
  }
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, std::move(depth));
}

void printCtIsoCards(const Patch &p, int k, const std::vector<double> &levels)
{
  const TinField ct = ctLatticeTin(p, k);
  for (const double lv : levels)
  {
    const IsoCard c = isoCardAt(ct, p.quant, lv);
    std::printf("ISOCT L=%g comps=%d len=%.1fm turns=%d meanTurn=%.2fdeg maxTurn=%.2fdeg kink30=%d kink45=%d zig=%d "
                "(%.1f/100)\n",
                c.level, c.comps, c.lenM, c.turns, c.meanTurnDeg, c.maxTurnDeg, c.kink30, c.kink45, c.zig, c.zigPer100);
  }
}

// --- main ----------------------------------------------------------------------

// #151: isobath continuity + land mask over the patch's own TIN (use on whole charts).
void printInvariants(const Patch &p, const SparseChart &chart)
{
  const TinField tin = p.tin();
  const std::vector<double> levels = chartLevelsUnique(chart);
  // Production masking: underwater (L > 0) isobaths must not be extracted on LNDARE faces.
  const std::vector<bool> landMask = landFaceMask(tin, chart);
  const std::vector<IsoLevel> isos = contourLevelsMasked(tin, levels, landMask);
  const IsobathInvariantStats st = checkIsobathInvariants(tin, chart, isos);
  std::printf("INVARIANT dangling_interior_ends=%ld isobath_on_land=%ld (levels=%ld segments=%ld)\n",
              st.danglingInteriorEnds, st.isobathOnLand, st.levels, st.segments);
}

// Same .iso text format as the production writer (tools/render_synthetic_sections.py reads it).
void writeIsoFile(const std::string &path, const TinField &tin, const SparseChart &chart)
{
  std::ofstream out(path);
  if (!out)
  {
    std::fprintf(stderr, "cannot open %s\n", path.c_str());
    return;
  }
  out << std::setprecision(17);
  out << "ISO " << chart.scaleX << ' ' << chart.originX << ' ' << chart.originY << '\n';
  const std::vector<bool> mask = landFaceMask(tin, chart);
  for (const IsoLevel &lv : contourLevelsMasked(tin, chartLevelsUnique(chart), mask))
  {
    out << "L " << lv.level << ' ' << lv.segs.size() << '\n';
    for (const IsoSeg &s : lv.segs)
    {
      out << s.ax << ' ' << s.ay << ' ' << s.bx << ' ' << s.by << '\n';
    }
  }
}

void reportAll(const Patch &p, const LabInput &in, const LabArgs &a)
{
  std::printf("PATCH verts=%zu tris=%zu edges=%zu crop_faces=%zu con_edges=%d corners=%zu\n", p.verts.size(),
              p.tris.size(), p.eU.size(), std::count(p.fCrop.begin(), p.fCrop.end(), 1),
              static_cast<int>(std::count(p.eCon.begin(), p.eCon.end(), 1)), in.corners.size());
  printEnergy(p, a.eps);
  printTauTop(p, a.eps, a.topk, in.corners);
  std::vector<double> levels = parseLevels(a.levelsCsv);
  if (levels.empty())
  {
    levels = chartLevelsUnique(in.chart);
  }
  printIsoCards(p, levels);
  printKinkCards(p, a.eps, levels, in.corners, kCornerM);
  if (a.ctK > 0)
  {
    printCtIsoCards(p, a.ctK, levels);
  }
  const PatchView view = buildView(p);
  if (a.haveProbe)
  {
    const auto z = viewSample(view, p.quant.toGrid(a.probeX, a.probeY));
    std::printf("PROBE wx=%.2f wy=%.2f z=%s\n", a.probeX, a.probeY,
                z.has_value() ? std::to_string(*z).c_str() : "outside");
  }
  if (in.truthGrid)
  {
    printTruth(truthGridCard(p, view, in.truth, a.win), "grid");
  }
  printTruth(truthOrigCard(p, view, in.chart, a.win), "orig");
  if (!in.truthChart.soundings.empty())
  {
    printTruth(truthSoundCard(p, view, in.truthChart, in.truthToCoarse, a.win), "soundg");
  }
  if (in.holdout > 0.0)
  {
    holdoutCard(p, in, a);
  }
  if (a.invariants)
  {
    printInvariants(p, in.chart);
  }
  if (!a.isoOut.empty())
  {
    writeIsoFile(a.isoOut, p.tin(), in.chart);
  }
}

} // namespace

int main(int argc, char **argv)
{
  LabArgs a;
  if (!parseArgs(argc, argv, a))
  {
    usage(argv[0]);
    return 2;
  }
  const LabInput in = loadInput(a);
  const Stage4Mesh mesh = buildVariantMesh(in, a);
  Patch p = cropPatch(mesh, a.win);
  reportAll(p, in, a);
  return 0;
}
