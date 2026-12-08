// Stage-4 closure headline exporter (#172). Builds the naive P1 reference and the registry-selected
// product surface on one source chart, then exports plot rows for the four-panel figure:
// source chart | naive isobaths | product isobaths + confidence | truth isobaths, plus one vertical
// cross-section. Real-pair truth is the overlapping fine ENC cell used as the validation proxy;
// trench_80 truth is the held-out EMODnet-derived grid. All geometry/measurement happens here in C++;
// tools/plot_headline_stage4.py only draws these rows.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_extract.h"
#include "contour_tin.h"
#include "dcel.h"
#include "densify.h"
#include "geomorph/confidence.h"
#include "interpolate/sample.h"
#include "land_mask.h"
#include "params/param_schema.h"
#include "profile/profiler.h"
#include "quantizer.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

struct Args
{
  std::string chartPath;
  std::string truthChartPath;
  std::string truthGridPath;
  std::string outPath;
  std::string label = "case";
  std::string surfaceName = surfaceMethodInfo(surface::kDefaultSurfaceMethod).name;
  double windowM = 8000.0;
  double interval = 1.0;
  double maxDepth = 50.0;
  int schedBudget = SchedulerParams{}.budget;
  bool schedProfile = SchedulerParams{}.profileSpanning;
};

struct Affine
{
  double sx = 1.0;
  double tx = 0.0;
  double sy = 1.0;
  double ty = 0.0;
};

struct Georef
{
  double lon0 = 0.0;
  double lat0 = 0.0;
  double mx = 0.0;
  double my = 0.0;
};

struct Window
{
  double x0 = 0.0;
  double y0 = 0.0;
  double x1 = 0.0;
  double y1 = 0.0;
  double sx1 = 0.0;
  double sy1 = 0.0;
  double sx2 = 0.0;
  double sy2 = 0.0;
};

struct TruthBundle
{
  bool grid = false;
  std::optional<TruthField> field;
  SparseChart chart;
  TinField tin;
  Dcel dcel;
  std::vector<bool> landMask;
  Affine affine;
};

struct Counts
{
  int source = 0;
  int naive = 0;
  int product = 0;
  int truth = 0;
  int soundings = 0;
  int lowConfidence = 0;
  double confidenceSum = 0.0;
  double confidenceMin = 1.0;
};

bool parseArgs(int argc, char **argv, Args &a)
{
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    auto take = [&i, argc, argv](std::string &out) -> bool
    {
      if (i + 1 >= argc)
      {
        return false;
      }
      out = argv[++i];
      return true;
    };
    if (arg == "--chart")
    {
      if (!take(a.chartPath))
        return false;
    }
    else if (arg == "--truth-chart")
    {
      if (!take(a.truthChartPath))
        return false;
    }
    else if (arg == "--truth-grid")
    {
      if (!take(a.truthGridPath))
        return false;
    }
    else if (arg == "--out")
    {
      if (!take(a.outPath))
        return false;
    }
    else if (arg == "--label")
    {
      if (!take(a.label))
        return false;
    }
    else if (arg == "--surface")
    {
      if (!take(a.surfaceName))
        return false;
    }
    else if (arg == "--window-m" && i + 1 < argc)
    {
      a.windowM = std::atof(argv[++i]);
    }
    else if (arg == "--interval" && i + 1 < argc)
    {
      a.interval = std::atof(argv[++i]);
    }
    else if (arg == "--max-depth" && i + 1 < argc)
    {
      a.maxDepth = std::atof(argv[++i]);
    }
    else if (arg == "--sched-budget" && i + 1 < argc)
    {
      a.schedBudget = std::atoi(argv[++i]);
    }
    else if (arg == "--sched-profile")
    {
      a.schedProfile = true;
    }
    else if (arg == "--no-sched-profile")
    {
      a.schedProfile = false;
    }
    else
    {
      return false;
    }
  }
  return !a.chartPath.empty() && !a.outPath.empty() && (a.truthChartPath.empty() != a.truthGridPath.empty()) &&
         a.interval > 0.0 && a.maxDepth > 0.0 && a.schedBudget > 0;
}

void usage(const char *argv0)
{
  std::fprintf(stderr,
               "usage: %s --chart CHART (--truth-chart FINE.chart | --truth-grid TRUTH.grid) --out ROWS "
               "[--label NAME] [--surface canonical] [--window-m M] [--interval M] [--max-depth M] [--sched-budget N] "
               "[--sched-profile|--no-sched-profile]\n",
               argv0);
}

