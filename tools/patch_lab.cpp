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

#include "chart.h"
#include "contour_generalize.h"
#include "contour_tin.h"
#include "densify.h"
#include "geomorph/feature_support.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "interpolate/strip_refine.h"
#include "interpolate/strip_relax.h"
#include "land_mask.h"
#include "predicates.h"
#include "quantizer.h"
#include "stage4.h"
#include "tin_field.h"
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

double deg(double rad) { return rad * 180.0 / kPi; }
double rad(double d) { return d * kPi / 180.0; }
constexpr auto leadline_deg = [](double r) { return r * 180.0 / kPi; };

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
  bool flipKink = false;    // --flip-kink: kink-driven DDT edge flips (cycle 1)
  bool flipNoGuard = false; // --flip-noguard: disable the sliver guard (diagnostic only)
  double flipGain = 0.0;    // --flip-gain G: minimum local energy drop for a flip
  int flipMax = 100000;     // --flip-passes N: flip budget
  int insertN = 0;          // --insert N: tension-driven Steiner insertion budget (cycle 2)
  double mu = 0.01;         // --mu X: keep an insertion only if dE < -X (complexity cost, tau units)
  int sweeps = 30;          // --sweeps K: z-descent sweep ceiling
  bool relaxZ = false;      // --relax-z: z-only coordinate descent on free vertices
  int insertKinkN = 0;      // --insert-kink N: directed insertion at crossed kinked edges (cycle 3)
  double cornerM = 100.0;   // --corner-m M: kinks farther than M from a source corner are unjustified
  bool invd = false;        // --invd: drop the /d weighting from tau (formulation experiment)
  int ctK = 0;              // --ct K: also march a K-lattice Clough-Tocher display surface (baseline)
  double allow = 0.0;       // --allow A: phi_allow from source turning density (A deg per unit turn)
  bool moveXY = false;      // --move-xy: +-1 grid-cell moves of free vertices (cycle 6 ablation)
  std::string levelsCsv;
  // Greedy free-edge split + immediate local relaxation (greedy-edge-split study).
  int gsN = 0;                 // --gs N: kept-insertion budget
  std::string gsOrder = "tau"; // --gs-order tau|len|sliver: which edge the queue pops first
  double gsMu = 0.0;           // --gs-mu M: keep iff local unnormalized energy gain > M
  double gsMuRel = 0.0;        // --gs-mu-rel U: keep iff gain > U * EU0 / freeEdges (dimensionless)
  bool gsNoZ = false;          // --gs-no-z: no local z descent
  bool gsNoFlip = false;       // --gs-no-flip: no local flips
  bool gsFlipSliver = false;   // --gs-flip-sliver: flips only where they repair <20 deg faces
  double gsFlipGain = 0.0;     // --gs-flip-gain G: minimum local EU drop for a flip
  bool gsXY = false;           // --gs-xy: +-1 cell xy nudges in the local relaxation
  double gsXYSteps = 1.0;      // --gs-xy-steps K: nudge magnitude in grid cells (coarse step test)
  double gsTether = 0.0;       // --gs-tether L: z tether to the P1 prior (absolute, 1/m^2)
  double gsSigma = 0.0;        // --gs-sigma S: prior std as a fraction of the local bracket span
  double gsZFrac = 1.0;        // --gs-zfrac F: max |z - P1 prior| as a fraction of the bracket span
  bool gsBatch = false;        // --gs-batch: insert first, relax once at the end
  double gsMinLen = 0.0;       // --gs-minlen M: never split a free edge shorter than M world metres
  std::string gsPlace = "mid"; // --gs-place mid|hinge: midpoint on the edge vs 20% toward centroid
  bool invariants = false;     // --inv: print the #151 isobath invariant card
  std::string isoOut;          // --iso-out PATH: write the patch isobaths for the renderer gate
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

double turnSigned(const Point &p0, const Point &p1, const Point &p2);

// Source contour direction-change field (world m + deg), built from STITCHED source polylines
// (per-level stitchSegments — raw contour segments are unchained, so vertex turns need stitching).
// The phi_allow basis: an edge may carry a turn where the SOURCE itself turns nearby.
struct TurnField
{
  std::vector<double> wx, wy, turnDeg;
  double cell = 1.0;
  std::map<std::pair<std::int64_t, std::int64_t>, std::vector<std::size_t>> buckets;

  void build(const SparseChart &chart, const Quantizer &quant, double cellM)
  {
    cell = cellM > 0.0 ? cellM : 1.0;
    std::vector<Segment> segs;
    for (const Contour &c : chart.contours)
    {
      for (const Segment &sg : c.segments)
      {
        segs.push_back(sg);
      }
    }
    for (const std::vector<Point> &poly : stitchSegments(segs))
    {
      for (std::size_t i = 1; i + 1 < poly.size(); ++i)
      {
        const double t = std::fabs(turnSigned(poly[i - 1], poly[i], poly[i + 1]));
        const double wxv = quant.toWorldX(poly[i].x);
        const double wyv = quant.toWorldY(poly[i].y);
        if (leadline_deg(t) > 2.0) // ignore sub-noise wobble
        {
          wx.push_back(wxv);
          wy.push_back(wyv);
          turnDeg.push_back(leadline_deg(t));
          buckets[{static_cast<std::int64_t>(std::floor(wxv / cell)),
                   static_cast<std::int64_t>(std::floor(wyv / cell))}]
              .push_back(wx.size() - 1);
        }
      }
    }
  }

