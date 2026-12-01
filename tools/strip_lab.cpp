// STRIP LAB (#145): hidden-isobath bench + triptych data. Hold out one charted rung, rebuild the
// TIN without it, reconstruct the rung (`contourLevel`), and report plan-view deviation in WORLD
// METRES for the bracketed strip separately from the unbounded remainder. `tools/plot_strip_lab.py`
// only draws the PLAN/SECTION rows printed here — all geometry is computed in C++.
//
// Usage:
//   strip_lab curvy [--holdout L] [--at WX WY] [--insert WX WY Z | --oracle-at WX WY]
//                   [--window M] [--step M] [--n N] [--strip-refine]
//   strip_lab --chart PATH [same options]        (no truth section; --oracle-at invalid)
//
// --strip-refine (#146): densify the thinned TIN with strip-aware profile-z Steiner points before
// reconstruction. TINB/BEFORE rows keep the naive P1 mesh, TINA/AFTER + LREC/POP rows describe the
// refined mesh; extra ISO/STRIPREFINE stderr rows appear. Default output stays byte-identical.
//
// stderr = numbers only, no verdict. stdout = deterministic plotting rows (META/PLAN/SECTION).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/contour_graph.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "stage4.h"
#include "truth_field.h"
#include "validate/iso_eye.h"
#include "validate/point_probe.h"
#include "validate/strip_bench.h"
#include "validate/surface_diag.h"

using namespace leadline;