bool readGeoref(const std::string &path, Georef &g)
{
  std::ifstream in(path);
  std::string line;
  if (!std::getline(in, line))
  {
    return false;
  }
  const std::size_t pos = line.find("GEOREF");
  return pos != std::string::npos &&
         std::sscanf(line.c_str() + pos, "GEOREF lon0=%lf lat0=%lf mx=%lf my=%lf", &g.lon0, &g.lat0, &g.mx, &g.my) == 4;
}

Affine truthToCoarse(const Georef &c, const Georef &t)
{
  return Affine{c.mx / t.mx, (t.lon0 - c.lon0) * 1e-7 * c.mx, c.my / t.my, (t.lat0 - c.lat0) * 1e-7 * c.my};
}

std::array<double, 2> chartPointWorld(const Quantizer &q, double gx, double gy)
{
  return {q.originX() + gx / q.scaleX(), q.originY() + gy / q.scaleY()};
}

std::array<double, 2> truthPointCoarse(const SparseChart &truth, const Affine &a, double gx, double gy)
{
  const double wx = truth.originX + gx / truth.scaleX;
  const double wy = truth.originY + gy / truth.scaleY;
  return {a.sx * wx + a.tx, a.sy * wy + a.ty};
}

TinField buildChartTin(const SparseChart &chart)
{
  CdtInput input = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(input.nodes, input.constraints);
  const Dcel before = buildDcel(ct);
  resolveWallNodeDepth(before, input);
  return buildTinField(std::move(ct), input.depth);
}

TruthBundle loadTruth(const Args &args, const SparseChart &coarse)
{
  TruthBundle out;
  if (!args.truthGridPath.empty())
  {
    out.grid = true;
    out.field = TruthField::readText(args.truthGridPath);
    return out;
  }
  Georef gc;
  Georef gt;
  if (!readGeoref(args.chartPath, gc) || !readGeoref(args.truthChartPath, gt))
  {
    throw std::runtime_error("truth-chart mode requires GEOREF headers on both charts");
  }
  out.affine = truthToCoarse(gc, gt);
  out.chart = readChart(args.truthChartPath);
  out.tin = buildChartTin(out.chart);
  out.dcel = buildDcel(out.tin.ct);
  out.landMask = landFaceMask(out.tin, out.chart);
  (void)coarse;
  return out;
}

void grow(double v, double &lo, double &hi)
{
  lo = std::min(lo, v);
  hi = std::max(hi, v);
}

std::array<double, 4> truthBounds(const TruthBundle &truth)
{
  double x0 = std::numeric_limits<double>::max();
  double y0 = x0;
  double x1 = std::numeric_limits<double>::lowest();
  double y1 = x1;
  if (truth.grid)
  {
    x0 = truth.field->worldX(0);
    y0 = truth.field->worldY(0);
    x1 = truth.field->worldX(truth.field->nx() - 1);
    y1 = truth.field->worldY(truth.field->ny() - 1);
    return {x0, y0, x1, y1};
  }
  for (const Contour &c : truth.chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      for (const Point &p : {s.a, s.b})
      {
        const std::array<double, 2> w = truthPointCoarse(truth.chart, truth.affine, p.x, p.y);
        grow(w[0], x0, x1);
        grow(w[1], y0, y1);
      }
    }
  }
  for (const Sounding &s : truth.chart.soundings)
  {
    const std::array<double, 2> w = truthPointCoarse(truth.chart, truth.affine, s.pos.x, s.pos.y);
    grow(w[0], x0, x1);
    grow(w[1], y0, y1);
  }
  return {x0, y0, x1, y1};
}

double medianOf(std::vector<double> values)
{
  std::sort(values.begin(), values.end());
  return values.empty() ? 0.0 : values[values.size() / 2];
}

std::array<double, 2> truthCenter(const TruthBundle &truth, const std::array<double, 4> &b)
{
  std::vector<double> xs;
  std::vector<double> ys;
  if (!truth.grid)
  {
    for (const Sounding &s : truth.chart.soundings)
    {
      if (s.role != SoundingRole::Cartographic)
      {
        continue;
      }
      const std::array<double, 2> w = truthPointCoarse(truth.chart, truth.affine, s.pos.x, s.pos.y);
      xs.push_back(w[0]);
      ys.push_back(w[1]);
    }
  }
  if (xs.empty())
  {
    return {0.5 * (b[0] + b[2]), 0.5 * (b[1] + b[3])};
  }
  return {medianOf(xs), medianOf(ys)};
}