  // Sum of source turning (deg) within radiusM of (qx, qy); deterministic ring scan.
  [[nodiscard]] double sumWithin(double qx, double qy, double radiusM) const
  {
    if (wx.empty())
    {
      return 0.0;
    }
    const auto base = std::make_pair(static_cast<std::int64_t>(std::floor(qx / cell)),
                                     static_cast<std::int64_t>(std::floor(qy / cell)));
    const std::int64_t r = static_cast<std::int64_t>(std::ceil(radiusM / cell));
    double sum = 0.0;
    for (std::int64_t dy = -r; dy <= r; ++dy)
    {
      for (std::int64_t dx = -r; dx <= r; ++dx)
      {
        const auto it = buckets.find({base.first + dx, base.second + dy});
        if (it == buckets.end())
        {
          continue;
        }
        for (const std::size_t idx : it->second)
        {
          const double d = std::hypot(wx[idx] - qx, wy[idx] - qy);
          if (d <= radiusM)
          {
            sum += turnDeg[idx] * std::exp(-d / radiusM);
          }
        }
      }
    }
    return sum;
  }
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
  bool invd = false;                     // tau weighting experiment: drop the /d factor
  const TurnField *tf = nullptr;         // source-turn field for phi_allow (null = off)
  double allowA = 0.0;                   // allowance scale A (deg of allowed turn per unit source turn)
  double allowR = 100.0;                 // allowance decay radius (world m)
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
  else if (arg == "--flip-kink")
  {
    a.flipKink = true;
  }
  else if (arg == "--flip-noguard")
  {
    a.flipNoGuard = true;
  }
  else if (arg == "--flip-gain" && i + 1 < argc)
  {
    a.flipGain = std::atof(argv[++i]);
  }
  else if (arg == "--flip-passes" && i + 1 < argc)
  {
    a.flipMax = std::atoi(argv[++i]);
  }
  else if (arg == "--insert" && i + 1 < argc)
  {
    a.insertN = std::atoi(argv[++i]);
  }
  else if (arg == "--mu" && i + 1 < argc)
  {
    a.mu = std::atof(argv[++i]);
  }
  else if (arg == "--sweeps" && i + 1 < argc)
  {
    a.sweeps = std::atoi(argv[++i]);
  }
  else if (arg == "--relax-z")
  {
    a.relaxZ = true;
  }
  else if (arg == "--insert-kink" && i + 1 < argc)
  {
    a.insertKinkN = std::atoi(argv[++i]);
  }
  else if (arg == "--corner-m" && i + 1 < argc)
  {
    a.cornerM = std::atof(argv[++i]);
  }
  else if (arg == "--invd")
  {
    a.invd = true;
  }
  else if (arg == "--ct" && i + 1 < argc)
  {
    a.ctK = std::atoi(argv[++i]);
  }
  else if (arg == "--allow" && i + 1 < argc)
  {
    a.allow = std::atof(argv[++i]);
  }
  else if (arg == "--move-xy")
  {
    a.moveXY = true;
  }
  else if (arg == "--gs" && i + 1 < argc)
  {
    a.gsN = std::atoi(argv[++i]);
  }
  else if (arg == "--gs-order" && i + 1 < argc)
  {
    a.gsOrder = argv[++i];
  }
  else if (arg == "--gs-mu" && i + 1 < argc)
  {
    a.gsMu = std::atof(argv[++i]);
  }
  else if (arg == "--gs-mu-rel" && i + 1 < argc)
  {
    a.gsMuRel = std::atof(argv[++i]);
  }
  else if (arg == "--gs-no-z")
  {
    a.gsNoZ = true;
  }
  else if (arg == "--gs-no-flip")
  {
    a.gsNoFlip = true;
  }
  else if (arg == "--gs-flip-gain" && i + 1 < argc)
  {
    a.gsFlipGain = std::atof(argv[++i]);
  }
  else if (arg == "--gs-flip-sliver")
  {
    a.gsFlipSliver = true;
  }
  else if (arg == "--gs-xy")
  {
    a.gsXY = true;
  }
  else if (arg == "--gs-xy-steps" && i + 1 < argc)
  {
    a.gsXYSteps = std::atof(argv[++i]);
  }
  else if (arg == "--gs-tether" && i + 1 < argc)
  {
    a.gsTether = std::atof(argv[++i]);
  }
  else if (arg == "--gs-sigma" && i + 1 < argc)
  {
    a.gsSigma = std::atof(argv[++i]);
  }
  else if (arg == "--gs-zfrac" && i + 1 < argc)
  {
    a.gsZFrac = std::atof(argv[++i]);
  }
  else if (arg == "--gs-batch")
  {
    a.gsBatch = true;
  }
  else if (arg == "--gs-minlen" && i + 1 < argc)
  {
    a.gsMinLen = std::atof(argv[++i]);
  }
  else if (arg == "--gs-place" && i + 1 < argc)
  {
    a.gsPlace = argv[++i];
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
  if (p.tf != nullptr && p.allowA > 0.0)
  {
    const double mx = 0.5 * (wxAt(p, u) + wxAt(p, v));
    const double my = 0.5 * (wyAt(p, u) + wyAt(p, v));
    const double allowDeg = std::min(90.0, p.allowA * p.tf->sumWithin(mx, my, p.allowR));
    k.phi = std::max(0.0, k.phi - 0.5 * rad(allowDeg) * rad(allowDeg));
  }
  k.tauU = k.dz * std::max(0.0, k.phi);
  k.tau = k.tauU * (p.invd ? 1.0 : 1.0 / k.dM);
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

// --- cycle 1: kink-driven edge flips (DDT family, Dyn-Levin-Rippa 1990, 2D gradient-turn cost) ---

EnergyStats energyStats(const Patch &p, double eps);

// Min interior angle (deg) of the triangle (a,b,c) by vertex indices.
double minAngleDeg3(const Patch &p, int a, int b, int c)
{
  const double ax = wxAt(p, a), ay = wyAt(p, a);
  const double bx = wxAt(p, b), by = wyAt(p, b);
  const double cx = wxAt(p, c), cy = wyAt(p, c);
  const double la = std::hypot(bx - cx, by - cy);
  const double lb = std::hypot(ax - cx, ay - cy);
  const double lc = std::hypot(ax - bx, ay - by);
  const auto ang = [a, b, c](double opp, double s1, double s2)
  {
    return (opp > 0.0 && s1 > 0.0 && s2 > 0.0)
               ? std::acos(std::clamp((s1 * s1 + s2 * s2 - opp * opp) / (2.0 * s1 * s2), -1.0, 1.0))
               : kPi;
  };
  double best = ang(la, lb, lc);
  best = std::min(best, ang(lb, la, lc));
  return deg(std::min(best, ang(lc, la, lb)));
}

// tau of edge (a,b) between two triangles given by their third corners (x, y); a negative corner
// (or a frozen/boundary/constrained pair) means the edge carries no tension in that configuration.
double tauPair(const Patch &p, int a, int b, int x, int y, double /*eps*/, bool unnorm = false)
{
  if (x < 0 || y < 0)
  {
    return 0.0;
  }
  const double dz = std::fabs(p.z[static_cast<std::size_t>(a)] - p.z[static_cast<std::size_t>(b)]);
  const double dM = std::hypot(wxAt(p, a) - wxAt(p, b), wyAt(p, a) - wyAt(p, b));
  if (dM <= 0.0 || dz <= 0.0)
  {
    return 0.0;
  }
  const Grad2 g1 = faceGrad3(p, a, b, x);
  const Grad2 g2 = faceGrad3(p, b, a, y);
  if (g1.mag < kFlatEps || g2.mag < kFlatEps)
  {
    return 0.0;
  }
  const double dot = g1.gx * g2.gx + g1.gy * g2.gy;
  // Same phi as edgeKink (no eps^2 bias): a flip must be scored by the objective it optimises.
  double phi = 1.0 - dot / (g1.mag * g2.mag);
  if (p.tf != nullptr && p.allowA > 0.0)
  {
    const double mx = 0.5 * (wxAt(p, a) + wxAt(p, b));
    const double my = 0.5 * (wyAt(p, a) + wyAt(p, b));
    const double allowDeg = std::min(90.0, p.allowA * p.tf->sumWithin(mx, my, p.allowR));
    phi = std::max(0.0, phi - 0.5 * rad(allowDeg) * rad(allowDeg));
  }
  const double tau = dz * std::max(0.0, phi);
  return unnorm ? tau : tau * (p.invd ? 1.0 : 1.0 / dM);
}

// Local flip candidate: edge uv shared by T1=(u,v,c1) and T2=(v,u,c2) (both CCW), quad c1,u,c2,v.
struct QuadCand
{
  bool ok = false;
  int u = 0, v = 0, c1 = 0, c2 = 0;
};

QuadCand quadOfEdge(const Patch &p, int e)
{
  QuadCand q;
  const int f1 = p.eF1[static_cast<std::size_t>(e)];
  const int f2 = p.eF2[static_cast<std::size_t>(e)];
  if (f2 < 0 || p.eCon[static_cast<std::size_t>(e)] != 0)
  {
    return q; // boundary or constrained diagonal: never flipped
  }
  if (p.fCrop[static_cast<std::size_t>(f1)] != 0 || p.fCrop[static_cast<std::size_t>(f2)] != 0)
  {
    return q; // the frozen crop zone keeps its triangulation
  }
  const int u = p.eU[static_cast<std::size_t>(e)];
  const int v = p.eV[static_cast<std::size_t>(e)];
  const auto third = [&p, u, v](int f, bool forward)
  {
    const Triangle &t = p.tris[static_cast<std::size_t>(f)];
    for (int i = 0; i < 3; ++i)
    {
      const int a = (&t.a)[i];
      const int b = (&t.a)[(i + 1) % 3];
      if (a == (forward ? u : v) && b == (forward ? v : u))
      {
        return (&t.a)[(i + 2) % 3];
      }
    }
    return -1;
  };
  q.u = u;
  q.v = v;
  q.c1 = third(f1, true);  // f1 carries u->v in CCW order (edge inserted as (t.a, t.b))
  q.c2 = third(f2, false); // f2 carries the reversed v->u
  q.ok = q.c1 >= 0 && q.c2 >= 0;
  return q;
}

// Face across quad edge (a,b) other than face f; -1 = boundary / constrained / frozen neighbour
// (the edge carries no tension in any configuration of the quad).
int otherFace(const Patch &p, const std::map<std::pair<int, int>, int> &edgeOf, int a, int b, int f)
{
  const auto it = edgeOf.find({std::min(a, b), std::max(a, b)});
  if (it == edgeOf.end())
  {
    return -1;
  }
  const int e = it->second;
  if (p.eCon[static_cast<std::size_t>(e)] != 0)
  {
    return -1;
  }
  const int fa = p.eF1[static_cast<std::size_t>(e)];
  const int fb = p.eF2[static_cast<std::size_t>(e)];
  const int other = fa == f ? fb : fa;
  if (other < 0 || p.fCrop[static_cast<std::size_t>(other)] != 0)
  {
    return -1;
  }
  return other;
}

// Third corner of face f (index) besides a and b, or -1.
int thirdCornerOfFace(const Patch &p, int f, int a, int b)
{
  const Triangle &t = p.tris[static_cast<std::size_t>(f)];
  for (int i = 0; i < 3; ++i)
  {
    const int c = (&t.a)[i];
    if (c != a && c != b)
    {
      return c;
    }
  }
  return -1;
}

// tau of a quad-outer edge (a,b): local quad face contributes third corner x, the untouched
// neighbour (or nothing — boundary/frozen/constrained) contributes its own third corner.
double outerTau(const Patch &p, const std::map<std::pair<int, int>, int> &edgeOf, int a, int b, int x, int localFace,
                double eps, bool unnorm)
{
  const int nf = otherFace(p, edgeOf, a, b, localFace);
  const int ny = nf >= 0 ? thirdCornerOfFace(p, nf, a, b) : -1;
  return tauPair(p, a, b, x, ny, eps, unnorm);
}

// Local kink energy of the quad around edge uv (5 terms): the diagonal plus the 4 outer edges.
double quadEnergy(const Patch &p, const QuadCand &q, const std::map<std::pair<int, int>, int> &edgeOf, int localFace,
                  bool flipped, double eps, bool unnorm = false)
{
  const int u = q.u, v = q.v, c1 = q.c1, c2 = q.c2;
  if (flipped) // new diagonal (c1,c2), new faces (c1,u,c2) and (c1,c2,v)
  {
    return tauPair(p, c1, c2, u, v, eps, unnorm) + outerTau(p, edgeOf, c1, u, c2, localFace, eps, unnorm) +
           outerTau(p, edgeOf, u, c2, c1, localFace, eps, unnorm) +
           outerTau(p, edgeOf, v, c1, c2, localFace, eps, unnorm) +
           outerTau(p, edgeOf, c2, v, c1, localFace, eps, unnorm);
  }
  return tauPair(p, u, v, c1, c2, eps, unnorm) + outerTau(p, edgeOf, v, c1, u, localFace, eps, unnorm) +
         outerTau(p, edgeOf, c1, u, v, localFace, eps, unnorm) + outerTau(p, edgeOf, u, c2, v, localFace, eps, unnorm) +
         outerTau(p, edgeOf, c2, v, u, localFace, eps, unnorm);
}

bool quadConvex(const Patch &p, const QuadCand &q)
{
  // Boundary cycle of the quad is c1 -> u -> c2 -> v (T1=(u,v,c1), T2=(v,u,c2), both CCW);
  // strict convexity = all four cycle turns left (exact orient2d).
  const auto &V = p.verts;
  const auto o = [&V](int a, int b, int c)
  { return orient2d(V[static_cast<std::size_t>(a)], V[static_cast<std::size_t>(b)], V[static_cast<std::size_t>(c)]); };
  return o(q.c1, q.u, q.c2) > 0 && o(q.u, q.c2, q.v) > 0 && o(q.c2, q.v, q.c1) > 0 && o(q.v, q.c1, q.u) > 0;
}

// Replace the two triangles across edge e with the flipped diagonal (c1,c2).
void applyFlip(Patch &p, int e, const QuadCand &q)
{
  const int f1 = p.eF1[static_cast<std::size_t>(e)];
  const int f2 = p.eF2[static_cast<std::size_t>(e)];
  p.tris[static_cast<std::size_t>(f1)] = Triangle{q.c1, q.u, q.c2};
  p.tris[static_cast<std::size_t>(f2)] = Triangle{q.c1, q.c2, q.v};
}

struct FlipStats
{
  int flips = 0;
  int passes = 0;
  double eBefore = 0.0;
  double eAfter = 0.0;
};

std::map<std::pair<int, int>, int> edgeMapOf(const Patch &p)
{
  std::map<std::pair<int, int>, int> edgeOf;
  for (std::size_t e = 0; e < p.eU.size(); ++e)
  {
    edgeOf.emplace(std::make_pair(std::min(p.eU[e], p.eV[e]), std::max(p.eU[e], p.eV[e])), static_cast<int>(e));
  }
  return edgeOf;
}

// Deterministic flip scan: restart from edge 0 after every flip so each decision sees the current
// topology (a flip's GLOBAL energy change equals its local 5-edge change exactly, so greedy
// sequential flips monotonically decrease E). Bounded by the flip budget.
int flipPass(Patch &p, double eps, double minGain, int maxFlips, bool guard, std::vector<QuadCand> *applied)
{
  int flips = 0;
  bool again = true;
  while (again && flips < maxFlips)
  {
    again = false;
    std::map<std::pair<int, int>, int> edgeOf = edgeMapOf(p);
    for (std::size_t e = 0; e < p.eU.size(); ++e)
    {
      const QuadCand q = quadOfEdge(p, static_cast<int>(e));
      if (!q.ok || !quadConvex(p, q))
      {
        continue;
      }
      const int f1 = p.eF1[e];
      const double oldE = quadEnergy(p, q, edgeOf, f1, false, eps);
      const double newE = quadEnergy(p, q, edgeOf, f1, true, eps);
      if (oldE - newE <= minGain)
      {
        continue;
      }
      if (guard)
      {
        const double oldMin = std::min(minAngleDeg(p, p.eF1[e]), minAngleDeg(p, p.eF2[e]));
        const double newMin = std::min(minAngleDeg3(p, q.c1, q.u, q.c2), minAngleDeg3(p, q.c1, q.c2, q.v));
        if (newMin < 20.0 && newMin < oldMin)
        {
          continue;
        }
      }
      applyFlip(p, static_cast<int>(e), q);
      rebuildEdges(p);
      if (applied != nullptr)
      {
        applied->push_back(q);
      }
      ++flips;
      again = true;
      break;
    }
  }
  return flips;
}

FlipStats kinkFlips(Patch &p, double eps, double minGain, int maxFlips, bool guard, bool trace)
{
  FlipStats st;
  st.eBefore = energyStats(p, eps).total;
  std::vector<QuadCand> applied;
  st.flips = flipPass(p, eps, minGain, maxFlips, guard, trace ? &applied : nullptr);
  for (const QuadCand &q : applied)
  {
    const double mx = 0.5 * (wxAt(p, q.u) + wxAt(p, q.v));
    const double my = 0.5 * (wyAt(p, q.u) + wyAt(p, q.v));
    std::printf("FLIPE mid=(%.1f,%.1f) quad=(%.1f,%.1f|%.1f,%.1f)\n", mx, my, wxAt(p, q.c1), wyAt(p, q.c1),
                wxAt(p, q.c2), wyAt(p, q.c2));
  }
  st.eAfter = energyStats(p, eps).total;
  return st;
}

// Flip-funnel diagnostic (text eye): how far does any edge get before rejection?
// FLIPDIAG edges cands convex gainPos bestGain sliverRej
void flipDiag(const Patch &p, double eps, double minGain)
{
  const std::map<std::pair<int, int>, int> edgeOf = edgeMapOf(p);
  int cands = 0, convex = 0, gainPos = 0, sliver = 0;
  double bestGain = 0.0;
  for (std::size_t e = 0; e < p.eU.size(); ++e)
  {
    const QuadCand q = quadOfEdge(p, static_cast<int>(e));
    if (!q.ok)
    {
      continue;
    }
    ++cands;
    if (!quadConvex(p, q))
    {
      continue;
    }
    ++convex;
    const int f1 = p.eF1[e];
    const double gain = quadEnergy(p, q, edgeOf, f1, false, eps) - quadEnergy(p, q, edgeOf, f1, true, eps);
    if (gain > bestGain)
    {
      bestGain = gain;
    }
    if (gain <= minGain)
    {
      continue;
    }
    ++gainPos;
    const double oldMin = std::min(minAngleDeg(p, p.eF1[e]), minAngleDeg(p, p.eF2[e]));
    const double newMin = std::min(minAngleDeg3(p, q.c1, q.u, q.c2), minAngleDeg3(p, q.c1, q.c2, q.v));
    if (newMin < 20.0 && newMin < oldMin)
    {
      ++sliver;
    }
  }
  std::printf("FLIPDIAG edges=%zu cands=%d convex=%d gainPos=%d bestGain=%.6g sliverRej=%d\n", p.eU.size(), cands,
              convex, gainPos, bestGain, sliver);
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

// Median world-metre length of source contour links (the chart's own vertex spacing scale).
double medianContourLinkM(const SparseChart &chart, const Quantizer &quant)
{
  std::vector<double> len;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &sg : c.segments)
    {
      len.push_back(
          std::hypot(quant.toWorldX(sg.a.x) - quant.toWorldX(sg.b.x), quant.toWorldY(sg.a.y) - quant.toWorldY(sg.b.y)));
    }
  }
  if (len.empty())
  {
    return 100.0;
  }
  std::sort(len.begin(), len.end());
  return len[len.size() / 2];
}

// --- cycle 2: tension-driven Steiner insertion + z-only kink descent -------------------------

// Vertex -> incident face lists (index order; rebuilt after topology changes).
std::vector<std::vector<int>> vertexFaces(const Patch &p)
{
  std::vector<std::vector<int>> vf(p.verts.size());
  for (std::size_t f = 0; f < p.tris.size(); ++f)
  {
    const Triangle &t = p.tris[f];
    vf[static_cast<std::size_t>(t.a)].push_back(static_cast<int>(f));
    vf[static_cast<std::size_t>(t.b)].push_back(static_cast<int>(f));
    vf[static_cast<std::size_t>(t.c)].push_back(static_cast<int>(f));
  }
  return vf;
}

// Sum of tau over the DISTINCT edges of the faces incident to vertex v (its z moves all of them).
double vertexLocalEnergy(const Patch &p, const std::vector<std::vector<int>> &vf, int v, double eps)
{
  int edges[64];
  int n = 0;
  for (const int f : vf[static_cast<std::size_t>(v)])
  {
    for (const int e : p.tE[static_cast<std::size_t>(f)])
    {
      bool seen = false;
      for (int i = 0; i < n; ++i)
      {
        seen = seen || edges[i] == e;
      }
      if (!seen && n < 64)
      {
        edges[n++] = e;
      }
    }
  }
  double s = 0.0;
  for (int i = 0; i < n; ++i)
  {
    s += edgeKink(p, edges[i], eps).tau;
  }
  return s;
}

// One coordinate-descent step for free vertex v: probe fractional bracket steps, keep the best
// strict improvement. Returns true when z moved.
bool descendVertexZ(Patch &p, const std::vector<std::vector<int>> &vf, int v, double eps)
{
  const double lo = p.vLo[static_cast<std::size_t>(v)];
  const double hi = p.vHi[static_cast<std::size_t>(v)];
  const double z0 = p.z[static_cast<std::size_t>(v)];
  double e0 = vertexLocalEnergy(p, vf, v, eps);
  double bestZ = z0;
  double bestE = e0;
  for (const double frac : {0.3, 0.15, 0.05, 0.015})
  {
    const double step = frac * (hi - lo);
    for (const double cand : {z0 - step, z0 + step})
    {
      if (cand <= lo || cand >= hi || cand == z0)
      {
        continue;
      }
      p.z[static_cast<std::size_t>(v)] = cand;
      const double e = vertexLocalEnergy(p, vf, v, eps);
      if (e < bestE - 1e-15)
      {
        bestE = e;
        bestZ = cand;
      }
    }
  }
  p.z[static_cast<std::size_t>(v)] = bestZ;
  return bestZ != z0;
}

// xy coordinate descent for free vertices: try the 8 neighbour grid cells, keep the best strict
// energy improvement that leaves every incident triangle non-degenerate (exact orient2d, CCW,
// min angle not below 5 deg). Deterministic index order, single pass per sweep.
int moveXYSweep(Patch &p, double eps, int maxSweeps)
{
  int moved = 0;
  for (int sweep = 0; sweep < maxSweeps; ++sweep)
  {
    bool any = false;
    const std::vector<std::vector<int>> vf = vertexFaces(p);
    for (int v = p.origCount; v < static_cast<int>(p.verts.size()); ++v)
    {
      const double e0 = vertexLocalEnergy(p, vf, v, eps);
      const Point base = p.verts[static_cast<std::size_t>(v)];
      Point bestPos = base;
      double bestE = e0;
      for (int dx = -1; dx <= 1; ++dx)
      {
        for (int dy = -1; dy <= 1; ++dy)
        {
          if (dx == 0 && dy == 0)
          {
            continue;
          }
          const Point cand{base.x + dx, base.y + dy};
          bool degenerate = false;
          for (const int f : vf[static_cast<std::size_t>(v)])
          {
            const Triangle t = p.tris[static_cast<std::size_t>(f)];
            const auto o2 = [&](int a, int b, int c)
            {
              return orient2d(
                  p.verts[static_cast<std::size_t>(a)] == base ? cand : p.verts[static_cast<std::size_t>(a)],
                  p.verts[static_cast<std::size_t>(b)] == base ? cand : p.verts[static_cast<std::size_t>(b)],
                  p.verts[static_cast<std::size_t>(c)] == base ? cand : p.verts[static_cast<std::size_t>(c)]);
            };
            if (o2(t.a, t.b, t.c) <= 0)
            {
              degenerate = true;
              break;
            }
          }
          if (degenerate)
          {
            continue;
          }
          p.verts[static_cast<std::size_t>(v)] = cand;
          const double e = vertexLocalEnergy(p, vf, v, eps);
          if (e < bestE - 1e-15)
          {
            bestE = e;
            bestPos = cand;
          }
        }
      }
      p.verts[static_cast<std::size_t>(v)] = bestPos;
      if (bestPos.x != base.x || bestPos.y != base.y)
      {
        any = true;
        ++moved;
      }
    }
    if (!any)
    {
      break;
    }
    rebuildEdges(p);
  }
  return moved;
}

// Full z-only coordinate descent over free vertices (index order, until no improvement).
int relaxZSweep(Patch &p, double eps, int maxSweeps)
{
  const std::vector<std::vector<int>> vf = vertexFaces(p);
  int moved = 0;
  for (int sweep = 0; sweep < maxSweeps; ++sweep)
  {
    bool any = false;
    for (int v = p.origCount; v < static_cast<int>(p.verts.size()); ++v)
    {
      if (descendVertexZ(p, vf, v, eps))
      {
        any = true;
        ++moved;
      }
    }
    if (!any)
    {
      break;
    }
  }
  return moved;
}

// Max tau over a face's edges (its insertion priority; 0 when everything is frozen).
double faceTension(const Patch &p, int f, double eps)
{
  double best = 0.0;
  for (const int e : p.tE[static_cast<std::size_t>(f)])
  {
    best = std::max(best, edgeKink(p, e, eps).tau);
  }
  return best;
}

// Snapped centroid strictly inside face f and not an existing vertex, or {-1,-1}.
Point snappedCentroid(const Patch &p, int f, const std::set<std::pair<std::int64_t, std::int64_t>> &taken)
{
  const Triangle &t = p.tris[static_cast<std::size_t>(f)];
  const Point w{static_cast<std::int64_t>(std::llround((static_cast<double>(p.verts[static_cast<std::size_t>(t.a)].x) +
                                                        static_cast<double>(p.verts[static_cast<std::size_t>(t.b)].x) +
                                                        static_cast<double>(p.verts[static_cast<std::size_t>(t.c)].x)) /
                                                       3.0)),
                static_cast<std::int64_t>(std::llround((static_cast<double>(p.verts[static_cast<std::size_t>(t.a)].y) +
                                                        static_cast<double>(p.verts[static_cast<std::size_t>(t.b)].y) +
                                                        static_cast<double>(p.verts[static_cast<std::size_t>(t.c)].y)) /
                                                       3.0))};
  const auto &V = p.verts;
  const auto o = [&V](int a, int b, const Point &q)
  { return orient2d(V[static_cast<std::size_t>(a)], V[static_cast<std::size_t>(b)], q); };
  if (taken.count({w.x, w.y}) > 0 || o(t.a, t.b, w) <= 0 || o(t.b, t.c, w) <= 0 || o(t.c, t.a, w) <= 0)
  {
    return Point{-1, -1};
  }
  return w;
}

struct InsertStats
{
  int kept = 0;
  int rejected = 0;
  int invalid = 0; // no legal snapped centroid at the worst face
  double eBefore = 0.0;
  double eAfter = 0.0;
};

// Greedy residual-tension insertion: insert at the worst-tension face's snapped centroid with the
// Hormann prior height (bracket from the ladder), descend its z, keep only if dE beats mu.
InsertStats tensionInsert(Patch &p, const LevelLines &ll, double eps, double mu, int budget, int sweeps)
{
  InsertStats st;
  st.eBefore = energyStats(p, eps).total;
  std::set<std::pair<std::int64_t, std::int64_t>> taken;
  for (const Point &v : p.verts)
  {
    taken.emplace(v.x, v.y);
  }
  std::vector<bool> blocked(p.tris.size(), false);
  for (int iter = 0; iter < budget; ++iter)
  {
    int worst = -1;
    double worstTau = mu; // faces below the keep-threshold are not worth visiting
    for (std::size_t f = 0; f < p.tris.size(); ++f)
    {
      if (blocked[f] || p.fCrop[f] != 0)
      {
        continue;
      }
      const double t = faceTension(p, static_cast<int>(f), eps);
      if (t > worstTau)
      {
        worstTau = t;
        worst = static_cast<int>(f);
      }
    }
    if (worst < 0)
    {
      break;
    }
    const Point w = snappedCentroid(p, worst, taken);
    if (w.x < 0)
    {
      blocked[static_cast<std::size_t>(worst)] = true;
      ++st.invalid;
      continue;
    }
    const Triangle orig = p.tris[static_cast<std::size_t>(worst)];
    const double zP1 = p.z[static_cast<std::size_t>(orig.a)] * (1.0 / 3.0) +
                       p.z[static_cast<std::size_t>(orig.b)] * (1.0 / 3.0) +
                       p.z[static_cast<std::size_t>(orig.c)] * (1.0 / 3.0);
    const HormannSample hs = hormannAtDepth(ll, {static_cast<double>(w.x), static_cast<double>(w.y)}, zP1);
    double lo = zP1;
    double hi = zP1;
    if (hs.ok)
    {
      lo = std::min(hs.l1, hs.l2);
      hi = std::max(hs.l1, hs.l2);
    }
    const double zW = hs.ok ? std::clamp(hs.c1, lo + 1e-9 * (hi - lo), hi - 1e-9 * (hi - lo)) : zP1;
    std::printf("INSERTV f=%d tau=%.6g hs_ok=%d bracket=(%.3f,%.3f) zP1=%.3f zW=%.3f\n", worst, worstTau, hs.ok ? 1 : 0,
                lo, hi, zP1, zW);
    const int v = static_cast<int>(p.verts.size());
    p.verts.push_back(w);
    p.z.push_back(zW);
    p.vLo.push_back(lo);
    p.vHi.push_back(hi);
    p.vPrior.push_back(zW);
    p.vTether.push_back(0.0);
    p.tris[static_cast<std::size_t>(worst)] = Triangle{orig.a, orig.b, v};
    p.tris.push_back(Triangle{orig.b, orig.c, v});
    p.tris.push_back(Triangle{orig.c, orig.a, v});
    rebuildEdges(p);
    const std::vector<std::vector<int>> vf = vertexFaces(p);
    for (int k = 0; k < sweeps; ++k)
    {
      if (!descendVertexZ(p, vf, v, eps))
      {
        break;
      }
    }
    const double gain = st.eBefore - energyStats(p, eps).total;
    if (gain > mu)
    {
      ++st.kept;
      st.eBefore -= gain;
      taken.emplace(w.x, w.y);
    }
    else
    {
      ++st.rejected;
      p.tris.resize(p.tris.size() - 2);
      p.tris[static_cast<std::size_t>(worst)] = orig;
      p.verts.pop_back();
      p.z.pop_back();
      p.vLo.pop_back();
      p.vHi.pop_back();
      p.vPrior.pop_back();
      p.vTether.pop_back();
      rebuildEdges(p);
      blocked[static_cast<std::size_t>(worst)] = true;
    }
  }
  st.eAfter = energyStats(p, eps).total;
  return st;
}

// --- cycle 3: per-level crossed-edge kink eye + edge-directed insertion ---------------------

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

// Closed-form z for the new vertex w (inside face (a,b,x)) making gradient(a,b,w) PARALLEL to
// gradient of the reference triple (b,a,y): g(z) = A + z*D, cross(g, gRef) = 0. Returns false when
// w's z cannot influence the gradient (|D x gRef| ~ 0).
bool alignZ(const Patch &p, int a, int b, int x, int yRef, double *zOut)
{
  const double ax = wxAt(p, a), ay = wyAt(p, a);
  const double bx = wxAt(p, b), by = wyAt(p, b);
  const double xx = wxAt(p, x), xy = wyAt(p, x);
  const double det = (bx - ax) * (xy - ay) - (by - ay) * (xx - ax);
  if (det == 0.0)
  {
    return false;
  }
  const double za = p.z[static_cast<std::size_t>(a)];
  const double zb = p.z[static_cast<std::size_t>(b)];
  const double zx = p.z[static_cast<std::size_t>(x)];
  // g(zw) = A + zw * D in world-metre gradient space
  const double dX = -(by - ay) / det;
  const double dY = (bx - ax) / det;
  const double aX = ((zb - za) * (xy - ay) - (zx - za) * (by - ay)) / det;
  const double aY = ((zx - za) * (bx - ax) - (zb - za) * (xx - ax)) / det;
  // reference gradient (triangle (b,a,yRef))
  const double rx = wxAt(p, yRef), ry = wyAt(p, yRef);
  const double det2 = (ax - bx) * (ry - by) - (ay - by) * (rx - bx);
  if (det2 == 0.0)
  {
    return false;
  }
  const double za2 = p.z[static_cast<std::size_t>(a)];
  const double zb2 = p.z[static_cast<std::size_t>(b)];
  const double zr = p.z[static_cast<std::size_t>(yRef)];
  const double g2x = ((za2 - zb2) * (ry - by) - (zr - zb2) * (ay - by)) / det2;
  const double g2y = ((zr - zb2) * (ax - bx) - (za2 - zb2) * (rx - bx)) / det2;
  const double dCross = dX * g2y - dY * g2x;
  if (std::fabs(dCross) < 1e-30)
  {
    return false;
  }
  const double aCross = aX * g2y - aY * g2x;
  *zOut = -aCross / dCross;
  return true;
}

// Total unjustified kink count (theta > 30 deg on crossed edges far from source corners) — the
// count objective the keep-rule may trade energy for.
int unjustifiedCount(const Patch &p, double eps, const std::vector<double> &levels,
                     const std::vector<CornerSrc> &corners, double cornerM)
{
  int n = 0;
  for (const double lv : levels)
  {
    const KinkCard c = kinkCardAt(p, lv, eps, corners, cornerM);
    n += c.u45m; // mid-edge unjustified steep kinks = the stitched-turn population
  }
  return n;
}

struct KinkInsertStats
{
  int kept = 0;
  int rejected = 0;
  int invalid = 0;
  double eStart = 0.0;
  double eEnd = 0.0;
};

// One insertion ATTEMPT: placement + fan split + Hormann/aligned z + local descent, patch left
// MUTATED. The caller measures and decides keep (>=1 rule) or undo.
struct InsertAttempt
{
  bool placed = false;
  int vertex = -1;
  int face = -1;
  Triangle orig;
  double gain = 0.0;
};

InsertAttempt attemptInsert(Patch &p, const LevelLines &ll, int f, double eps, int sweeps)
{
  InsertAttempt att;
  const Triangle orig = p.tris[static_cast<std::size_t>(f)];
  double bestTau = 0.0;
  int be = -1;
  for (const int e : p.tE[static_cast<std::size_t>(f)])
  {
    const double t = edgeKink(p, e, eps).tau;
    if (t > bestTau)
    {
      bestTau = t;
      be = e;
    }
  }
  if (be < 0)
  {
    return att;
  }
  const int eu = p.eU[static_cast<std::size_t>(be)], ev = p.eV[static_cast<std::size_t>(be)];
  const double mx = 0.5 * (wxAt(p, eu) + wxAt(p, ev));
  const double my = 0.5 * (wyAt(p, eu) + wyAt(p, ev));
  const double cx = (wxAt(p, orig.a) + wxAt(p, orig.b) + wxAt(p, orig.c)) / 3.0;
  const double cy = (wyAt(p, orig.a) + wyAt(p, orig.b) + wyAt(p, orig.c)) / 3.0;
  const Point w = p.quant.toGrid(mx + 0.2 * (cx - mx), my + 0.2 * (cy - my)); // near-edge hinge
  std::set<std::pair<std::int64_t, std::int64_t>> taken;
  for (const Point &v : p.verts)
  {
    taken.emplace(v.x, v.y);
  }
  const auto &V = p.verts;
  const auto o = [&V](int a, int b, const Point &q)
  { return orient2d(V[static_cast<std::size_t>(a)], V[static_cast<std::size_t>(b)], q); };
  if (taken.count({w.x, w.y}) > 0 || o(orig.a, orig.b, w) <= 0 || o(orig.b, orig.c, w) <= 0 ||
      o(orig.c, orig.a, w) <= 0)
  {
    return att;
  }
  const double eStart = energyStats(p, eps).total;
  const double zP1 = (p.z[static_cast<std::size_t>(orig.a)] + p.z[static_cast<std::size_t>(orig.b)] +
                      p.z[static_cast<std::size_t>(orig.c)]) /
                     3.0;
  const HormannSample hs = hormannAtDepth(ll, {static_cast<double>(w.x), static_cast<double>(w.y)}, zP1);
  double lo = zP1;
  double hi = zP1;
  if (hs.ok)
  {
    lo = std::min(hs.l1, hs.l2);
    hi = std::max(hs.l1, hs.l2);
  }
  int otherCorner = -1;
  for (const int c : {orig.a, orig.b, orig.c})
  {
    if (c != eu && c != ev)
    {
      otherCorner = c;
    }
  }
  const int nf = otherFace(p, edgeMapOf(p), eu, ev, f);
  const int nc = nf >= 0 ? thirdCornerOfFace(p, nf, eu, ev) : -1;
  double zW = hs.ok ? std::clamp(hs.c1, lo + 1e-9 * (hi - lo), hi - 1e-9 * (hi - lo)) : zP1;
  if (nc >= 0)
  {
    double zAlign = 0.0;
    if (alignZ(p, eu, ev, otherCorner, nc, &zAlign) && zAlign > lo && zAlign < hi)
    {
      zW = zAlign; // direct gradient alignment across the targeted edge
    }
  }
  att.vertex = static_cast<int>(p.verts.size());
  att.face = f;
  att.orig = orig;
  p.verts.push_back(w);
  p.z.push_back(zW);
  p.vLo.push_back(lo);
  p.vHi.push_back(hi);
  p.vPrior.push_back(zW);
  p.vTether.push_back(0.0);
  p.tris[static_cast<std::size_t>(f)] = Triangle{orig.a, orig.b, att.vertex};
  p.tris.push_back(Triangle{orig.b, orig.c, att.vertex});
  p.tris.push_back(Triangle{orig.c, orig.a, att.vertex});
  rebuildEdges(p);
  const std::vector<std::vector<int>> vf = vertexFaces(p);
  for (int k = 0; k < sweeps; ++k)
  {
    if (!descendVertexZ(p, vf, att.vertex, eps))
    {
      break;
    }
  }
  att.gain = eStart - energyStats(p, eps).total;
  att.placed = true;
  return att;
}

void undoInsert(Patch &p, const InsertAttempt &att)
{
  p.tris.resize(p.tris.size() - 2);
  p.tris[static_cast<std::size_t>(att.face)] = att.orig;
  p.verts.pop_back();
  p.z.pop_back();
  p.vLo.pop_back();
  p.vHi.pop_back();
  p.vPrior.pop_back();
  p.vTether.pop_back();
  rebuildEdges(p);
}

// Directed insertion: target the worst UNJUSTIFIED kink on an edge crossed by a chart level; keep
// the insertion if it releases energy (gain > mu) OR reduces the unjustified-kink count.
KinkInsertStats kinkInsert(Patch &p, const LevelLines &ll, double eps, double mu, int budget, int sweeps,
                           const std::vector<double> &levels, const std::vector<CornerSrc> &corners, double cornerM)
{
  KinkInsertStats st;
  st.eStart = energyStats(p, eps).total;
  std::set<std::pair<int, int>> blocked; // canonical vertex pairs — edge ids shift after rebuilds
  for (int iter = 0; iter < budget; ++iter)
  {
    int worstE = -1;
    double worstScore = 1e-9;
    for (std::size_t e = 0; e < p.eU.size(); ++e)
    {
      const auto key = std::make_pair(std::min(p.eU[e], p.eV[e]), std::max(p.eU[e], p.eV[e]));
      if (blocked.count(key) > 0)
      {
        continue;
      }
      const int eid = static_cast<int>(e);
      const EdgeKink k = edgeKink(p, eid, eps);
      if (edgeFrozen(p, eid) || k.phiDeg <= 30.0)
      {
        continue;
      }
      const int u = p.eU[e], v = p.eV[e];
      const double zlo = std::min(p.z[u], p.z[v]);
      const double zhi = std::max(p.z[u], p.z[v]);
      bool crossed = false;
      for (const double lv : levels)
      {
        const double t = (lv - zlo) / (zhi - zlo);
        crossed = crossed || (zlo <= lv && lv < zhi && t >= 0.2 && t <= 0.8); // mid-edge crossings only
      }
      if (!crossed)
      {
        continue;
      }
      const double mx = 0.5 * (wxAt(p, u) + wxAt(p, v));
      const double my = 0.5 * (wyAt(p, u) + wyAt(p, v));
      double cdDummy = 0.0;
      const double cd = nearestCornerM(corners, mx, my, &cdDummy);
      if (!corners.empty() && cd <= cornerM)
      {
        continue; // justified: the source chart itself turns here
      }
      if (k.phiDeg > worstScore)
      {
        worstScore = k.phiDeg;
        worstE = eid;
      }
    }
    if (worstE < 0)
    {
      break;
    }
    const int uBefore = unjustifiedCount(p, eps, levels, corners, cornerM);
    bool done = false;
    for (const int f : {p.eF1[static_cast<std::size_t>(worstE)], p.eF2[static_cast<std::size_t>(worstE)]})
    {
      if (f < 0 || p.fCrop[static_cast<std::size_t>(f)] != 0)
      {
        continue;
      }
      InsertAttempt att = attemptInsert(p, ll, f, eps, sweeps);
      if (!att.placed)
      {
        continue;
      }
      const int uAfter = unjustifiedCount(p, eps, levels, corners, cornerM);
      if (att.gain > mu || uAfter < uBefore)
      {
        done = true;
        ++st.kept;
        break;
      }
      undoInsert(p, att);
    }
    if (!done)
    {
      ++st.rejected;
      blocked.emplace(std::min(p.eU[static_cast<std::size_t>(worstE)], p.eV[static_cast<std::size_t>(worstE)]),
                      std::max(p.eU[static_cast<std::size_t>(worstE)], p.eV[static_cast<std::size_t>(worstE)]));
    }
  }
  st.eEnd = energyStats(p, eps).total;
  return st;
}

// --- greedy free-edge split + immediate local relaxation (backlog/glm/greedy_edge_split) ------
//
// Objective: EU = sum over free interior edges of |dz| * phi (NO /d). A split at the snapped
// midpoint with z = 0.5(zA+zB) is surface-invariant on the P1 TIN, so the pay-off is entirely in
// the immediate local relaxation: z descent inside the edge bracket, convexity/guard-checked
// flips, and (optional) xy nudges. Everything below is deterministic (ordered containers).

using EdgeKey = std::pair<int, int>;

EdgeKey canonEdge(int a, int b) { return {std::min(a, b), std::max(a, b)}; }

struct SplitParams
{
  int budget = 0;
  std::string order = "tau"; // tau | len | sliver
  double mu = 0.0;
  bool relaxZ = true;
  bool flip = true;
  double flipGain = 0.0;
  bool flipSliver = false; // only repair faces below 20 deg (mesh quality, not energy)
  bool xy = false;
  double xySteps = 1.0;
  double tether = 0.0; // absolute prior weight (1/m^2); lab ablation
  double sigma = 0.0;  // dimensionless: prior std as a fraction of the bracket span (0 = off)
  double muRel = 0.0;  // dimensionless point cost: keep iff gain > muRel * EU0 / freeEdges
  double zFrac = 1.0;
  bool batch = false;
  double minLenM = 0.0;
  std::string place = "mid";
};

struct SplitCtx
{
  SplitParams pr;
  double eps = 0.0;
  std::set<std::pair<std::int64_t, std::int64_t>> taken;
};

struct SplitStats
{
  int kept = 0, rejected = 0, invalid = 0, attempts = 0;
  int zMoves = 0, flips = 0, xyMoves = 0;
  double e0 = 0.0, e1 = 0.0;
  double gainBatch = 0.0; // batch-mode post-hoc relaxation gain (already inside e0 -> e1)
  double seconds = 0.0;
};

// Undo journal: only writes are recorded, so an attempt costs O(local ops) to roll back.
struct UndoLog
{
  std::size_t triCount = 0;
  std::size_t vertCount = 0;
  std::vector<std::pair<int, Triangle>> tris;
  struct VState
  {
    int v = 0;
    Point pos;
    double z = 0.0;
  };
  std::vector<VState> verts;
};

void setTri(Patch &p, UndoLog &u, int f, const Triangle &t)
{
  u.tris.emplace_back(f, p.tris[static_cast<std::size_t>(f)]);
  p.tris[static_cast<std::size_t>(f)] = t;
}

void setZ(Patch &p, UndoLog &u, int v, double z)
{
  u.verts.push_back({v, p.verts[static_cast<std::size_t>(v)], p.z[static_cast<std::size_t>(v)]});
  p.z[static_cast<std::size_t>(v)] = z;
}

void setPos(Patch &p, UndoLog &u, int v, const Point &q)
{
  u.verts.push_back({v, p.verts[static_cast<std::size_t>(v)], p.z[static_cast<std::size_t>(v)]});
  p.verts[static_cast<std::size_t>(v)] = q;
}

void undoPatch(Patch &p, const UndoLog &u)
{
  if (std::getenv("LL_GS_CHECK") != nullptr)
  {
    std::fprintf(stderr, "UNDO triCount=%zu vertCount=%zu writes=%zu:", u.triCount, u.vertCount, u.tris.size());
    for (const auto &kv : u.tris)
    {
      std::fprintf(stderr, " %d", kv.first);
    }
    std::fprintf(stderr, "\n");
  }
  p.tris.resize(u.triCount);
  // Reverse replay: the same face can be written more than once; only the oldest value is right.
  for (auto it = u.tris.rbegin(); it != u.tris.rend(); ++it)
  {
    if (it->first < static_cast<int>(p.tris.size()))
    {
      p.tris[static_cast<std::size_t>(it->first)] = it->second;
    }
  }
  for (auto it = u.verts.rbegin(); it != u.verts.rend(); ++it)
  {
    if (it->v < static_cast<int>(u.vertCount))
    {
      p.verts[static_cast<std::size_t>(it->v)] = it->pos;
      p.z[static_cast<std::size_t>(it->v)] = it->z;
    }
  }
  p.verts.resize(u.vertCount);
  p.z.resize(u.vertCount);
  p.vLo.resize(u.vertCount);
  p.vHi.resize(u.vertCount);
  p.vPrior.resize(u.vertCount);
  p.vTether.resize(u.vertCount);
  rebuildEdges(p);
}

double edgeLenM(const Patch &p, int e)
{
  const int u = p.eU[static_cast<std::size_t>(e)];
  const int v = p.eV[static_cast<std::size_t>(e)];
  return std::hypot(wxAt(p, u) - wxAt(p, v), wyAt(p, u) - wyAt(p, v));
}

// Diagnostic eye (LL_GS_CHECK=1): count non-CCW faces and name the operation that broke them.
int countInverted(const Patch &p)
{
  int n = 0;
  for (const Triangle &t : p.tris)
  {
    if (orient2d(p.verts[static_cast<std::size_t>(t.a)], p.verts[static_cast<std::size_t>(t.b)],
                 p.verts[static_cast<std::size_t>(t.c)]) <= 0)
    {
      ++n;
    }
  }
  return n;
}

void debugCheck(const Patch &p, const char *tag)
{
  if (std::getenv("LL_GS_CHECK") == nullptr)
  {
    return;
  }
  const int n = countInverted(p);
  if (n > 0)
  {
    for (std::size_t f = 0; f < p.tris.size(); ++f)
    {
      const Triangle &t = p.tris[f];
      const Point &A = p.verts[static_cast<std::size_t>(t.a)];
      const Point &B = p.verts[static_cast<std::size_t>(t.b)];
      const Point &C = p.verts[static_cast<std::size_t>(t.c)];
      if (orient2d(A, B, C) <= 0)
      {
        std::fprintf(stderr, "INV %s n=%d tris=%zu f=%zu tri=(%d:%lld,%lld|%d:%lld,%lld|%d:%lld,%lld)\n", tag, n,
                     p.tris.size(), f, t.a, static_cast<long long>(A.x), static_cast<long long>(A.y), t.b,
                     static_cast<long long>(B.x), static_cast<long long>(B.y), t.c, static_cast<long long>(C.x),
                     static_cast<long long>(C.y));
        break;
      }
    }
  }
}

double sumPairsU(const Patch &p, const std::map<EdgeKey, int> &edgeOf, const std::set<EdgeKey> &keys, double eps)
{
  double s = 0.0;
  for (const EdgeKey &k : keys)
  {
    const auto it = edgeOf.find(k);
    if (it == edgeOf.end())
    {
      continue;
    }
    s += edgeKink(p, it->second, eps).tauU;
  }
  return s;
}

std::set<EdgeKey> pairsOfFaces(const Patch &p, std::initializer_list<int> faces)
{
  std::set<EdgeKey> keys;
  for (const int f : faces)
  {
    const Triangle &t = p.tris[static_cast<std::size_t>(f)];
    keys.insert(canonEdge(t.a, t.b));
    keys.insert(canonEdge(t.b, t.c));
    keys.insert(canonEdge(t.c, t.a));
  }
  return keys;
}

// A queue node ordered by score (descending) then canonical vertex pair (deterministic ties).
struct TauNode
{
  double score = 0.0;
  EdgeKey key;
};

struct TauNodeLess
{
  bool operator()(const TauNode &a, const TauNode &b) const
  {
    if (a.score != b.score)
    {
      return a.score > b.score;
    }
    return a.key < b.key;
  }
};

class TauQueue
{
public:
  void set(const EdgeKey &k, double score)
  {
    const auto it = cur_.find(k);
    if (it != cur_.end())
    {
      if (it->second == score)
      {
        return;
      }
      nodes_.erase(TauNode{it->second, k});
      cur_.erase(it);
    }
    if (score > 0.0)
    {
      cur_.emplace(k, score);
      nodes_.insert(TauNode{score, k});
    }
  }
  [[nodiscard]] bool top(TauNode *out) const
  {
    if (nodes_.empty())
    {
      return false;
    }
    *out = *nodes_.begin();
    return true;
  }
  void pop(const EdgeKey &k) { set(k, 0.0); }
  [[nodiscard]] std::size_t size() const { return nodes_.size(); }

private:
  std::set<TauNode, TauNodeLess> nodes_;
  std::map<EdgeKey, double> cur_;
};

// The queue score of a free edge. tau = unnormalised kink energy; len = world length of a kinked
// edge; sliver = length weighted by how far the worse incident face is below 20 degrees.
double splitScore(const Patch &p, int e, const SplitParams &pr, double eps)
{
  if (pr.order == "len")
  {
    return edgeKink(p, e, eps).tauU > 0.0 ? edgeLenM(p, e) : 0.0;
  }
  if (pr.order == "sliver")
  {
    const double bad = std::max(0.0, 20.0 - std::min(minAngleDeg(p, p.eF1[static_cast<std::size_t>(e)]),
                                                     p.eF2[static_cast<std::size_t>(e)] >= 0
                                                         ? minAngleDeg(p, p.eF2[static_cast<std::size_t>(e)])
                                                         : 180.0));
    return bad > 0.0 ? edgeLenM(p, e) * bad / 20.0 : 0.0;
  }
  return edgeKink(p, e, eps).tauU;
}

double keyScore(const Patch &p, const EdgeKey &k, const std::map<EdgeKey, int> &edgeOf, const SplitParams &pr,
                double eps)
{
  const auto it = edgeOf.find(k);
  if (it == edgeOf.end() || edgeFrozen(p, it->second))
  {
    return 0.0;
  }
  return splitScore(p, it->second, pr, eps);
}

void resetQueue(TauQueue &q, const Patch &p, const SplitParams &pr, double eps)
{
  for (std::size_t e = 0; e < p.eU.size(); ++e)
  {
    const int eid = static_cast<int>(e);
    if (edgeFrozen(p, eid))
    {
      continue;
    }
    const double s = splitScore(p, eid, pr, eps);
    if (s > 0.0)
    {
      q.set(canonEdge(p.eU[e], p.eV[e]), s);
    }
  }
}

// Split the free edge at a snapped midpoint (or a hinge 20% toward the quad centroid). Atomic:
// every orientation is validated on the integer grid before any write. Returns the new vertex or
// -1. `structGain` is the exact EU drop of the topology change alone (before relaxation).
struct SplitOut
{
  int w = -1;
  int a = -1, b = -1, c1 = -1, c2 = -1;
  double structGain = 0.0;
};

SplitOut splitFreeEdge(Patch &p, const EdgeKey &key, const SplitCtx &ctx, const std::map<EdgeKey, int> &edgeOf,
                       UndoLog &u)
{
  SplitOut out;
  const auto it = edgeOf.find(key);
  if (it == edgeOf.end() || edgeFrozen(p, it->second))
  {
    return out;
  }
  const int e = it->second;
  if (edgeLenM(p, e) < ctx.pr.minLenM)
  {
    return out; // never split an edge shorter than the declared floor (Goodhart micro-sliver guard)
  }
  const QuadCand q = quadOfEdge(p, e);
  if (!q.ok || !quadConvex(p, q))
  {
    return out;
  }
  const int a = q.u, b = q.v, c1 = q.c1, c2 = q.c2;
  const double mx = 0.5 * (wxAt(p, a) + wxAt(p, b));
  const double my = 0.5 * (wyAt(p, a) + wyAt(p, b));
  double px = mx;
  double py = my;
  if (ctx.pr.place == "hinge")
  {
    // 20% from the edge midpoint toward the quad centroid.
    px = 0.8 * mx + 0.05 * (wxAt(p, a) + wxAt(p, b) + wxAt(p, c1) + wxAt(p, c2));
    py = 0.8 * my + 0.05 * (wyAt(p, a) + wyAt(p, b) + wyAt(p, c1) + wyAt(p, c2));
  }
  Point w = p.quant.toGrid(px, py);
  const auto &V = p.verts;
  const Point &va = V[static_cast<std::size_t>(a)];
  const Point &vb = V[static_cast<std::size_t>(b)];
  const Point &vc1 = V[static_cast<std::size_t>(c1)];
  const Point &vc2 = V[static_cast<std::size_t>(c2)];
  const auto okQuad = [&](const Point &q)
  {
    return orient2d(va, q, vc1) > 0 && orient2d(q, vb, vc1) > 0 && orient2d(vb, q, vc2) > 0 && orient2d(q, va, vc2) > 0;
  };
  if ((w.x == va.x && w.y == va.y) || (w.x == vb.x && w.y == vb.y))
  {
    return out;
  }
  if (ctx.pr.place == "hinge" && !okQuad(w))
  {
    w = p.quant.toGrid(mx, my); // degenerate hinge -> midpoint
  }
  if (ctx.taken.count({w.x, w.y}) > 0 || !okQuad(w))
  {
    return out;
  }
  if (std::getenv("LL_GS_CHECK") != nullptr)
  {
    std::fprintf(stderr, "SPLIT a=%d b=%d c1=%d c2=%d w=(%lld,%lld) f1=%d f2=%d o=%lld,%lld,%lld,%lld\n", a, b, c1, c2,
                 static_cast<long long>(w.x), static_cast<long long>(w.y), p.eF1[static_cast<std::size_t>(e)],
                 p.eF2[static_cast<std::size_t>(e)], static_cast<long long>(orient2d(va, w, vc1)),
                 static_cast<long long>(orient2d(w, vb, vc1)), static_cast<long long>(orient2d(vb, w, vc2)),
                 static_cast<long long>(orient2d(w, va, vc2)));
  }
  const double lo = std::min(p.z[static_cast<std::size_t>(a)], p.z[static_cast<std::size_t>(b)]);
  const double hi = std::max(p.z[static_cast<std::size_t>(a)], p.z[static_cast<std::size_t>(b)]);
  if (!(hi > lo))
  {
    return out;
  }
  const int f1 = p.eF1[static_cast<std::size_t>(e)];
  const int f2 = p.eF2[static_cast<std::size_t>(e)];
  const std::set<EdgeKey> before = pairsOfFaces(p, {f1, f2});
  const double beforeSum = sumPairsU(p, edgeOf, before, ctx.eps);
  const int nv = static_cast<int>(p.verts.size());
  const int f3 = static_cast<int>(p.tris.size());
  u.triCount = p.tris.size();
  u.vertCount = p.verts.size();
  p.verts.push_back(w);
  p.z.push_back(0.5 * (p.z[static_cast<std::size_t>(a)] + p.z[static_cast<std::size_t>(b)]));
  p.vLo.push_back(lo);
  p.vHi.push_back(hi);
  p.vPrior.push_back(p.z.back());
  const double relW = ctx.pr.sigma > 0.0 ? 1.0 / (ctx.pr.sigma * (hi - lo)) / (ctx.pr.sigma * (hi - lo)) : 0.0;
  p.vTether.push_back(ctx.pr.tether + relW);
  setTri(p, u, f1, Triangle{a, nv, c1});
  setTri(p, u, f2, Triangle{nv, b, c1});
  p.tris.push_back(Triangle{b, nv, c2});
  p.tris.push_back(Triangle{nv, a, c2});
  rebuildEdges(p);
  debugCheck(p, "split");
  if (std::getenv("LL_GS_CHECK") != nullptr && countInverted(p) > 0)
  {
    const Triangle t1 = p.tris[static_cast<std::size_t>(f1)];
    const Triangle t2 = p.tris[static_cast<std::size_t>(f2)];
    const Triangle t3 = p.tris[static_cast<std::size_t>(f3)];
    const Triangle t4 = p.tris[static_cast<std::size_t>(f3 + 1)];
    std::fprintf(stderr, "  WROTE f1=%d(%d,%d,%d) f2=%d(%d,%d,%d) f3=%d(%d,%d,%d) f4=%d(%d,%d,%d)\n", f1, t1.a, t1.b,
                 t1.c, f2, t2.a, t2.b, t2.c, f3, t3.a, t3.b, t3.c, f3 + 1, t4.a, t4.b, t4.c);
  }
  const std::map<EdgeKey, int> afterEdgeOf = edgeMapOf(p);
  const std::set<EdgeKey> after = pairsOfFaces(p, {f1, f2, f3, f3 + 1});
  out.structGain = beforeSum - sumPairsU(p, afterEdgeOf, after, ctx.eps);
  out.w = nv;
  out.a = a;
  out.b = b;
  out.c1 = c1;
  out.c2 = c2;
  return out;
}

// Local EU of vertex v over the distinct edges of its incident faces (+ optional tether to prior).
double vertexEnergyU(const Patch &p, const std::vector<std::vector<int>> &vf, const std::map<EdgeKey, int> &edgeOf,
                     int v, double eps)
{
  std::set<EdgeKey> keys;
  for (const int f : vf[static_cast<std::size_t>(v)])
  {
    for (const int e : p.tE[static_cast<std::size_t>(f)])
    {
      keys.insert(canonEdge(p.eU[static_cast<std::size_t>(e)], p.eV[static_cast<std::size_t>(e)]));
    }
  }
  double s = sumPairsU(p, edgeOf, keys, eps);
  const double tether = p.vTether[static_cast<std::size_t>(v)];
  if (tether > 0.0)
  {
    const double d = p.z[static_cast<std::size_t>(v)] - p.vPrior[static_cast<std::size_t>(v)];
    s += tether * d * d;
  }
  return s;
}

// One strict euclidean/ladder-bracket z descent probe for free vertex v. Returns the EU drop.
double descendZOne(Patch &p, const std::vector<std::vector<int>> &vf, const std::map<EdgeKey, int> &edgeOf, int v,
                   double eps, double zFrac, UndoLog &u)
{
  const double lo = p.vLo[static_cast<std::size_t>(v)];
  const double hi = p.vHi[static_cast<std::size_t>(v)];
  if (!(hi > lo))
  {
    return 0.0;
  }
  const double z0 = p.z[static_cast<std::size_t>(v)];
  const double prior = p.vPrior[static_cast<std::size_t>(v)];
  const double lim = zFrac * (hi - lo);
  const double e0 = vertexEnergyU(p, vf, edgeOf, v, eps);
  double bestZ = z0;
  double bestE = e0;
  for (const double frac : {0.5, 0.25, 0.1, 0.03, 0.01})
  {
    const double step = frac * (hi - lo);
    for (const double cand : {z0 - step, z0 + step})
    {
      if (cand <= lo || cand >= hi || cand == z0 || std::fabs(cand - prior) > lim + 1e-12)
      {
        continue;
      }
      p.z[static_cast<std::size_t>(v)] = cand;
      const double e = vertexEnergyU(p, vf, edgeOf, v, eps);
      if (e < bestE - 1e-15)
      {
        bestE = e;
        bestZ = cand;
      }
    }
  }
  p.z[static_cast<std::size_t>(v)] = z0;
  if (bestZ == z0)
  {
    return 0.0;
  }
  setZ(p, u, v, bestZ);
  return e0 - bestE;
}

// One xy probe for free vertex v: 8 directions at +-step grid cells, exact orient2d validity on
// every incident triangle, strict EU improvement only. Returns the EU drop.
double moveXYOne(Patch &p, const std::vector<std::vector<int>> &vf, const std::map<EdgeKey, int> &edgeOf, int v,
                 double eps, int step, UndoLog &u)
{
  const Point base = p.verts[static_cast<std::size_t>(v)];
  const double e0 = vertexEnergyU(p, vf, edgeOf, v, eps);
  Point bestPos = base;
  double bestE = e0;
  for (int dx = -1; dx <= 1; ++dx)
  {
    for (int dy = -1; dy <= 1; ++dy)
    {
      if (dx == 0 && dy == 0)
      {
        continue;
      }
      const Point cand{base.x + static_cast<std::int64_t>(dx) * step, base.y + static_cast<std::int64_t>(dy) * step};
      bool degenerate = false;
      for (const int f : vf[static_cast<std::size_t>(v)])
      {
        const Triangle &t = p.tris[static_cast<std::size_t>(f)];
        const auto vv = [&p, v, &base, &cand](int a)
        { return p.verts[static_cast<std::size_t>(a)] == base ? cand : p.verts[static_cast<std::size_t>(a)]; };
        if (orient2d(vv(t.a), vv(t.b), vv(t.c)) <= 0)
        {
          degenerate = true;
          break;
        }
      }
      if (degenerate)
      {
        continue;
      }
      p.verts[static_cast<std::size_t>(v)] = cand;
      const double e = vertexEnergyU(p, vf, edgeOf, v, eps);
      if (e < bestE - 1e-15)
      {
        bestE = e;
        bestPos = cand;
      }
    }
  }
  p.verts[static_cast<std::size_t>(v)] = base;
  if (bestPos == base)
  {
    return 0.0;
  }
  setPos(p, u, v, bestPos);
  return e0 - bestE;
}

// Local flip pass seeded by the affected faces. Every accepted flip's global EU change equals its
// 5-edge quad change exactly; the same 20-degree Rippa guard as the global path is applied.
int localFlipPass(Patch &p, const std::vector<int> &seeds, double eps, double minGain, bool sliverOnly, int maxFlips,
                  UndoLog &u, double *delta, std::set<EdgeKey> &tracked)
{
  int flips = 0;
  bool again = true;
  while (again && flips < maxFlips)
  {
    again = false;
    const std::map<EdgeKey, int> edgeOf = edgeMapOf(p);
    const std::vector<std::vector<int>> vf = vertexFaces(p);
    std::set<int> cands;
    for (const int s : seeds)
    {
      for (const int f : vf[static_cast<std::size_t>(s)])
      {
        for (const int e : p.tE[static_cast<std::size_t>(f)])
        {
          cands.insert(e);
        }
      }
    }
    for (const int e : cands)
    {
      const QuadCand q = quadOfEdge(p, e);
      if (!q.ok || !quadConvex(p, q))
      {
        continue;
      }
      const int f1 = p.eF1[static_cast<std::size_t>(e)];
      const int f2 = p.eF2[static_cast<std::size_t>(e)];
      const double oldE = quadEnergy(p, q, edgeOf, f1, false, eps, true);
      const double newE = quadEnergy(p, q, edgeOf, f1, true, eps, true);
      if (oldE - newE <= minGain)
      {
        continue;
      }
      const double oldMin = std::min(minAngleDeg(p, f1), minAngleDeg(p, f2));
      const double newMin = std::min(minAngleDeg3(p, q.c1, q.u, q.c2), minAngleDeg3(p, q.c1, q.c2, q.v));
      if (sliverOnly && !(oldMin < 20.0 && newMin > oldMin + 1e-9))
      {
        continue;
      }
      if (newMin < 20.0 && newMin < oldMin)
      {
        continue;
      }
      tracked.insert(canonEdge(q.u, q.v));
      setTri(p, u, f1, Triangle{q.c1, q.u, q.c2});
      setTri(p, u, f2, Triangle{q.c1, q.c2, q.v});
      *delta += oldE - newE;
      ++flips;
      again = true;
      rebuildEdges(p);
      debugCheck(p, "flip");
      break;
    }
  }
  return flips;
}

void collectRegionKeys(const Patch &p, const std::vector<std::vector<int>> &vf, const std::vector<int> &seeds,
                       std::set<EdgeKey> &out)
{
  for (const int s : seeds)
  {
    for (const int f : vf[static_cast<std::size_t>(s)])
    {
      for (const int e : p.tE[static_cast<std::size_t>(f)])
      {
        out.insert(canonEdge(p.eU[static_cast<std::size_t>(e)], p.eV[static_cast<std::size_t>(e)]));
      }
    }
  }
}

// Immediate local relaxation around the inserted vertex: z descent, flips, optional xy; two sweeps.
double relaxNeighborhood(Patch &p, const std::vector<int> &seeds, const SplitCtx &ctx, UndoLog &u, SplitStats &st,
                         std::set<EdgeKey> &tracked)
{
  double gain = 0.0;
  const int stepCells = std::max(1, static_cast<int>(std::lround(ctx.pr.xySteps)));
  for (int sweep = 0; sweep < 2; ++sweep)
  {
    bool changed = false;
    if (ctx.pr.relaxZ)
    {
      const std::vector<std::vector<int>> vf = vertexFaces(p);
      const std::map<EdgeKey, int> edgeOf = edgeMapOf(p);
      for (const int v : seeds)
      {
        if (v < p.origCount)
        {
          continue;
        }
        const double d = descendZOne(p, vf, edgeOf, v, ctx.eps, ctx.pr.zFrac, u);
        if (d != 0.0)
        {
          gain += d;
          ++st.zMoves;
          changed = true;
          debugCheck(p, "z");
        }
      }
    }
    if (ctx.pr.flip)
    {
      double fd = 0.0;
      const int n = localFlipPass(p, seeds, ctx.eps, ctx.pr.flipGain, ctx.pr.flipSliver, 24, u, &fd, tracked);
      if (n > 0)
      {
        gain += fd;
        st.flips += n;
        changed = true;
      }
    }
    if (ctx.pr.xy)
    {
      const std::vector<std::vector<int>> vf = vertexFaces(p);
      const std::map<EdgeKey, int> edgeOf = edgeMapOf(p);
      for (const int v : seeds)
      {
        if (v < p.origCount)
        {
          continue;
        }
        const double d = moveXYOne(p, vf, edgeOf, v, ctx.eps, stepCells, u);
        if (d != 0.0)
        {
          gain += d;
          ++st.xyMoves;
          changed = true;
        }
      }
    }
    if (!changed)
    {
      break;
    }
  }
  return gain;
}

struct Attempt
{
  bool placed = false;
  double gain = 0.0;
  std::vector<int> seeds;
};

Attempt attemptGreedySplit(Patch &p, const EdgeKey &key, SplitCtx &ctx, const std::map<EdgeKey, int> &edgeOf,
                           UndoLog &u, SplitStats &st, std::set<EdgeKey> &tracked)
{
  Attempt att;
  const SplitOut so = splitFreeEdge(p, key, ctx, edgeOf, u);
  if (so.w < 0)
  {
    return att;
  }
  att.placed = true;
  att.gain = so.structGain;
  att.seeds = {so.w, so.a, so.b, so.c1, so.c2};
  std::sort(att.seeds.begin(), att.seeds.end());
  att.gain += relaxNeighborhood(p, att.seeds, ctx, u, st, tracked);
  return att;
}

void refreshQueue(TauQueue &q, const Patch &p, const SplitCtx &ctx, const std::set<EdgeKey> &tracked,
                  const std::vector<int> &seeds)
{
  std::set<EdgeKey> keys = tracked;
  const std::vector<std::vector<int>> vf = vertexFaces(p);
  collectRegionKeys(p, vf, seeds, keys);
  const std::map<EdgeKey, int> edgeOf = edgeMapOf(p);
  for (const EdgeKey &k : keys)
  {
    q.set(k, keyScore(p, k, edgeOf, ctx.pr, ctx.eps));
  }
}

// Global unnormalised relaxation for the batch ablation (insert first, relax once).
double globalRelaxU(Patch &p, const SplitCtx &ctx, SplitStats &st)
{
  double gain = 0.0;
  UndoLog drop; // batch relaxation is never rolled back
  drop.triCount = p.tris.size();
  drop.vertCount = p.verts.size();
  for (int sweep = 0; sweep < 3; ++sweep)
  {
    bool changed = false;
    const std::vector<std::vector<int>> vf = vertexFaces(p);
    const std::map<EdgeKey, int> edgeOf = edgeMapOf(p);
    if (ctx.pr.relaxZ)
    {
      for (int v = p.origCount; v < static_cast<int>(p.verts.size()); ++v)
      {
        const double d = descendZOne(p, vf, edgeOf, v, ctx.eps, ctx.pr.zFrac, drop);
        if (d != 0.0)
        {
          gain += d;
          ++st.zMoves;
          changed = true;
        }
      }
    }
    if (ctx.pr.flip)
    {
      std::set<EdgeKey> tracked;
      double fd = 0.0;
      std::vector<int> all;
      for (int v = 0; v < static_cast<int>(p.verts.size()); ++v)
      {
        all.push_back(v);
      }
      const int n = localFlipPass(p, all, ctx.eps, ctx.pr.flipGain, ctx.pr.flipSliver, 100000, drop, &fd, tracked);
      if (n > 0)
      {
        gain += fd;
        st.flips += n;
        changed = true;
      }
    }
    if (!changed)
    {
      break;
    }
  }
  return gain;
}

SplitStats greedySplit(Patch &p, SplitCtx &ctx)
{
  SplitStats st;
  const auto t0 = std::chrono::steady_clock::now();
  const EnergyStats est0 = energyStats(p, ctx.eps);
  st.e0 = est0.totalU;
  const double muEff = ctx.pr.mu + ctx.pr.muRel * st.e0 / static_cast<double>(std::max(1, est0.edges));
  TauQueue q;
  resetQueue(q, p, ctx.pr, ctx.eps);
  std::set<EdgeKey> banned;
  while (st.kept < ctx.pr.budget)
  {
    TauNode top;
    if (!q.top(&top))
    {
      break;
    }
    if (ctx.pr.order == "len" ? top.score < ctx.pr.minLenM : top.score <= muEff)
    {
      break;
    }
    const EdgeKey key = top.key;
    q.pop(key);
    if (banned.count(key) > 0)
    {
      continue;
    }
    ++st.attempts;
    if (ctx.pr.batch)
    {
      const std::map<EdgeKey, int> edgeOf = edgeMapOf(p);
      UndoLog u;
      const SplitOut so = splitFreeEdge(p, key, ctx, edgeOf, u);
      if (so.w < 0)
      {
        ++st.invalid;
        banned.insert(key);
        continue;
      }
      ctx.taken.insert({p.verts[static_cast<std::size_t>(so.w)].x, p.verts[static_cast<std::size_t>(so.w)].y});
      ++st.kept;
      resetQueue(q, p, ctx.pr, ctx.eps); // batch: the topology moved under the queue
      continue;
    }
    UndoLog u;
    u.triCount = p.tris.size();
    u.vertCount = p.verts.size();
    std::map<EdgeKey, int> edgeOf = edgeMapOf(p);
    std::set<EdgeKey> tracked;
    const Attempt att = attemptGreedySplit(p, key, ctx, edgeOf, u, st, tracked);
    if (!att.placed)
    {
      ++st.invalid;
      banned.insert(key);
      continue;
    }
    if (att.gain > muEff)
    {
      // The inserted vertex is the largest index in the sorted seed list.
      const int wv = *std::max_element(att.seeds.begin(), att.seeds.end());
      ctx.taken.insert({p.verts[static_cast<std::size_t>(wv)].x, p.verts[static_cast<std::size_t>(wv)].y});
      ++st.kept;
      refreshQueue(q, p, ctx, tracked, att.seeds);
    }
    else
    {
      undoPatch(p, u);
      ++st.rejected;
      banned.insert(key);
    }
  }
  if (ctx.pr.batch && st.kept > 0)
  {
    st.gainBatch = globalRelaxU(p, ctx, st);
  }
  st.e1 = energyStats(p, ctx.eps).totalU;
  st.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  return st;
}

void printGreedy(const Patch &p, const SplitStats &st)
{
  int bracket = 0;
  for (int v = p.origCount; v < static_cast<int>(p.verts.size()); ++v)
  {
    const double z = p.z[static_cast<std::size_t>(v)];
    if (z < p.vLo[static_cast<std::size_t>(v)] - 1e-9 || z > p.vHi[static_cast<std::size_t>(v)] + 1e-9)
    {
      ++bracket;
    }
  }
  int movedOrig = 0;
  for (int v = 0; v < p.origCount; ++v)
  {
    if (p.z[static_cast<std::size_t>(v)] != p.vPrior[static_cast<std::size_t>(v)])
    {
      ++movedOrig;
    }
  }
  int inverted = 0;
  for (const Triangle &t : p.tris)
  {
    if (orient2d(p.verts[static_cast<std::size_t>(t.a)], p.verts[static_cast<std::size_t>(t.b)],
                 p.verts[static_cast<std::size_t>(t.c)]) <= 0)
    {
      ++inverted;
    }
  }
  std::printf("GREEDY kept=%d rejected=%d invalid=%d attempts=%d z=%d flips=%d xy=%d EU=%.6g -> %.6g "
              "bracket_violations=%d originals_moved=%d inverted_tris=%d t=%.3fs\n",
              st.kept, st.rejected, st.invalid, st.attempts, st.zMoves, st.flips, st.xyMoves, st.e0, st.e1, bracket,
              movedOrig, inverted, st.seconds);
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
  printKinkCards(p, a.eps, levels, in.corners, a.cornerM);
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
  TurnField tf;
  if (a.allow > 0.0)
  {
    tf.build(in.fullChart, in.quant, std::max(10.0, 0.5 * medianContourLinkM(in.fullChart, in.quant)));
    p.tf = &tf;
    p.allowA = a.allow;
    p.allowR = 2.0 * medianContourLinkM(in.fullChart, in.quant);
  }
  if (a.flipKink)
  {
    flipDiag(p, a.eps, a.flipGain);
    const FlipStats fs = kinkFlips(p, a.eps, a.flipGain, a.flipMax, !a.flipNoGuard, a.topk > 0);
    std::printf("FLIP flips=%d E=%.6g -> %.6g\n", fs.flips, fs.eBefore, fs.eAfter);
  }
  if (a.insertN > 0)
  {
    const LevelLines ll = buildLevelLines(in.chart);
    const InsertStats is = tensionInsert(p, ll, a.eps, a.mu, a.insertN, 12);
    std::printf("INSERT kept=%d rejected=%d invalid=%d E=%.6g -> %.6g\n", is.kept, is.rejected, is.invalid, is.eBefore,
                is.eAfter);
  }
  if (a.relaxZ)
  {
    const int moved = relaxZSweep(p, a.eps, a.sweeps);
    std::printf("RELAXZ moved=%d\n", moved);
  }
  if (a.moveXY)
  {
    const int moved = moveXYSweep(p, a.eps, a.sweeps);
    std::printf("MOVEXY moved=%d\n", moved);
  }
  if (a.insertKinkN > 0)
  {
    const LevelLines ll = buildLevelLines(in.chart);
    p.invd = a.invd;
    const KinkInsertStats ks =
        kinkInsert(p, ll, a.eps, a.mu, a.insertKinkN, 12, chartLevelsUnique(in.chart), in.corners, a.cornerM);
    std::printf("INSERTK kept=%d rejected=%d invalid=%d E=%.6g -> %.6g\n", ks.kept, ks.rejected, ks.invalid, ks.eStart,
                ks.eEnd);
  }
  if (a.gsN > 0)
  {
    SplitCtx ctx;
    ctx.pr.budget = a.gsN;
    ctx.pr.order = a.gsOrder;
    ctx.pr.mu = a.gsMu;
    ctx.pr.muRel = a.gsMuRel;
    ctx.pr.relaxZ = !a.gsNoZ;
    ctx.pr.flip = !a.gsNoFlip;
    ctx.pr.flipGain = a.gsFlipGain;
    ctx.pr.flipSliver = a.gsFlipSliver;
    ctx.pr.xy = a.gsXY;
    ctx.pr.xySteps = a.gsXYSteps;
    ctx.pr.tether = a.gsTether;
    ctx.pr.sigma = a.gsSigma;
    ctx.pr.zFrac = a.gsZFrac;
    ctx.pr.batch = a.gsBatch;
    ctx.pr.minLenM = a.gsMinLen;
    ctx.pr.place = a.gsPlace;
    ctx.eps = a.eps;
    for (const Point &v : p.verts)
    {
      ctx.taken.insert({v.x, v.y});
    }
    const SplitStats gs = greedySplit(p, ctx);
    printGreedy(p, gs);
  }
  reportAll(p, in, a);
  return 0;
}
