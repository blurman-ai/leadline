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
#include <cstring>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "contour_types.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/contour_graph.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "stage4.h"
#include "tin_face.h"
#include "truth_field.h"
#include "validate/georef.h"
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
  int oracleBudget = 0;                  // --oracle-budget N: bench-only hidden-rung ceiling probe
  double oracleDepthOffsetFrac = 0.0001; // --oracle-depth-offset-frac F
  StripRefineParams strip;               // overrides, all defaulted (see --strip-* flags)
  StripRelaxParams relax;                // --relax-alpha (near-sounding tether) / --relax-iters overrides
  int viewpoints = 0;                    // --viewpoints K: print K text cards instead of the plot rows
  std::string truthChartPath;            // --truth-chart: independent Band-5 chart as the card's truth column
};

void usage(const char *prog)
{
  std::fprintf(stderr,
               "usage: %s curvy [--holdout L] [--at WX WY] [--insert WX WY Z | --oracle-at WX WY]\n"
               "          [--window M] [--step M] [--n N] [--strip-refine] [--strip-c1]\n"
               "          [--strip-span M] [--strip-spacing M] [--strip-passes N]\n"
               "          [--strip-guard]\n"
               "          [--strip-ears-shallow] [--depare-clamp]\n"
               "          [--strip-relax] [--relax-alpha A] [--relax-range M] [--relax-iters N]\n"
               "          [--viewpoints K] [--truth-chart PATH]\n"
               "       %s --chart PATH [same options]   (real chart: --oracle-at invalid)\n"
               " --viewpoints K: K text diagnostic cards (worst holdout, sounding conflict, confetti\n"
               " loop, cross-barrier jump, best win) instead of the plotting rows.\n",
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
    else if (arg == "--oracle-budget" && i + 1 < argc)
    {
      a.oracleBudget = std::atoi(argv[++i]);
    }
    else if (arg == "--oracle-depth-offset-frac" && i + 1 < argc)
    {
      a.oracleDepthOffsetFrac = std::atof(argv[++i]);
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
    else if (arg == "--strip-budget" && i + 1 < argc)
    {
      a.strip.insertBudget = std::atoi(argv[++i]);
    }
    else if (arg == "--strip-guard")
    {
      a.strip.soundingGuard = true;
    }
    else if (arg == "--strip-sndfree")
    {
      a.strip.soundingFree = true;
    }
    else if (arg == "--depare-clamp")
    {
      a.strip.depareClamp = true;
      a.relax.depareClamp = true;
    }
    else if (arg == "--strip-ears-shallow")
    {
      a.strip.flatEarsShallowOnly = true;
    }
    else if (arg == "--strip-spanning")
    {
      a.strip.spanning = true;
      a.strip.flatEarsOnly = false; // spanning mode replaces the ears-only default
    }
    else if (arg == "--strip-slope" && i + 1 < argc)
    {
      a.strip.minStripSlope = std::atof(argv[++i]);
    }
    else if (arg == "--strip-lin")
    {
      a.strip.forceLin = true;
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
    else if (arg == "--viewpoints" && i + 1 < argc)
    {
      a.viewpoints = std::atoi(argv[++i]);
    }
    else if (arg == "--truth-chart" && i + 1 < argc)
    {
      a.truthChartPath = argv[++i];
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
  return i < ll.levels.size() && ll.nearestOnRung(static_cast<int>(i), p, q);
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

void emitOracleSoundings(const StripBenchResult &bench, const Quantizer &quant, const Window &w)
{
  for (const Sounding &s : bench.oracleSoundings)
  {
    const double x = quant.toWorldX(s.pos.x);
    const double y = quant.toWorldY(s.pos.y);
    if (inWindow(w, x, y))
    {
      std::printf("PLAN ORACLE %.4f %.4f %.4f\n", x, y, s.depth);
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

// --- text viewpoints (#150 optics) ---------------------------------------------------------

// One candidate viewpoint site with the failure evidence used to rank it.
struct VpSite
{
  double x = 0.0;
  double y = 0.0;
  double score = 0.0;
  const char *kind = "";
};

// Connected components of the reconstructed isobath (endpoint-jointed segments): the confetti
// detector. Small CLOSED components far from the reference rung are fake bullseyes.
struct LoopComp
{
  double cx = 0.0;
  double cy = 0.0;
  double lengthM = 0.0;
  bool closed = false;
};

[[nodiscard]] double worldSegLen(const Segment &s, const Quantizer &quant)
{
  const double dx = quant.toWorldX(s.b.x) - quant.toWorldX(s.a.x);
  const double dy = quant.toWorldY(s.b.y) - quant.toWorldY(s.a.y);
  return std::hypot(dx, dy);
}

[[nodiscard]] std::vector<LoopComp> loopComponents(const std::vector<Segment> &segs, const Quantizer &quant)
{
  std::map<std::pair<std::int64_t, std::int64_t>, int> endpoint;
  std::vector<LoopComp> comps;
  std::vector<std::vector<std::size_t>> compSegs;
  const auto keyOf = [](const Point &p) { return std::make_pair(p.x, p.y); };
  for (std::size_t i = 0; i < segs.size(); ++i)
  {
    const std::pair<std::int64_t, std::int64_t> ka = keyOf(segs[i].a);
    const std::pair<std::int64_t, std::int64_t> kb = keyOf(segs[i].b);
    const auto ia = endpoint.find(ka);
    const auto ib = endpoint.find(kb);
    if (ia != endpoint.end() && ib != endpoint.end() && ia->second != ib->second)
    { // merge b's component into a's
      for (const std::size_t si : compSegs[static_cast<std::size_t>(ib->second)])
      {
        compSegs[static_cast<std::size_t>(ia->second)].push_back(si);
      }
      compSegs[static_cast<std::size_t>(ib->second)].clear();
      compSegs[static_cast<std::size_t>(ia->second)].push_back(i);
      endpoint[kb] = ia->second;
      continue;
    }
    int cid = ia != endpoint.end() ? ia->second : (ib != endpoint.end() ? ib->second : -1);
    if (cid < 0)
    {
      cid = static_cast<int>(compSegs.size());
      compSegs.emplace_back();
    }
    compSegs[static_cast<std::size_t>(cid)].push_back(i);
    endpoint[ka] = cid;
    endpoint[kb] = cid;
  }
  for (const auto &cs : compSegs)
  {
    LoopComp out;
    if (cs.empty())
    {
      continue;
    }
    double sx = 0.0;
    double sy = 0.0;
    std::int64_t degreeOdd = 0;
    std::map<std::pair<std::int64_t, std::int64_t>, int> deg;
    for (const std::size_t si : cs)
    {
      const Segment &sg = segs[si];
      sx += 0.5 * (quant.toWorldX(sg.a.x) + quant.toWorldX(sg.b.x));
      sy += 0.5 * (quant.toWorldY(sg.a.y) + quant.toWorldY(sg.b.y));
      out.lengthM += worldSegLen(sg, quant);
      ++deg[keyOf(sg.a)];
      ++deg[keyOf(sg.b)];
    }
    for (const auto &d : deg)
    {
      degreeOdd += d.second % 2;
    }
    out.cx = sx / static_cast<double>(cs.size());
    out.cy = sy / static_cast<double>(cs.size());
    out.closed = degreeOdd == 0;
    comps.push_back(out);
  }
  std::sort(comps.begin(), comps.end(), [](const LoopComp &a, const LoopComp &b) { return a.lengthM < b.lengthM; });
  return comps;
}

// Everything a card needs, built once for all sites.
struct VpCtx
{
  const StripBenchResult *benchN = nullptr;
  const StripBenchResult *benchV = nullptr;
  const SparseChart *chart = nullptr;
  const LevelLines *ll = nullptr;
  double l1 = 0.0;
  double l2 = 0.0;
  bool haveStrip = false;
  const TruthField *truth = nullptr;     // curvy scene ground truth
  const Stage4Mesh *truthMesh = nullptr; // --truth-chart surface (P1)
  GeorefAffine truthAff;                 // coarse world -> truth world
  bool haveTruthMesh = false;
  SegmentIndex barrier; // LAND + WALL boundaries (grid coords)
  double stepM = 10.0;
};

[[nodiscard]] std::vector<std::array<double, 2>> sampleSegsWorld(const std::vector<Segment> &segs,
                                                                 const Quantizer &quant, double stepM)
{
  std::vector<std::array<double, 2>> out;
  for (const Segment &s : segs)
  {
    const double ax = quant.toWorldX(s.a.x);
    const double ay = quant.toWorldY(s.a.y);
    const double bx = quant.toWorldX(s.b.x);
    const double by = quant.toWorldY(s.b.y);
    const double len = std::hypot(bx - ax, by - ay);
    const int n = std::max(1, static_cast<int>(std::ceil(len / stepM)));
    for (int k = 0; k <= n; ++k)
    {
      const double t = static_cast<double>(k) / n;
      out.push_back({ax + t * (bx - ax), ay + t * (by - ay)});
    }
  }
  return out;
}

[[nodiscard]] std::optional<double> surfaceZ(const Stage4Mesh &mesh, double wx, double wy)
{
  int hint = 0;
  return sampleDepth(mesh.tin, mesh.dcel, mesh.quant.toGrid(wx, wy), hint);
}

[[nodiscard]] std::optional<double> truthZ(const VpCtx &ctx, double wx, double wy)
{
  if (ctx.truth != nullptr)
  {
    return truthBilinear(*ctx.truth, wx, wy);
  }
  if (ctx.haveTruthMesh)
  {
    return surfaceZ(*ctx.truthMesh, ctx.truthAff.sx * wx + ctx.truthAff.tx, ctx.truthAff.sy * wy + ctx.truthAff.ty);
  }
  return std::nullopt;
}

struct NearSnd
{
  double depth = 0.0;
  double distM = 0.0;
  bool ok = false;
};

[[nodiscard]] NearSnd nearestSounding(const SparseChart &chart, const Quantizer &quant, double wx, double wy)
{
  NearSnd out;
  double best = std::numeric_limits<double>::infinity();
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const double sx = quant.toWorldX(s.pos.x);
    const double sy = quant.toWorldY(s.pos.y);
    const double d = std::hypot(sx - wx, sy - wy);
    if (d < best)
    {
      best = d;
      out.depth = s.depth;
      out.distM = d;
      out.ok = true;
    }
  }
  return out;
}

// --- card emission --------------------------------------------------------------------------

// Failure-mode tag from local evidence, in priority order: land/wall between the site and a
// bracketing rung (jump), a charted sounding contradicting the strip prior (bullseye), a flat
// bend-ear pocket (ear), else plain strip bias.
[[nodiscard]] const char *failureTag(const VpCtx &ctx, double wx, double wy, double width, double stripZ,
                                     const std::array<double, 2> &q1g, const std::array<double, 2> &q2g)
{
  const Quantizer &quant = ctx.benchV->mesh->quant;
  const Point pg = quant.toGrid(wx, wy);
  const std::array<double, 2> pgd{static_cast<double>(pg.x), static_cast<double>(pg.y)};
  if (ctx.barrier.crossesAny(pgd, q1g) || ctx.barrier.crossesAny(pgd, q2g))
  {
    return "cross-barrier-jump";
  }
  const NearSnd ns = nearestSounding(*ctx.chart, quant, wx, wy);
  if (ns.ok && ns.distM < 0.5 * width && std::abs(ns.depth - stripZ) > 0.25 * (ctx.l2 - ctx.l1))
  {
    return "sounding-conflict";
  }
  if (const int f = locateFace(ctx.benchV->mesh->dcel, pg, 0); f >= 0)
  {
    const std::array<double, 3> d = faceDepths(ctx.benchV->mesh->tin, f);
    if (d[0] == d[1] && d[1] == d[2])
    {
      return "flat-ear";
    }
  }
  return "strip-bias";
}

// One 1D profile row of the card.
void emitCardRow(const VpCtx &ctx, const Stage4Mesh &naiveMesh, double wx, double wy, double tNorm, double distM)
{
  const std::optional<double> zn = surfaceZ(naiveMesh, wx, wy);
  const std::optional<double> zv = surfaceZ(*ctx.benchV->mesh, wx, wy);
  const std::optional<double> zt = truthZ(ctx, wx, wy);
  const NearSnd ns = nearestSounding(*ctx.chart, ctx.benchV->mesh->quant, wx, wy);
  auto cell = [](const std::optional<double> &v)
  {
    if (v.has_value())
    {
      std::printf("%9.2f ", *v);
    }
    else
    {
      std::printf("%9s ", "-"); // outside the hull — honest blank, not a fake 0 m
    }
  };
  std::printf("  %6.3f %8.1f ", tNorm, distM);
  cell(zn);
  cell(zv);
  cell(zt);
  if (ns.ok)
  {
    std::printf("%5.1f@%.0fm\n", ns.depth, ns.distM);
  }
  else
  {
    std::printf("    none\n");
  }
}

void emitCard(const VpCtx &ctx, const Stage4Mesh &naiveMesh, const VpSite &site, int idx, int total)
{
  const Quantizer &quant = ctx.benchV->mesh->quant;
  const Point pg = quant.toGrid(site.x, site.y);
  const std::array<double, 2> pd{static_cast<double>(pg.x), static_cast<double>(pg.y)};
  std::array<double, 2> q1g{};
  std::array<double, 2> q2g{};
  const bool have1 = ctx.haveStrip && ctx.ll->nearestOnRung(static_cast<int>(ctx.ll->levels.size()) - 2, pd, q1g);
  int i1 = -1;
  int i2 = -1;
  for (std::size_t i = 0; i + 1 < ctx.ll->levels.size(); ++i)
  {
    if (ctx.ll->levels[i] == ctx.l1 && ctx.ll->levels[i + 1] == ctx.l2)
    {
      i1 = static_cast<int>(i);
      i2 = static_cast<int>(i) + 1;
    }
  }
  const bool have12 = i1 >= 0 && ctx.ll->nearestOnRung(i1, pd, q1g) && ctx.ll->nearestOnRung(i2, pd, q2g);
  double width = 0.0;
  double d1 = 0.0;
  double d2 = 0.0;
  double ux = 1.0;
  double uy = 0.0;
  if (have12 || have1)
  {
    const double q1x = quant.toWorldX(std::llround(q1g[0]));
    const double q1y = quant.toWorldY(std::llround(q1g[1]));
    const double q2x = have12 ? quant.toWorldX(std::llround(q2g[0])) : q1x;
    const double q2y = have12 ? quant.toWorldY(std::llround(q2g[1])) : q1y;
    width = std::hypot(q2x - q1x, q2y - q1y);
    d1 = std::hypot(q1x - site.x, q1y - site.y);
    d2 = have12 ? std::hypot(q2x - site.x, q2y - site.y) : 0.0;
    if (width > 1e-9)
    {
      ux = (q2x - q1x) / width;
      uy = (q2y - q1y) / width;
    }
  }
  const std::optional<double> zv = surfaceZ(*ctx.benchV->mesh, site.x, site.y);
  const NearSnd nsSite = nearestSounding(*ctx.chart, quant, site.x, site.y);
  const char *tag = failureTag(ctx, site.x, site.y, std::max(width, 1.0), zv.value_or(0.0), q1g, q2g);
  if (std::strcmp(site.kind, "confetti-loop") == 0)
  {
    std::printf("VP %d/%d kind=%s tag=%s loop_len=%.1fm\n", idx, total, site.kind, tag,
                1.0 / std::max(site.score, 1e-12));
  }
  else
  {
    std::printf("VP %d/%d kind=%s tag=%s score=%.1f\n", idx, total, site.kind, tag, site.score);
  }
  std::printf("  site=(%.1f, %.1f) strip=[%.0f, %.0f] width=%.0fm d1=%.0fm d2=%.0fm\n", site.x, site.y, ctx.l1, ctx.l2,
              width, d1, d2);
  if (nsSite.ok)
  {
    std::printf("  near_snd depth=%.1f@%.0fm conflict=%.2f (|z-stripZ|/(l2-l1))\n", nsSite.depth, nsSite.distM,
                std::abs(nsSite.depth - zv.value_or(0.0)) / std::max(1e-9, ctx.l2 - ctx.l1));
  }
  else
  {
    std::printf("  near_snd none\n");
  }
  std::printf("  barrier: q1_cross=%d q2_cross=%d\n", ctx.barrier.crossesAny(pd, q1g) ? 1 : 0,
              ctx.barrier.crossesAny(pd, q2g) ? 1 : 0);
  std::printf("  t    dist_m   naive_z   strip_z   truth_z  near_snd\n");
  const double start = -0.15 * width - d1;
  for (int k = 0; k < 11; ++k)
  {
    const double dist = start + static_cast<double>(k) * (1.3 * width) / 10.0;
    const double tNorm = width > 1e-9 ? (dist + d1) / width : 0.0;
    emitCardRow(ctx, naiveMesh, site.x + ux * dist, site.y + uy * dist, tNorm, dist);
  }
}

// Project a world point onto the held-out strip axis (q1->q2); -2 when the rungs are missing.
double stripProjection(const LevelLines &ll, double l1, double l2, const Quantizer &quant, double wx, double wy)
{
  const Point pg = quant.toGrid(wx, wy);
  const std::array<double, 2> pgd{static_cast<double>(pg.x), static_cast<double>(pg.y)};
  int i1 = -1;
  for (std::size_t i = 0; i + 1 < ll.levels.size(); ++i)
  {
    if (ll.levels[i] == l1 && ll.levels[i + 1] == l2)
    {
      i1 = static_cast<int>(i);
    }
  }
  if (i1 < 0)
  {
    return -2.0;
  }
  std::array<double, 2> qa{};
  std::array<double, 2> qb{};
  if (!ll.nearestOnRung(i1, pgd, qa) || !ll.nearestOnRung(i1 + 1, pgd, qb))
  {
    return -2.0;
  }
  const double ax = quant.toWorldX(std::llround(qa[0]));
  const double ay = quant.toWorldY(std::llround(qa[1]));
  const double bx = quant.toWorldX(std::llround(qb[0]));
  const double by = quant.toWorldY(std::llround(qb[1]));
  const double wx2 = bx - ax;
  const double wy2 = by - ay;
  const double len2 = wx2 * wx2 + wy2 * wy2;
  if (len2 <= 1e-9)
  {
    return -2.0;
  }
  return ((quant.toWorldX(pg.x) - ax) * wx2 + (quant.toWorldY(pg.y) - ay) * wy2) / len2;
}

// Charted soundings that contradict the variant surface, inside the strip's projection band.
std::vector<VpSite> stripConflictSites(const LevelLines &ll, const StripBenchResult &benchN,
                                       const StripBenchResult &benchV, double l1, double l2)
{
  const Quantizer &quant = benchV.mesh->quant;
  // Sampling AT the sounding returns its own node depth (soundings are TIN nodes) — score the
  // surface AROUND the sounding on a small 4-point ring (2 m) instead.
  const double ex = 2.0;
  const double ey = 2.0;
  std::vector<VpSite> out;
  for (const Sounding &snd : benchN.fullChart.soundings)
  {
    const double wx = quant.toWorldX(snd.pos.x);
    const double wy = quant.toWorldY(snd.pos.y);
    double worstDev = 0.0;
    bool anyInHull = false;
    for (const auto &[dx, dy] : {std::array<double, 2>{ex, 0.0}, {-ex, 0.0}, {0.0, ey}, {0.0, -ey}})
    {
      const std::optional<double> z = surfaceZ(*benchV.mesh, wx + dx, wy + dy);
      if (!z.has_value())
      {
        continue;
      }
      anyInHull = true;
      worstDev = std::max(worstDev, std::abs(*z - snd.depth));
    }
    if (!anyInHull)
    {
      continue;
    }
    const double tProj = stripProjection(ll, l1, l2, quant, wx, wy);
    if (tProj >= -0.2 && tProj <= 1.2)
    {
      out.push_back(VpSite{wx, wy, worstDev, "sounding-conflict"});
    }
  }
  return out;
}

// Build candidate sites per category, merge to K separated viewpoints, print cards.
int runViewpoints(const Args &args, const std::optional<CurvyScene> &scene, const SparseChart &chart)
{
  StripBenchOptions optsN;
  optsN.holdoutLevel = args.holdout;
  optsN.sampleStepM = args.stepM;
  StripBenchOptions optsV = optsN;
  if (args.stripRelax)
  {
    optsV.densify = StripDensify::StripRelax;
    optsV.stripParams = args.strip;
    optsV.relaxParams = args.relax;
  }
  else if (args.stripRefine)
  {
    optsV.densify = StripDensify::StripRefine;
    optsV.stripParams = args.strip;
  }
  const StripBenchResult benchN = runStripBenchmark(chart, optsN);
  const StripBenchResult benchV = runStripBenchmark(chart, optsV);
  if (!benchV.mesh.has_value() || !benchN.mesh.has_value())
  {
    std::fprintf(stderr, "strip_lab: viewpoints need >= 2 rungs\n");
    return 1;
  }
  VpCtx ctx;
  ctx.benchN = &benchN;
  ctx.benchV = &benchV;
  ctx.chart = &benchN.fullChart;
  const double l1 = benchN.l1;
  const double l2 = benchN.l2;
  ctx.l1 = l1;
  ctx.l2 = l2;
  ctx.haveStrip = benchN.haveStrip;
  ctx.stepM = args.stepM;
  const Quantizer &quant = benchV.mesh->quant;
  // Ladder WITHOUT the held-out rung (the bench's own bracket): on the full chart the holdout level
  // sits inside the ladder and the (l1, l2) adjacent pair does not exist.
  const LevelLines ll = buildLevelLines(holdOutLevel(benchN.fullChart, benchN.holdoutLevel).chart);
  ctx.ll = &ll;
  // Truth surface: curvy scene field, or an independent chart (--truth-chart, georef-aligned).
  std::optional<Stage4Mesh> truthMeshStorage;
  if (scene.has_value())
  {
    ctx.truth = &scene->truth;
  }
  else if (!args.truthChartPath.empty())
  {
    ChartGeoref gFrom;
    ChartGeoref gTo;
    if (!readChartGeoref(args.chartPath, gFrom) || !readChartGeoref(args.truthChartPath, gTo))
    {
      std::fprintf(stderr, "strip_lab: --truth-chart needs GEOREF headers in both charts\n");
      return 1;
    }
    ctx.truthAff = georefAffine(gTo, gFrom); // coarse world -> truth world
    truthMeshStorage = buildMeshFromChart(readChart(args.truthChartPath));
    ctx.truthMesh = &*truthMeshStorage;
    ctx.haveTruthMesh = true;
  }
  // Barrier index over LAND + WALL boundaries of the full chart (grid coordinates).
  std::vector<std::pair<Point, Point>> barrierSegs;
  for (const LandArea &land : benchN.fullChart.land)
  {
    for (const Segment &sg : land.boundary)
    {
      barrierSegs.emplace_back(sg.a, sg.b);
    }
  }
  for (const Wall &wall : benchN.fullChart.walls)
  {
    for (std::size_t i = 0; i + 1 < wall.line.size(); ++i)
    {
      barrierSegs.emplace_back(wall.line[i], wall.line[i + 1]);
    }
  }
  ctx.barrier.build(barrierSegs);

  // Candidates per category (world metres).
  const SegmentIndex reconVIdx = [&benchV, &quant]()
  {
    SegmentIndex i;
    std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> pairs;
    for (const Segment &sg : benchV.reconstruction)
    {
      pairs.push_back(
          {{quant.toWorldX(sg.a.x), quant.toWorldY(sg.a.y)}, {quant.toWorldX(sg.b.x), quant.toWorldY(sg.b.y)}});
    }
    i.build(pairs);
    return i;
  }();
  const SegmentIndex reconNIdx = [&benchN]()
  {
    const Quantizer &q = benchN.mesh->quant;
    SegmentIndex i;
    std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> pairs;
    for (const Segment &sg : benchN.reconstruction)
    {
      pairs.push_back({{q.toWorldX(sg.a.x), q.toWorldY(sg.a.y)}, {q.toWorldX(sg.b.x), q.toWorldY(sg.b.y)}});
    }
    i.build(pairs);
    return i;
  }();
  const SegmentIndex refIdx = [&benchN]()
  {
    const Quantizer &q = benchN.mesh->quant;
    SegmentIndex i;
    std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> pairs;
    for (const Segment &sg : benchN.referenceSegments)
    {
      pairs.push_back({{q.toWorldX(sg.a.x), q.toWorldY(sg.a.y)}, {q.toWorldX(sg.b.x), q.toWorldY(sg.b.y)}});
    }
    i.build(pairs);
    return i;
  }();
  std::vector<VpSite> worst;
  std::vector<VpSite> win;
  for (const std::array<double, 2> &p : sampleSegsWorld(benchN.referenceSegments, benchN.mesh->quant, args.stepM))
  {
    std::array<double, 2> q{};
    const double dV = reconVIdx.nearest(p, q) ? std::hypot(q[0] - p[0], q[1] - p[1]) : 100000.0;
    const double dN = reconNIdx.nearest(p, q) ? std::hypot(q[0] - p[0], q[1] - p[1]) : 100000.0;
    worst.push_back(VpSite{p[0], p[1], dV, "worst-holdout"});
    win.push_back(VpSite{p[0], p[1], dN - dV, "best-win"});
  }
  // Soundings whose depth contradicts the variant surface, restricted to the held-out strip's
  // projection band (deep-water P1 misses are a different failure — the snd metrics cover them).
  std::vector<VpSite> conflict = stripConflictSites(*ctx.ll, benchN, benchV, l1, l2);
  std::vector<VpSite> confetti;
  {
    const std::vector<LoopComp> loops = loopComponents(benchV.reconstruction, quant);
    double medianLen = 0.0;
    if (!loops.empty())
    {
      medianLen = loops[loops.size() / 2].lengthM;
    }
    for (const LoopComp &lc : loops)
    {
      if (!lc.closed || lc.lengthM > medianLen)
      {
        continue;
      }
      std::array<double, 2> q{};
      const double dRef = refIdx.nearest({lc.cx, lc.cy}, q) ? std::hypot(q[0] - lc.cx, q[1] - lc.cy) : 0.0;
      if (dRef > lc.lengthM)
      {
        confetti.push_back(VpSite{lc.cx, lc.cy, 1.0 / std::max(lc.lengthM, 1.0), "confetti-loop"});
      }
    }
  }
  // Dedup scale = half the bench bracket reach (2x median strip width): viewpoints must not
  // cluster inside one wide strait.
  const double minSep = ctx.haveStrip ? 0.5 * benchN.bracketReachM : 400.0;
  const std::size_t want = static_cast<std::size_t>(std::max(1, args.viewpoints));
  // Round-robin across kinds so K cards cover K DIFFERENT failure modes, not K copies of one.
  std::vector<std::vector<VpSite>> kinds;
  kinds.push_back(std::move(worst));
  kinds.push_back(std::move(conflict));
  kinds.push_back(std::move(confetti));
  kinds.push_back(std::move(win));
  for (std::vector<VpSite> &k : kinds)
  {
    std::sort(k.begin(), k.end(),
              [](const VpSite &a, const VpSite &b) { return a.score != b.score ? a.score > b.score : a.x < b.x; });
  }
  std::vector<VpSite> picked;
  for (std::size_t round = 0; round < want && picked.size() < want; ++round)
  {
    for (std::vector<VpSite> &k : kinds)
    {
      if (picked.size() >= want)
      {
        break;
      }
      for (std::size_t ci = 0; ci < k.size(); ++ci)
      {
        const VpSite &cand = k[ci];
        bool far = true;
        for (const VpSite &o : picked)
        {
          far = far && std::hypot(o.x - cand.x, o.y - cand.y) > minSep;
        }
        if (far)
        {
          picked.push_back(cand);
          k.erase(k.begin() + static_cast<std::ptrdiff_t>(ci));
          break;
        }
      }
    }
  }
  std::printf("VPSET chart=%s holdout=%.1f naive_recon=%.2f variant_recon=%.2f sites=%zu\n", args.chartPath.c_str(),
              benchN.holdoutLevel, benchN.reconBracketed.mean, benchV.reconBracketed.mean, picked.size());
  int idx = 1;
  for (const VpSite &site : picked)
  {
    emitCard(ctx, *benchN.mesh, site, idx++, static_cast<int>(picked.size()));
  }
  return 0;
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
  opts.oracleBudget = args.oracleBudget;
  opts.oracleDepthOffsetFrac = args.oracleDepthOffsetFrac;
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

  if (args.viewpoints > 0)
  {
    return runViewpoints(args, scene, chart);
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
  emitOracleSoundings(bench, before.quant, win);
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
      std::fprintf(stderr,
                   "STRIPREFINE inserted=%d rejected=%d passes=%d bracket_violations=%d flat=%d->%d "
                   "guard_skipped=%d snd_free=%d snd_total=%d\n",
                   ss.inserted, ss.rejected, ss.passes, ss.bracketViolations, ss.flatBefore, ss.flatAfter,
                   ss.guardSkipped, ss.sndFreeVeto, ss.sndFreeTotal);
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