void placeAxis(double center, double lo, double hi, double side, double &a, double &b)
{
  if (side <= 0.0 || hi - lo <= side)
  {
    a = lo;
    b = hi;
    return;
  }
  a = std::clamp(center - 0.5 * side, lo, hi - side);
  b = a + side;
}

Window chooseWindow(const TruthBundle &truth, double requestedSide)
{
  const std::array<double, 4> b = truthBounds(truth);
  const std::array<double, 2> c = truthCenter(truth, b);
  Window w;
  placeAxis(c[0], b[0], b[2], requestedSide, w.x0, w.x1);
  placeAxis(c[1], b[1], b[3], requestedSide, w.y0, w.y1);
  const double padX = 0.015 * (w.x1 - w.x0);
  const double padY = 0.015 * (w.y1 - w.y0);
  w.x0 -= padX;
  w.x1 += padX;
  w.y0 -= padY;
  w.y1 += padY;
  w.sx1 = w.x0 + 0.10 * (w.x1 - w.x0);
  w.sy1 = w.y0 + 0.10 * (w.y1 - w.y0);
  w.sx2 = w.x0 + 0.90 * (w.x1 - w.x0);
  w.sy2 = w.y0 + 0.90 * (w.y1 - w.y0);
  return w;
}

bool inWindow(const Window &w, double x, double y) { return x >= w.x0 && x <= w.x1 && y >= w.y0 && y <= w.y1; }

void emitSeg(std::ostream &out, const char *tag, double level, double ax, double ay, double bx, double by)
{
  out << "PLAN " << tag << ' ' << level << ' ' << ax << ' ' << ay << ' ' << bx << ' ' << by << '\n';
}

void emitChartSeg(std::ostream &out, const Quantizer &q, const Window &w, const char *tag, double level,
                  const Segment &s, int &count)
{
  const std::array<double, 2> a = chartPointWorld(q, s.a.x, s.a.y);
  const std::array<double, 2> b = chartPointWorld(q, s.b.x, s.b.y);
  if (!inWindow(w, 0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1])))
  {
    return;
  }
  emitSeg(out, tag, level, a[0], a[1], b[0], b[1]);
  ++count;
}

void emitSource(std::ostream &out, const SparseChart &chart, const Window &w, Counts &counts)
{
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      emitChartSeg(out, q, w, "SRC", c.level, s, counts.source);
    }
  }
  for (const DeparePolygon &d : chart.depare)
  {
    for (const Segment &s : d.boundary)
    {
      int ignored = 0;
      emitChartSeg(out, q, w, "DEPARE", d.zmin, s, ignored);
    }
  }
  for (const LandArea &land : chart.land)
  {
    for (const Segment &s : land.boundary)
    {
      int ignored = 0;
      emitChartSeg(out, q, w, "LAND", 0.0, s, ignored);
    }
  }
  for (const Wall &wall : chart.walls)
  {
    for (std::size_t i = 1; i < wall.line.size(); ++i)
    {
      int ignored = 0;
      emitChartSeg(out, q, w, "WALL", 0.0, Segment{wall.line[i - 1], wall.line[i]}, ignored);
    }
  }
  for (const Sounding &s : chart.soundings)
  {
    const std::array<double, 2> p = chartPointWorld(q, s.pos.x, s.pos.y);
    if (inWindow(w, p[0], p[1]))
    {
      out << "PLAN SND " << p[0] << ' ' << p[1] << ' ' << s.depth << ' ' << static_cast<int>(s.role) << '\n';
      ++counts.soundings;
    }
  }
}

void emitIsobaths(std::ostream &out, const SparseChart &chart, const SurfaceBuild &surface, const Window &w,
                  const char *tag, Counts &counts)
{
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  for (const IsoLevel &level : surface.isobaths)
  {
    for (const IsoSeg &s : level.segs)
    {
      const std::array<double, 2> a = chartPointWorld(q, s.ax, s.ay);
      const std::array<double, 2> b = chartPointWorld(q, s.bx, s.by);
      if (!inWindow(w, 0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1])))
      {
        continue;
      }
      if (tag[0] == 'P')
      {
        out << "PLAN " << tag << ' ' << level.level << ' ' << a[0] << ' ' << a[1] << ' ' << b[0] << ' ' << b[1] << ' '
            << s.meanConfidence << ' ' << s.minConfidence << '\n';
        ++counts.product;
        counts.confidenceSum += s.meanConfidence;
        counts.confidenceMin = std::min(counts.confidenceMin, s.minConfidence);
        counts.lowConfidence += s.meanConfidence < 0.55 ? 1 : 0;
      }
      else
      {
        emitSeg(out, tag, level.level, a[0], a[1], b[0], b[1]);
        ++counts.naive;
      }
    }
  }
}