namespace
{

struct Args
{
  std::string scene; // "curvy" or "chart"
  std::string chartPath;
  double holdout = 0.0;
  double atX = 0.0;
  double atY = 0.0;
  bool haveAt = false;
  double insertX = 0.0;
  double insertY = 0.0;
  double insertZ = 0.0;
  bool haveInsert = false;
  double oracleX = 0.0;
  double oracleY = 0.0;
  bool haveOracle = false;
  double windowM = 0.0; // 0 = auto from strip width
  double stepM = 10.0;
  int n = 201;
  bool stripRefine = false;
  bool stripRelax = false;
  StripRefineParams strip; // overrides, all defaulted (see --strip-* flags)
  StripRelaxParams relax;  // --relax-alpha (near-sounding tether) / --relax-iters overrides
};

void usage(const char *prog)
{
  std::fprintf(stderr,
               "usage: %s curvy [--holdout L] [--at WX WY] [--insert WX WY Z | --oracle-at WX WY]\n"
               "          [--window M] [--step M] [--n N] [--strip-refine] [--strip-c1]\n"
               "          [--strip-span M] [--strip-spacing M] [--strip-passes N]\n"
               "          [--strip-relax] [--relax-alpha A] [--relax-range M] [--relax-iters N]\n"
               "       %s --chart PATH [same options]   (real chart: --oracle-at invalid)\n",
               prog, prog);
}

bool parseArgs(int argc, char **argv, Args &a)
{
  if (argc < 2)
  {
    return false;
  }
  int i = 1;
  if (std::string(argv[i]) == "--chart")
  {
    if (i + 1 >= argc)
    {
      return false;
    }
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
  for (++i; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--holdout" && i + 1 < argc)
    {
      a.holdout = std::atof(argv[++i]);
    }
    else if (arg == "--at" && i + 2 < argc)
    {
      a.atX = std::atof(argv[++i]);
      a.atY = std::atof(argv[++i]);
      a.haveAt = true;
    }
    else if (arg == "--insert" && i + 3 < argc)
    {
      a.insertX = std::atof(argv[++i]);
      a.insertY = std::atof(argv[++i]);
      a.insertZ = std::atof(argv[++i]);
      a.haveInsert = true;
    }
    else if (arg == "--oracle-at" && i + 2 < argc)
    {
      a.oracleX = std::atof(argv[++i]);

      a.oracleY = std::atof(argv[++i]);
      a.haveOracle = true;
    }
    else if (arg == "--window" && i + 1 < argc)
    {
      a.windowM = std::atof(argv[++i]);
    }
    else if (arg == "--step" && i + 1 < argc)
    {
      a.stepM = std::atof(argv[++i]);
    }
    else if (arg == "--n" && i + 1 < argc)
    {
      a.n = std::atoi(argv[++i]);
    }
    else if (arg == "--strip-refine")
    {
      a.stripRefine = true;
    }
    else if (arg == "--strip-c1")
    {
      a.strip.useC1 = true;
    }
    else if (arg == "--strip-span" && i + 1 < argc)
    {
      a.strip.maxSpanM = std::atof(argv[++i]);
    }
    else if (arg == "--strip-spacing" && i + 1 < argc)
    {
      a.strip.minSpacingM = std::atof(argv[++i]);
    }
    else if (arg == "--strip-passes" && i + 1 < argc)
    {
      a.strip.maxPasses = std::atoi(argv[++i]);
    }
    else if (arg == "--strip-relax")
    {
      a.stripRelax = true;
      a.stripRefine = true; // #147 relaxes the #146 refinement
    }
    else if (arg == "--relax-alpha" && i + 1 < argc)
    {
      a.relax.alphaNear = std::atof(argv[++i]);
    }
    else if (arg == "--relax-range" && i + 1 < argc)
    {
      a.relax.soundingRangeM = std::atof(argv[++i]);
    }
    else if (arg == "--relax-iters" && i + 1 < argc)
    {
      a.relax.iterations = std::atoi(argv[++i]);
    }
    else
    {
      return false;
    }
  }
  if ((a.scene == "chart" && a.haveOracle) || (a.haveInsert && a.haveOracle))
  {
    return false; // no oracle truth on a real chart; insert/oracle are alternative probes
  }
  return a.stepM > 0.0 && a.n >= 2;
}

[[nodiscard]] double truthBilinear(const TruthField &f, double wx, double wy)
{
  const GridSpec &g = f.spec();
  const double fx = std::clamp((wx - g.x0) / g.dx, 0.0, static_cast<double>(g.nx - 1));
  const double fy = std::clamp((wy - g.y0) / g.dy, 0.0, static_cast<double>(g.ny - 1));
  const int i0 = std::min(static_cast<int>(fx), g.nx - 2);
  const int j0 = std::min(static_cast<int>(fy), g.ny - 2);
  const double tx = fx - i0;
  const double ty = fy - j0;
  const double z00 = f.at(i0, j0);
  const double z10 = f.at(i0 + 1, j0);
  const double z01 = f.at(i0, j0 + 1);
  const double z11 = f.at(i0 + 1, j0 + 1);
  return (z00 * (1.0 - tx) + z10 * tx) * (1.0 - ty) + (z01 * (1.0 - tx) + z11 * tx) * ty;
}

[[nodiscard]] std::size_t levelIndex(const std::vector<double> &levels, double level)
{
  for (std::size_t i = 0; i < levels.size(); ++i)
  {
    if (std::abs(levels[i] - level) <= 1e-9)
    {
      return i;
    }
  }
  return levels.size();
}

[[nodiscard]] bool nearestOnLevel(const LevelLines &ll, double level, const std::array<double, 2> &p,
                                  std::array<double, 2> &q)
{
  const std::size_t i = levelIndex(ll.levels, level);
  return i < ll.levels.size() && nearestPointOnLines(ll.byLevel[i], p, q);
}

struct Window
{
  double x0 = 0.0;
  double y0 = 0.0;
  double x1 = 0.0;
  double y1 = 0.0;
};

[[nodiscard]] bool inWindow(const Window &w, double x, double y)
{
  return x >= w.x0 && x <= w.x1 && y >= w.y0 && y <= w.y1;
}

void emitSegments(const char *tag, const std::vector<Segment> &segs, const Quantizer &quant, const Window &w)
{
  for (const Segment &s : segs)
  {
    const double ax = quant.toWorldX(s.a.x);
    const double ay = quant.toWorldY(s.a.y);
    const double bx = quant.toWorldX(s.b.x);
    const double by = quant.toWorldY(s.b.y);
    if (inWindow(w, 0.5 * (ax + bx), 0.5 * (ay + by)))
    {
      std::printf("PLAN %s %.4f %.4f %.4f %.4f\n", tag, ax, ay, bx, by);
    }
  }
}

void emitContourLevel(const SparseChart &chart, double level, const char *tag, const Quantizer &quant, const Window &w)
{

  for (const Contour &c : chart.contours)
  {
    if (std::abs(c.level - level) <= 1e-9)
    {
      emitSegments(tag, c.segments, quant, w);
    }
  }
}

void emitTinEdges(const Stage4Mesh &mesh, const char *tag, const Window &w)
{
  const std::vector<Point> &vs = mesh.tin.ct.mesh.vertices;
  for (const Triangle &t : mesh.tin.ct.mesh.triangles)
  {
    const std::array<std::array<int, 2>, 3> es = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
    for (const std::array<int, 2> &e : es)
    {
      const Point &a = vs[static_cast<std::size_t>(e[0])];
      const Point &b = vs[static_cast<std::size_t>(e[1])];
      const double ax = mesh.quant.toWorldX(a.x);
      const double ay = mesh.quant.toWorldY(a.y);
      const double bx = mesh.quant.toWorldX(b.x);
      const double by = mesh.quant.toWorldY(b.y);
      if (inWindow(w, 0.5 * (ax + bx), 0.5 * (ay + by)))
      {
        std::printf("PLAN %s %.4f %.4f %.4f %.4f\n", tag, ax, ay, bx, by);
      }
    }
  }
}

// Sample one vertical section at world points p + u*t, t in [-half, half]. BEFORE/AFTER/TRUTH are
// printed as separate rows so the plot can freeze one depth axis across both panels.
void emitSection(const Stage4Mesh &before, const Stage4Mesh *after, const TruthField *truth, double px, double py,
                 double ux, double uy, double half, int n, const char *which)
{
  int hintBefore = 0;
  int hintAfter = 0;
  for (int k = 0; k < n; ++k)
  {
    const double t = -half + 2.0 * half * static_cast<double>(k) / static_cast<double>(n - 1);
    const double wx = px + ux * t;
    const double wy = py + uy * t;
    const Point q = before.quant.toGrid(wx, wy);
    if (const std::optional<double> z = sampleDepth(before.tin, before.dcel, q, hintBefore))
    {
      std::printf("SECTION %s BEFORE %.4f %.4f\n", which, t, *z);
      hintBefore = 0; // sampleDepth does not expose the located face; keep the API simple/stable
    }
    if (after != nullptr)
    {
      if (const std::optional<double> z = sampleDepth(after->tin, after->dcel, q, hintAfter))
      {
        std::printf("SECTION %s AFTER %.4f %.4f\n", which, t, *z);
        hintAfter = 0;
      }
    }
    if (truth != nullptr)
    {
      std::printf("SECTION %s TRUTH %.4f %.4f\n", which, t, truthBilinear(*truth, wx, wy));
    }
  }
}

void emitSoundings(const SparseChart &chart, const Window &w)
{
  for (const Sounding &s : chart.soundings)
  {
    const double x = chart.originX + static_cast<double>(s.pos.x) / chart.scaleX;
    const double y = chart.originY + static_cast<double>(s.pos.y) / chart.scaleY;
    if (inWindow(w, x, y))
    {
      std::printf("PLAN SND %.4f %.4f %.4f %d\n", x, y, s.depth, static_cast<int>(s.role));
    }
  }
}

// #146 diagnostic: the inserted free Steiner vertices with their profile-z (world metres).
void emitSteiners(const StripBenchResult &bench, const Quantizer &quant, const Window &w)
{
  for (std::size_t i = 0; i < bench.steinerNodes.size(); ++i)
  {
    const Point &p = bench.steinerNodes[i];
    const double x = quant.toWorldX(p.x);
    const double y = quant.toWorldY(p.y);
    if (inWindow(w, x, y))
    {
      std::printf("PLAN STEINER %.4f %.4f %.4f\n", x, y, bench.steinerDepth[i]);
    }
  }
}

} // namespace

int main(int argc, char **argv)
{
  Args args;
  if (!parseArgs(argc, argv, args))
  {
    usage(argv[0]);
    return 2;
  }

  std::optional<CurvyScene> scene;
  SparseChart chart;
  if (args.scene == "curvy")
  {
    scene = buildCurvyScene();
    chart = scene->chart;
  }
  else
  {
    chart = readChart(args.chartPath);
  }

  StripBenchOptions opts;
  opts.holdoutLevel = args.holdout;
  opts.sampleStepM = args.stepM;
  if (args.stripRelax)
  {
    opts.densify = StripDensify::StripRelax;
    opts.stripParams = args.strip;
    opts.relaxParams = args.relax;
  }
  else if (args.stripRefine)
  {
    opts.densify = StripDensify::StripRefine;
    opts.stripParams = args.strip;
  }
  const StripBenchResult bench = runStripBenchmark(chart, opts);
  if (!bench.mesh.has_value())
  {
    std::fprintf(stderr, "strip_lab: no holdout level (chart needs >= 2 rungs)\n");
    return 1;
  }
  // --strip-refine: the bench mesh is the REFINED surface; the naive P1 mesh is rebuilt as BEFORE.
  std::optional<Stage4Mesh> stripBefore;
  if (args.stripRefine)
  {
    stripBefore = buildMeshFromChart(holdOutLevel(bench.fullChart, bench.holdoutLevel).chart);
  }
  const Stage4Mesh &before = stripBefore.has_value() ? *stripBefore : *bench.mesh;
  const SparseChart &fullChart = bench.fullChart;
  const TruthField *truth = scene.has_value() ? &scene->truth : nullptr;

  // The probe/plot point: explicit probe > explicit --at > bracketed worst deviation > first
  // held-out segment midpoint (bench error is empty for a chart with no reconstruction).
  double px = 0.0;
  double py = 0.0;
  if (args.haveInsert)
  {
    px = args.insertX;
    py = args.insertY;
  }
  else if (args.haveOracle)
  {
    px = args.oracleX;
    py = args.oracleY;
  }
  else if (args.haveAt)
  {
    px = args.atX;
    py = args.atY;
  }
  else if (bench.reconBracketed.n + bench.reconUnbounded.n > 0)
  {
    px = bench.worstAt[0];
    py = bench.worstAt[1];
  }
  else if (!bench.referenceSegments.empty())
  {
    const Segment &s = bench.referenceSegments.front();
    px = 0.5 * (before.quant.toWorldX(s.a.x) + before.quant.toWorldX(s.b.x));
    py = 0.5 * (before.quant.toWorldY(s.a.y) + before.quant.toWorldY(s.b.y));
  }
  else
  {
    std::fprintf(stderr, "strip_lab: no reference geometry to place a section\n");
    return 1;
  }

  const LevelLines ll = buildLevelLines(before.chart);
  const Point pGrid = before.quant.toGrid(px, py);
  const std::array<double, 2> p = {static_cast<double>(pGrid.x), static_cast<double>(pGrid.y)};
  std::array<double, 2> q1Grid{};
  std::array<double, 2> q2Grid{};
  const bool haveQ1 = bench.haveStrip && nearestOnLevel(ll, bench.l1, p, q1Grid);
  const bool haveQ2 = bench.haveStrip && nearestOnLevel(ll, bench.l2, p, q2Grid);
  // `nearestPointOnLines` works in grid doubles; the plot and the window need world metres.
  const std::array<double, 2> q1 =
      haveQ1 ? std::array<double, 2>{before.quant.originX() + q1Grid[0] / before.quant.scaleX(),
                                     before.quant.originY() + q1Grid[1] / before.quant.scaleY()}
             : std::array<double, 2>{};
  const std::array<double, 2> q2 =
      haveQ2 ? std::array<double, 2>{before.quant.originX() + q2Grid[0] / before.quant.scaleX(),
                                     before.quant.originY() + q2Grid[1] / before.quant.scaleY()}
             : std::array<double, 2>{};
  const double stripW = (haveQ1 && haveQ2) ? std::hypot(q2[0] - q1[0], q2[1] - q1[1]) : 0.0;

  // Cross-section direction: normal to the ladder (q1->q2). Without both neighbours, fall back to
  // the normal of the nearest charted segment, so a real chart still gets a meaningful section.
  double crossUx = 1.0;
  double crossUy = 0.0;
  double crossHalf = 0.0;
  if (haveQ1 && haveQ2 && stripW > 1e-9)
  {
    crossUx = (q2[0] - q1[0]) / stripW;
    crossUy = (q2[1] - q1[1]) / stripW;
    crossHalf = 0.62 * stripW;
  }
  else
  {
    double best = 1e300;
    double tx = 1.0;
    double ty = 0.0;
    for (const Contour &c : before.chart.contours)
    {
      for (const Segment &s : c.segments)
      {
        const double ax = before.quant.toWorldX(s.a.x);
        const double ay = before.quant.toWorldY(s.a.y);
        const double bx = before.quant.toWorldX(s.b.x);
        const double by = before.quant.toWorldY(s.b.y);
        const double abx = bx - ax;
        const double aby = by - ay;
        const double len2 = abx * abx + aby * aby;
        if (len2 < 1e-12)
        {
          continue;
        }
        const double tt = std::clamp(((px - ax) * abx + (py - ay) * aby) / len2, 0.0, 1.0);
        const double dx = ax + abx * tt - px;
        const double dy = ay + aby * tt - py;
        const double d2 = dx * dx + dy * dy;
        if (d2 < best)
        {
          best = d2;
          tx = abx / std::sqrt(len2);
          ty = aby / std::sqrt(len2);
        }
      }
    }
    crossUx = -ty;
    crossUy = tx;
  }

  const double windowM =
      args.windowM > 0.0 ? args.windowM : (stripW > 1e-9 ? std::clamp(2.5 * stripW, 200.0, 1200.0) : 400.0);
  if (crossHalf <= 0.0)
  {
    crossHalf = 0.5 * windowM;
  }
  const Window win{px - 0.5 * windowM, py - 0.5 * windowM, px + 0.5 * windowM, py + 0.5 * windowM};
  const double alongUx = -crossUy;
  const double alongUy = crossUx;

  // AFTER surface: insert at the probe point with an explicit z (the oracle height on `curvy`, or a
  // user-supplied height on a real chart). `insertProbe` is the production insertion path, so the
  // section shows exactly what one microscope step does to the surface.
  std::optional<Stage4Mesh> after;
  if (args.haveInsert || args.haveOracle)
  {
    TruthField dummy(GridSpec{1, 1, 0.0, 0.0, 1.0, 1.0}); // Explicit z never reads truth
    const TruthField &probeTruth = truth != nullptr ? *truth : dummy;
    const WallField wf = buildWallField(before.dcel, before.tin);
    const ProbeEnv env{before, wf, ll, probeTruth};
    const double z = args.haveOracle ? truthBilinear(probeTruth, px, py) : args.insertZ;
    PointPick pick = pickAtWorld(before, px, py);
    if (pick.face < 0)
    {
      // Quantizer is per-axis: a 2-grid-unit nudge is 2/scaleX metres in x, 2/scaleY in y.
      const double epsX = 2.0 / before.quant.scaleX();
      const double epsY = 2.0 / before.quant.scaleY();
      for (int ring = 1; ring <= 6 && pick.face < 0; ++ring)
      {
        for (int k = 0; k < 8 && pick.face < 0; ++k)
        {
          const double a = 0.25 * 3.14159265358979323846 * static_cast<double>(k);
          pick = pickAtWorld(before, px + epsX * ring * std::cos(a), py + epsY * ring * std::sin(a));
        }
      }
    }
    if (pick.face >= 0)
    {
      const double sideGrid = std::max(1.0, 0.5 * windowM * std::max(before.quant.scaleX(), before.quant.scaleY()));
      after = insertProbe(env, pick, ZRule::Explicit, z, sideGrid).after;
    }
    else
    {
      std::fprintf(stderr, "strip_lab: insertion point is outside the hull or on an existing node\n");
    }
  }
  if (args.stripRefine)
  {
    after = bench.mesh; // the strip-refined surface replaces the probe insertion as AFTER
  }

  std::printf("META scene=%s holdout=%.6f l1=%.6f l2=%.6f have_strip=%d reach_m=%.6f window_m=%.6f "
              "px=%.4f py=%.4f bracketed=%d after=%d cross_ux=%.6f cross_uy=%.6f cross_half=%.4f\n",
              args.scene.c_str(), bench.holdoutLevel, bench.l1, bench.l2, bench.haveStrip ? 1 : 0, bench.bracketReachM,
              windowM, px, py, bench.worstBracketed ? 1 : 0, after.has_value() ? 1 : 0, crossUx, crossUy, crossHalf);
  std::printf("PLAN WIN %.4f %.4f %.4f %.4f\n", win.x0, win.y0, win.x1, win.y1);
  emitContourLevel(fullChart, bench.holdoutLevel, "LREF", before.quant, win);
  emitContourLevel(fullChart, bench.l1, "L1", before.quant, win);
  emitContourLevel(fullChart, bench.l2, "L2", before.quant, win);
  emitSegments("LREC", bench.reconstruction, before.quant, win);
  emitTinEdges(before, "TINB", win);
  if (after.has_value())
  {
    emitTinEdges(*after, "TINA", win);
  }
  emitSoundings(before.chart, win);
  if (args.stripRefine)
  {
    emitSteiners(bench, before.quant, win);
  }
  std::printf("PLAN CROSS %.4f %.4f %.4f %.4f\n", px - crossUx * crossHalf, py - crossUy * crossHalf,
              px + crossUx * crossHalf, py + crossUy * crossHalf);
  std::printf("PLAN ALONG %.4f %.4f %.4f %.4f\n", px - alongUx * 0.5 * windowM, py - alongUy * 0.5 * windowM,
              px + alongUx * 0.5 * windowM, py + alongUy * 0.5 * windowM);
  if (haveQ1)
  {
    std::printf("PLAN Q1 %.4f %.4f\n", q1[0], q1[1]);
  }
  if (haveQ2)
  {
    std::printf("PLAN Q2 %.4f %.4f\n", q2[0], q2[1]);
  }
  std::printf("PLAN P %.4f %.4f\n", px, py);
  emitSection(before, after.has_value() ? &*after : nullptr, truth, px, py, crossUx, crossUy, crossHalf, args.n,
              "CROSS");
  emitSection(before, after.has_value() ? &*after : nullptr, truth, px, py, alongUx, alongUy, 0.5 * windowM, args.n,
              "ALONG");

  std::fprintf(stderr, "STRIP scene=%s holdout=%.6f l1=%.6f l2=%.6f have_strip=%d reach_m=%.6f window_m=%.6f\n",
               args.scene.c_str(), bench.holdoutLevel, bench.l1, bench.l2, bench.haveStrip ? 1 : 0, bench.bracketReachM,
               windowM);
  const struct
  {
    const char *tag;
    const StripDevStats &s;
  } pops[] = {{"recon_bracketed", bench.reconBracketed},
              {"recon_unbracketed", bench.reconUnbounded},
              {"ref_bracketed", bench.refBracketed},
              {"ref_unbracketed", bench.refUnbounded}};
  for (const auto &pop : pops)
  {
    std::fprintf(stderr, "POP %s n=%d mean_m=%.6f p95_m=%.6f max_m=%.6f worst_x=%.4f worst_y=%.4f\n", pop.tag, pop.s.n,
                 pop.s.mean, pop.s.p95, pop.s.max, pop.s.worstX, pop.s.worstY);
  }
  std::fprintf(stderr, "POINT x=%.4f y=%.4f bracketed=%d q1_x=%.4f q1_y=%.4f q2_x=%.4f q2_y=%.4f\n", px, py,
               bench.worstBracketed ? 1 : 0, haveQ1 ? q1[0] : 0.0, haveQ1 ? q1[1] : 0.0, haveQ2 ? q2[0] : 0.0,
               haveQ2 ? q2[1] : 0.0);
  if (args.stripRefine)
  {
    if (bench.stripStats.has_value())
    {
      const StripRefineStats &ss = *bench.stripStats;
      std::fprintf(stderr, "STRIPREFINE inserted=%d rejected=%d passes=%d bracket_violations=%d flat=%d->%d\n",
                   ss.inserted, ss.rejected, ss.passes, ss.bracketViolations, ss.flatBefore, ss.flatAfter);
    }
    // Isobath-eye numbers for the reconstructed holdout on both surfaces (confetti check, #146).
    const double isoScale = before.quant.scaleX();
    const IsoStats sb = isoStats(toSegments(contourLevel(before.tin, bench.holdoutLevel)), isoScale);
    const IsoStats sa = isoStats(bench.reconstruction, isoScale);
    std::fprintf(stderr, "ISO variant=before components=%zu tiny=%d length_m=%.3f mean_turn_deg=%.4f\n", sb.components,
                 sb.tiny, sb.lengthM, sb.meanTurnDeg);
    std::fprintf(stderr, "ISO variant=after components=%zu tiny=%d length_m=%.3f mean_turn_deg=%.4f\n", sa.components,
                 sa.tiny, sa.lengthM, sa.meanTurnDeg);
    // Free-edge dihedral of the P1 surface (#147 bench: relaxation must stay smooth).
    const SurfaceDiag sdB = surfaceDiagnostics(before, buildWallField(before.dcel, before.tin), 5.0, 0.05);
    std::fprintf(stderr, "WRINKLE variant=before naive_dihedral_mean_deg=%.4f\n", sdB.naiveFreeDihedralMeanDeg);
    if (after.has_value())
    {
      const SurfaceDiag sdA = surfaceDiagnostics(*after, buildWallField(after->dcel, after->tin), 5.0, 0.05);
      std::fprintf(stderr, "WRINKLE variant=after naive_dihedral_mean_deg=%.4f\n", sdA.naiveFreeDihedralMeanDeg);
    }
    if (bench.relaxStats.has_value())
    {
      const StripRelaxStats &rs = *bench.relaxStats;
      std::fprintf(stderr, "RELAX relaxed=%d pinned=%d no_bracket=%d violations=%d iterations=%d max_shift_m=%.4f\n",
                   rs.relaxed, rs.pinned, rs.noBracket, rs.bracketViolations, rs.iterations, rs.maxPriorShift);
    }
  }
  return 0;
}