std::vector<double> unionLevels(const SurfaceBuild &naive, const SurfaceBuild &product)
{
  std::vector<double> out;
  for (const SurfaceBuild *surface : {&naive, &product})
  {
    for (const IsoLevel &level : surface->isobaths)
    {
      if (!level.segs.empty())
      {
        out.push_back(level.level);
      }
    }
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end(), [](double a, double b) { return std::abs(a - b) < 1e-9; }), out.end());
  return out;
}

void emitTruthChartContours(std::ostream &out, const TruthBundle &truth, const Window &w, int &count)
{
  for (const Contour &c : truth.chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      const std::array<double, 2> a = truthPointCoarse(truth.chart, truth.affine, s.a.x, s.a.y);
      const std::array<double, 2> b = truthPointCoarse(truth.chart, truth.affine, s.b.x, s.b.y);
      if (inWindow(w, 0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1])))
      {
        emitSeg(out, "TRUTHCHART", c.level, a[0], a[1], b[0], b[1]);
      }
    }
  }
  (void)count;
}

std::array<double, 2> truthIsoWorld(const TruthBundle &truth, double gx, double gy)
{
  if (truth.grid)
  {
    const Quantizer q(1.0, 1.0, 0.0, 0.0);
    (void)q;
    return {gx, gy};
  }
  return truthPointCoarse(truth.chart, truth.affine, gx, gy);
}

void emitTruthIsobaths(std::ostream &out, const SparseChart &coarse, const TruthBundle &truth,
                       const std::vector<double> &levels, const Window &w, Counts &counts)
{
  const Quantizer coarseQ(coarse.scaleX, coarse.scaleY, coarse.originX, coarse.originY);
  for (const double level : levels)
  {
    if (truth.grid)
    {
      for (const Segment &s : extractLevel(*truth.field, level, coarseQ))
      {
        const std::array<double, 2> a = chartPointWorld(coarseQ, s.a.x, s.a.y);
        const std::array<double, 2> b = chartPointWorld(coarseQ, s.b.x, s.b.y);
        if (inWindow(w, 0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1])))
        {
          emitSeg(out, "TRUTH", level, a[0], a[1], b[0], b[1]);
          ++counts.truth;
        }
      }
      continue;
    }
    const IsoLevel iso = contourLevel(truth.tin, level, truth.landMask);
    for (const IsoSeg &s : iso.segs)
    {
      const std::array<double, 2> a = truthIsoWorld(truth, s.ax, s.ay);
      const std::array<double, 2> b = truthIsoWorld(truth, s.bx, s.by);
      if (inWindow(w, 0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1])))
      {
        emitSeg(out, "TRUTH", level, a[0], a[1], b[0], b[1]);
        ++counts.truth;
      }
    }
  }
  if (!truth.grid)
  {
    int ignored = 0;
    emitTruthChartContours(out, truth, w, ignored);
  }
}

double bilinearTruth(const TruthField &field, double x, double y)
{
  const double fx = (x - field.worldX(0)) / field.dx();
  const double fy = (y - field.worldY(0)) / field.dy();
  if (fx < 0.0 || fy < 0.0 || fx > field.nx() - 1 || fy > field.ny() - 1)
  {
    return std::numeric_limits<double>::quiet_NaN();
  }
  const int i = std::min(field.nx() - 2, static_cast<int>(std::floor(fx)));
  const int j = std::min(field.ny() - 2, static_cast<int>(std::floor(fy)));
  const double tx = fx - i;
  const double ty = fy - j;
  const double z00 = field.at(i, j);
  const double z10 = field.at(i + 1, j);
  const double z01 = field.at(i, j + 1);
  const double z11 = field.at(i + 1, j + 1);
  return (1 - ty) * ((1 - tx) * z00 + tx * z10) + ty * ((1 - tx) * z01 + tx * z11);
}

std::optional<double> sampleTruth(const TruthBundle &truth, double wx, double wy)
{
  if (truth.grid)
  {
    const double z = bilinearTruth(*truth.field, wx, wy);
    return std::isfinite(z) ? std::optional<double>(z) : std::nullopt;
  }
  const double tx = (wx - truth.affine.tx) / truth.affine.sx;
  const double ty = (wy - truth.affine.ty) / truth.affine.sy;
  const Point q{static_cast<std::int64_t>(std::llround((tx - truth.chart.originX) * truth.chart.scaleX)),
                static_cast<std::int64_t>(std::llround((ty - truth.chart.originY) * truth.chart.scaleY))};
  const int face = locateFace(truth.dcel, q, 0);
  if (face < 0 || (face < static_cast<int>(truth.landMask.size()) && truth.landMask[static_cast<std::size_t>(face)]))
  {
    return std::nullopt;
  }
  return baryDepth(truth.tin, face, q);
}

std::optional<double> sampleSurface(const TinField &tin, const Dcel &dcel, const std::vector<bool> &landMask,
                                    const Quantizer &q, double wx, double wy, int &faceOut)
{
  const Point p = q.toGrid(wx, wy);
  const int face = locateFace(dcel, p, 0);
  faceOut = face;
  if (face < 0 || (face < static_cast<int>(landMask.size()) && landMask[static_cast<std::size_t>(face)]))
  {
    return std::nullopt;
  }
  return baryDepth(tin, face, p);
}

void writeNanOrValue(std::ostream &out, const std::optional<double> &v)
{
  if (v.has_value())
  {
    out << *v;
  }
  else
  {
    out << "nan";
  }
}

void emitProfiles(std::ostream &out, const SparseChart &chart, const SurfaceBuild &naive, const SurfaceBuild &product,
                  const TruthBundle &truth, const ConfidenceField &confidence, const Window &w, int &validRows)
{
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const Dcel naiveDcel = buildDcel(naive.tin.ct);
  const Dcel productDcel = buildDcel(product.tin.ct);
  constexpr int kSamples = 240;
  const double len = std::hypot(w.sx2 - w.sx1, w.sy2 - w.sy1);
  validRows = 0;
  for (int i = 0; i <= kSamples; ++i)
  {
    const double t = static_cast<double>(i) / kSamples;
    const double wx = w.sx1 + t * (w.sx2 - w.sx1);
    const double wy = w.sy1 + t * (w.sy2 - w.sy1);
    int faceN = -1;
    int faceP = -1;
    const std::optional<double> zn = sampleSurface(naive.tin, naiveDcel, naive.landMask, q, wx, wy, faceN);
    const std::optional<double> zp = sampleSurface(product.tin, productDcel, product.landMask, q, wx, wy, faceP);
    const std::optional<double> zt = sampleTruth(truth, wx, wy);
    double conf = std::numeric_limits<double>::quiet_NaN();
    if (zp.has_value() && faceP >= 0)
    {
      const Point p = q.toGrid(wx, wy);
      conf = confidence.atGrid(product.tin, faceP, {static_cast<double>(p.x), static_cast<double>(p.y)}, *zp);
    }
    out << "PROFILE " << t * len << ' ' << wx << ' ' << wy << ' ';
    writeNanOrValue(out, zn);
    out << ' ';
    writeNanOrValue(out, zp);
    out << ' ';
    writeNanOrValue(out, zt);
    out << ' ' << conf << '\n';
    validRows += zn.has_value() || zp.has_value() || zt.has_value() ? 1 : 0;
  }
}

void writeHeader(std::ostream &out, const Args &args, const Window &w, const OutputProvenance &provenance)
{
  out << "META case=" << args.label << " surface=" << args.surfaceName << " interval=" << args.interval
      << " max_depth=" << args.maxDepth << " x0=" << w.x0 << " y0=" << w.y0 << " x1=" << w.x1 << " y1=" << w.y1
      << " sx1=" << w.sx1 << " sy1=" << w.sy1 << " sx2=" << w.sx2 << " sy2=" << w.sy2
      << " params_hash=" << provenance.paramsHash << " git_describe=" << provenance.gitDescribe << '\n';
}

void writeStats(std::ostream &out, const Counts &c, const SurfaceBuild &naive, const SurfaceBuild &product,
                int profileRows)
{
  out << "STATS source_segments " << c.source << '\n';
  out << "STATS source_soundings " << c.soundings << '\n';
  out << "STATS naive_segments " << c.naive << '\n';
  out << "STATS product_segments " << c.product << '\n';
  out << "STATS truth_segments " << c.truth << '\n';
  out << "STATS profile_rows " << profileRows << '\n';
  out << "STATS naive_nodes " << naive.tin.ct.mesh.vertices.size() << '\n';
  out << "STATS product_nodes " << product.tin.ct.mesh.vertices.size() << '\n';
  out << "STATS product_detail " << product.detail << '\n';
  out << "STATS confidence_mean " << (c.product > 0 ? c.confidenceSum / c.product : 1.0) << '\n';
  out << "STATS confidence_min " << (c.product > 0 ? c.confidenceMin : 1.0) << '\n';
  out << "STATS confidence_low_fraction " << (c.product > 0 ? static_cast<double>(c.lowConfidence) / c.product : 0.0)
      << '\n';
}

double nowSeconds() { return static_cast<double>(std::clock()) / CLOCKS_PER_SEC; }

void phase(const char *name, double since)
{
  std::fprintf(stderr, "headline_stage4 phase %-18s cpu=%.1fs\n", name, nowSeconds() - since);
}

int run(const Args &args)
{
  double clock0 = nowSeconds();
  const SparseChart chart = readChart(args.chartPath);
  const TruthBundle truth = [&args, &chart]()
  {
    LL_PROFILE_SCOPE("headline.load_truth");
    return loadTruth(args, chart);
  }();
  const Window window = chooseWindow(truth, args.windowM);
  phase("load+window", clock0);
  const bool topologyControl = args.surfaceName == "canonicaltopo";
  const SurfaceMethodInfo *info = topologyControl ? nullptr : findSurfaceMethod(args.surfaceName);
  if (!topologyControl && info == nullptr)
  {
    throw std::runtime_error("unknown --surface " + args.surfaceName);
  }
  SurfaceParams params;
  params.densify.interval = args.interval;
  params.densify.maxDepth = args.maxDepth;
  params.scheduler.budget = args.schedBudget;
  params.scheduler.profileSpanning = args.schedProfile;
  double mark = nowSeconds();
  const SurfaceBuild naive = [&chart, &params]()
  {
    LL_PROFILE_SCOPE("headline.naive_surface");
    return buildSurface(chart, surface::SurfaceMethod::Naive, params);
  }();
  phase("naive-surface", mark);
  mark = nowSeconds();
  const SurfaceBuild product = [&chart, &params, info, topologyControl]()
  {
    LL_PROFILE_SCOPE("headline.product_surface");
    return topologyControl ? buildCanonicalTopologyControlSurface(chart, params)
                           : buildSurface(chart, info->method, params);
  }();
  phase("product-surface", mark);
  mark = nowSeconds();
  const ConfidenceField confidence = [&chart, &product]()
  {
    LL_PROFILE_SCOPE("headline.confidence_field_build");
    return ConfidenceField(chart, product.input, product.originalNodeCount);
  }();
  phase("confidence-field", mark);
  OutputProvenance provenance;
  if (topologyControl)
  {
    provenance.method = "canonicaltopo-topology-control";
    provenance.paramsHash = params::canonicalSurfaceParamsHash(surface::SurfaceMethod::Canonical, params);
    provenance.gitDescribe = std::string(params::gitDescribe());
  }
  else
  {
    provenance = params::makeOutputProvenance(info->method, params);
  }

  std::ofstream out(args.outPath);
  if (!out)
  {
    throw std::runtime_error("cannot open output " + args.outPath);
  }
  out << std::setprecision(8);
  writeHeader(out, args, window, provenance);
  Counts counts;
  mark = nowSeconds();
  {
    LL_PROFILE_SCOPE("headline.emit_isobath_rows");
    emitSource(out, chart, window, counts);
    emitIsobaths(out, chart, naive, window, "NAIVE", counts);
    emitIsobaths(out, chart, product, window, "PRODUCT", counts);
    emitTruthIsobaths(out, chart, truth, unionLevels(naive, product), window, counts);
  }
  phase("emit-isobath-rows", mark);
  mark = nowSeconds();
  int profileRows = 0;
  {
    LL_PROFILE_SCOPE("headline.emit_profile_rows");
    emitProfiles(out, chart, naive, product, truth, confidence, window, profileRows);
  }
  phase("emit-profile-rows", mark);
  writeStats(out, counts, naive, product, profileRows);
  std::fprintf(stderr, "headline_stage4 case=%s source=%d naive=%d product=%d truth=%d profile_rows=%d\n",
               args.label.c_str(), counts.source, counts.naive, counts.product, counts.truth, profileRows);
  LL_PROFILE_REPORT();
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
  try
  {
    return run(args);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "headline_stage4: %s\n", e.what());
    return 1;
  }
}
