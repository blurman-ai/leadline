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
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_quantizer.h"
#include "chart_reader.h"
#include "contour_extract.h"
#include "contour_tin.h"
#include "dcel.h"
#include "densify.h"
#include "geomorph/confidence.h"
#include "interpolate/sample.h"
#include "land_mask.h"
#include "params/param_schema.h"
#include "profile/profiler.h"
#include "tin_build.h"
#include "truth_field.h"
#include "validate/iso_quality.h"
#include "validate/isobath_invariants.h"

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
  // Method knobs from the parameter schema, so a candidate surface can be measured on the same scenes
  // (the tool is the bench; nothing here changes the product default).
  SurfaceParams params;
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
      std::string nextValue;
      const std::string *next = i + 1 < argc ? (nextValue = argv[i + 1], &nextValue) : nullptr;
      const params::CliParamResult r = params::applySurfaceCliParam(a.params, arg, next);
      if (!r.matched)
      {
        return false;
      }
      if (r.consumedValue && next != nullptr)
      {
        ++i;
      }
      if (!r.ok)
      {
        std::fprintf(stderr, "headline_stage4: %s\n", r.error.c_str());
        return false;
      }
    }
  }
  return !a.chartPath.empty() && !a.outPath.empty() && (a.truthChartPath.empty() != a.truthGridPath.empty()) &&
         a.interval > 0.0 && a.maxDepth > 0.0 && a.schedBudget > 0;
}

void usage(const char *argv0)
{
  std::fprintf(stderr,
               "usage: %s --chart CHART (--truth-chart FINE.chart | --truth-grid TRUTH.grid) --out ROWS "
               "[--label NAME] [--surface NAME] [--window-m M] [--interval M] [--max-depth M] [--sched-budget N] "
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
  const Quantizer q = quantizerFromChart(chart);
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
  const Quantizer q = quantizerFromChart(chart);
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
        counts.lowConfidence += s.evidence == EvidenceClass::Assumed ? 1 : 0;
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
  const Quantizer coarseQ = quantizerFromChart(coarse);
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
  const Quantizer q = quantizerFromChart(chart);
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

// --- self-audit: the numbers the four panels cannot show on their own --------------------------
// The figure asks a reader to judge isobath shape and confidence by eye. These measurements answer the
// same questions with numbers, so the verdict on the figure does not rest on the reader knowing the
// seabed: are intermediates bracketed by the chart, does the product invent steepness the chart's own P1
// and the independent truth do not have, and does the confidence field actually track data density.
struct GridSample
{
  double x = 0.0;
  double y = 0.0;
  double zn = std::numeric_limits<double>::quiet_NaN();
  double zp = std::numeric_limits<double>::quiet_NaN();
  double zt = std::numeric_limits<double>::quiet_NaN();
  double conf = std::numeric_limits<double>::quiet_NaN();
  bool assumed = false;
};

constexpr int kAuditGrid = 61;

std::vector<GridSample> sampleGrid(const SparseChart &chart, const SurfaceBuild &naive, const SurfaceBuild &product,
                                   const TruthBundle &truth, const ConfidenceField &confidence, const Window &w)
{
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const Dcel naiveDcel = buildDcel(naive.tin.ct);
  const Dcel productDcel = buildDcel(product.tin.ct);
  std::vector<GridSample> samples;
  samples.reserve(kAuditGrid * kAuditGrid);
  for (int j = 0; j < kAuditGrid; ++j)
  {
    const double wy = w.y0 + (w.y1 - w.y0) * j / (kAuditGrid - 1);
    for (int i = 0; i < kAuditGrid; ++i)
    {
      GridSample s;
      s.x = w.x0 + (w.x1 - w.x0) * i / (kAuditGrid - 1);
      s.y = wy;
      int face = -1;
      const std::optional<double> zn = sampleSurface(naive.tin, naiveDcel, naive.landMask, q, s.x, s.y, face);
      const std::optional<double> zp = sampleSurface(product.tin, productDcel, product.landMask, q, s.x, s.y, face);
      const std::optional<double> zt = sampleTruth(truth, s.x, s.y);
      if (zn.has_value())
      {
        s.zn = *zn;
      }
      if (zp.has_value())
      {
        s.zp = *zp;
      }
      if (zt.has_value())
      {
        s.zt = *zt;
      }
      if (zp.has_value() && face >= 0)
      {
        const Point p = q.toGrid(s.x, s.y);
        const PlaceConfidence c =
            confidence.at(product.tin, face, {static_cast<double>(p.x), static_cast<double>(p.y)}, *zp);
        s.conf = c.value;
        s.assumed = c.evidence == EvidenceClass::Assumed;
      }
      samples.push_back(s);
    }
  }
  return samples;
}

// Central-difference slope magnitude on the audit grid; NaN where a neighbour is missing.
std::vector<double> gridSlope(const std::vector<GridSample> &samples, double GridSample::*field, double step)
{
  std::vector<double> g(samples.size(), std::numeric_limits<double>::quiet_NaN());
  for (int j = 1; j < kAuditGrid - 1; ++j)
  {
    for (int i = 1; i < kAuditGrid - 1; ++i)
    {
      const std::size_t c = static_cast<std::size_t>(j * kAuditGrid + i);
      const double zl = samples[c - 1].*field;
      const double zr = samples[c + 1].*field;
      const double zd = samples[c - static_cast<std::size_t>(kAuditGrid)].*field;
      const double zu = samples[c + static_cast<std::size_t>(kAuditGrid)].*field;
      if (!std::isfinite(zl) || !std::isfinite(zr) || !std::isfinite(zd) || !std::isfinite(zu))
      {
        continue;
      }
      const double gx = (zr - zl) / (2.0 * step);
      const double gy = (zu - zd) / (2.0 * step);
      g[c] = std::hypot(gx, gy);
    }
  }
  return g;
}

struct RatioOffender
{
  double x = 0.0;
  double y = 0.0;
  double ratio = 0.0;
  double num = 0.0;
  double den = 0.0;
};

struct RatioStats
{
  long n = 0;
  long overTwo = 0;
  long overThree = 0;
  double p50 = 0.0;
  double p95 = 0.0;
  double max = 0.0;
  std::vector<RatioOffender> worst; // up to kTopOffenders, largest ratio first
};

constexpr std::size_t kTopOffenders = 5;

// Ratio numerator/denominator over grid cells where both slopes exist and the denominator is real: a
// denominator below kMinSlope is flat seabed where a ratio is meaningless, not a win.
RatioStats ratioStats(const std::vector<double> &num, const std::vector<double> &den,
                      const std::vector<GridSample> &samples)
{
  constexpr double kMinSlope = 0.002; // 2 mm of depth per metre
  RatioStats st;
  std::vector<double> ratios;
  for (std::size_t c = 0; c < num.size(); ++c)
  {
    if (!std::isfinite(num[c]) || !std::isfinite(den[c]) || den[c] < kMinSlope)
    {
      continue;
    }
    const double r = num[c] / den[c];
    ratios.push_back(r);
    st.overTwo += r > 2.0 ? 1 : 0;
    st.overThree += r > 3.0 ? 1 : 0;
    st.max = std::max(st.max, r);
    st.worst.push_back({samples[c].x, samples[c].y, r, num[c], den[c]});
    std::sort(st.worst.begin(), st.worst.end(),
              [](const RatioOffender &a, const RatioOffender &b) { return a.ratio > b.ratio; });
    if (st.worst.size() > kTopOffenders)
    {
      st.worst.resize(kTopOffenders);
    }
  }
  st.n = static_cast<long>(ratios.size());
  if (ratios.empty())
  {
    return st;
  }
  auto at = [&ratios](double q) { return ratios[static_cast<std::size_t>(q * (ratios.size() - 1))]; };
  const std::size_t mid = ratios.size() / 2;
  std::nth_element(ratios.begin(), ratios.begin() + static_cast<long>(mid), ratios.end());
  st.p50 = ratios[mid];
  std::nth_element(ratios.begin(), ratios.begin() + static_cast<long>(ratios.size() * 95 / 100), ratios.end());
  st.p95 = at(0.95);
  return st;
}

void printRatioStats(std::ostream &out, const char *tag, const RatioStats &st)
{
  out << "STATS slope_" << tag << "_cells " << st.n << '\n';
  out << "STATS slope_" << tag << "_over2 " << st.overTwo << '\n';
  out << "STATS slope_" << tag << "_over3 " << st.overThree << '\n';
  out << "STATS slope_" << tag << "_p50 " << st.p50 << '\n';
  out << "STATS slope_" << tag << "_p95 " << st.p95 << '\n';
  out << "STATS slope_" << tag << "_max " << st.max << '\n';
  for (const RatioOffender &o : st.worst)
  {
    out << "STATS slope_" << tag << "_worst " << o.x << ' ' << o.y << ' ' << o.num << ' ' << o.den << ' ' << o.ratio
        << '\n';
  }
}

// Error of one synthetic surface against the independent truth over the shared grid.
void printDiffStats(std::ostream &out, const char *tag, const std::vector<GridSample> &samples,
                    double GridSample::*field)
{
  double sum2 = 0.0;
  double maxAbs = 0.0;
  long n = 0;
  double worstX = 0.0;
  double worstY = 0.0;
  for (const GridSample &s : samples)
  {
    const double z = s.*field;
    if (!std::isfinite(z) || !std::isfinite(s.zt))
    {
      continue;
    }
    const double d = z - s.zt;
    sum2 += d * d;
    if (std::abs(d) > maxAbs)
    {
      maxAbs = std::abs(d);
      worstX = s.x;
      worstY = s.y;
    }
    ++n;
  }
  out << "STATS diff_" << tag << "_cells " << n << '\n';
  out << "STATS diff_" << tag << "_rmse " << (n > 0 ? std::sqrt(sum2 / n) : 0.0) << '\n';
  out << "STATS diff_" << tag << "_max " << maxAbs << ' ' << worstX << ' ' << worstY << '\n';
}

// Is the error admitted? Split the product-vs-truth error by whether that node is of the assumed
// class, the one the figure hatches (#257): admitted error is what BRIEF 0.5 promises, silent
// error is what it forbids.
void printAdmittedError(std::ostream &out, const std::vector<GridSample> &samples)
{
  double low2 = 0.0;
  double high2 = 0.0;
  long lowN = 0;
  long highN = 0;
  for (const GridSample &s : samples)
  {
    if (!std::isfinite(s.zp) || !std::isfinite(s.zt) || !std::isfinite(s.conf))
    {
      continue;
    }
    const double d2 = (s.zp - s.zt) * (s.zp - s.zt);
    if (s.assumed)
    {
      low2 += d2;
      ++lowN;
    }
    else
    {
      high2 += d2;
      ++highN;
    }
  }
  out << "STATS err_low_conf_cells " << lowN << '\n';
  out << "STATS err_low_conf_rmse " << (lowN > 0 ? std::sqrt(low2 / lowN) : 0.0) << '\n';
  out << "STATS err_high_conf_cells " << highN << '\n';
  out << "STATS err_high_conf_rmse " << (highN > 0 ? std::sqrt(high2 / highN) : 0.0) << '\n';
  const double total = low2 + high2;
  out << "STATS err_low_conf_share " << (total > 0.0 ? low2 / total : 0.0) << '\n';
  out << "STATS err_high_conf_share " << (total > 0.0 ? high2 / total : 0.0) << '\n';
  // Confidence at the single worst product-vs-truth cell: the shortest read on whether the field
  // admits the largest error, not just the aggregate split.
  double worstErr = -1.0;
  double worstConf = 1.0;
  double worstX = 0.0;
  double worstY = 0.0;
  for (const GridSample &s : samples)
  {
    if (!std::isfinite(s.zp) || !std::isfinite(s.zt) || !std::isfinite(s.conf))
    {
      continue;
    }
    const double absErr = std::abs(s.zp - s.zt);
    if (absErr > worstErr)
    {
      worstErr = absErr;
      worstConf = s.conf;
      worstX = s.x;
      worstY = s.y;
    }
  }
  out << "STATS err_worst_conf " << worstConf << ' ' << worstErr << ' ' << worstX << ' ' << worstY << '\n';
}

// Cells where the product is more than 3x steeper than BOTH independent references (the chart's own P1
// and the hold-out truth): steepness the chart does not have and the seabed does not have.
long inventedSteepness(const std::vector<double> &gP, const std::vector<double> &gN, const std::vector<double> &gT)
{
  constexpr double kMinSlope = 0.002;
  long n = 0;
  for (std::size_t c = 0; c < gP.size(); ++c)
  {
    if (!std::isfinite(gP[c]) || !std::isfinite(gN[c]) || !std::isfinite(gT[c]))
    {
      continue;
    }
    if (gN[c] < kMinSlope || gT[c] < kMinSlope)
    {
      continue;
    }
    n += (gP[c] > 3.0 * gN[c] && gP[c] > 3.0 * gT[c]) ? 1 : 0;
  }
  return n;
}

// Strict interior crossing of two world-space segments; shared endpoints and collinear contact do not
// count. Measurement of already-emitted geometry, not a build predicate.
bool strictlyCross(const std::array<double, 2> &a, const std::array<double, 2> &b, const std::array<double, 2> &c,
                   const std::array<double, 2> &d)
{
  auto side = [](const std::array<double, 2> &p, const std::array<double, 2> &q, const std::array<double, 2> &r)
  { return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0]); };
  const double s1 = side(a, b, c);
  const double s2 = side(a, b, d);
  const double s3 = side(c, d, a);
  const double s4 = side(c, d, b);
  return ((s1 > 0.0) != (s2 > 0.0)) && ((s3 > 0.0) != (s4 > 0.0));
}

std::vector<std::array<std::array<double, 2>, 2>> sourceSegments(const SparseChart &chart, const Quantizer &q,
                                                                 const Window &w)
{
  std::vector<std::array<std::array<double, 2>, 2>> out;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      const std::array<double, 2> a = chartPointWorld(q, s.a.x, s.a.y);
      const std::array<double, 2> b = chartPointWorld(q, s.b.x, s.b.y);
      if (inWindow(w, 0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1])))
      {
        out.push_back({{a, b}});
      }
    }
  }
  return out;
}

std::vector<std::array<std::array<double, 2>, 2>> productSegments(const std::vector<IsoLevel> &isobaths,
                                                                  const Quantizer &q, const Window &w)
{
  std::vector<std::array<std::array<double, 2>, 2>> out;
  for (const IsoLevel &lv : isobaths)
  {
    for (const IsoSeg &s : lv.segs)
    {
      const std::array<double, 2> a = chartPointWorld(q, s.ax, s.ay);
      const std::array<double, 2> b = chartPointWorld(q, s.bx, s.by);
      if (inWindow(w, 0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1])))
      {
        out.push_back({{a, b}});
      }
    }
  }
  return out;
}

using NodeDepthMap = std::map<std::pair<std::int64_t, std::int64_t>, double>;

NodeDepthMap inputNodeDepths(const CdtInput &input)
{
  NodeDepthMap out;
  for (std::size_t i = 0; i < input.nodes.size(); ++i)
  {
    out.emplace(std::make_pair(input.nodes[i].x, input.nodes[i].y), input.depth[i]);
  }
  return out;
}

bool contourSegmentMixedDepth(const Segment &s, double level, const NodeDepthMap &depths)
{
  const auto a = depths.find({s.a.x, s.a.y});
  const auto b = depths.find({s.b.x, s.b.y});
  if (a == depths.end() || b == depths.end())
  {
    return false;
  }
  return a->second != level || b->second != level;
}

// Crossings split by whether the two lines are at the same charted level: an isobath that touches its
// own charted contour at a shared vertex is a marching-squares coincidence, not a contradiction.
// Crossings on a mixed-depth constraint (a shared chart vertex carries a shallower feature's depth) are
// counted separately as allowed: the constraint exists, but a continuous TIN cannot hold both levels at
// one vertex, so intermediate isobaths meet that charted edge at the junction.
struct CrossingCounts
{
  long differentLevel = 0;
  long sameLevel = 0;
  long allowedMixedDepthConstraint = 0;
  std::vector<std::string> examples;
};

struct CrossingContext
{
  const Quantizer &quant;
  const SparseChart &chart;
  const Window &window;
  const NodeDepthMap &nodeDepths;
};

void classifyCrossing(const CrossingContext &ctx, const Contour &c, const Segment &cs, const IsoLevel &lv,
                      CrossingCounts &counts)
{
  const std::array<double, 2> ca = chartPointWorld(ctx.quant, cs.a.x, cs.a.y);
  const std::array<double, 2> cb = chartPointWorld(ctx.quant, cs.b.x, cs.b.y);
  const bool mixed = contourSegmentMixedDepth(cs, c.level, ctx.nodeDepths);
  const bool same = std::abs(lv.level - c.level) < 1e-9;
  for (const IsoSeg &ps : lv.segs)
  {
    const std::array<double, 2> pa = chartPointWorld(ctx.quant, ps.ax, ps.ay);
    const std::array<double, 2> pb = chartPointWorld(ctx.quant, ps.bx, ps.by);
    if (!inWindow(ctx.window, 0.5 * (pa[0] + pb[0]), 0.5 * (pa[1] + pb[1])) || !strictlyCross(pa, pb, ca, cb))
    {
      continue;
    }
    if (mixed)
    {
      ++counts.allowedMixedDepthConstraint;
      continue;
    }
    if (counts.examples.size() < 5)
    {
      counts.examples.push_back(std::to_string(lv.level) + "/" + std::to_string(c.level) + "@" +
                                std::to_string(0.5 * (pa[0] + pb[0])) + "," + std::to_string(0.5 * (pa[1] + pb[1])));
    }
    (same ? counts.sameLevel : counts.differentLevel) += 1;
  }
}

CrossingCounts countCrossingsByLevel(const std::vector<IsoLevel> &isobaths, const CrossingContext &ctx)
{
  CrossingCounts counts;
  for (const Contour &c : ctx.chart.contours)
  {
    for (const Segment &cs : c.segments)
    {
      const std::array<double, 2> ca = chartPointWorld(ctx.quant, cs.a.x, cs.a.y);
      const std::array<double, 2> cb = chartPointWorld(ctx.quant, cs.b.x, cs.b.y);
      if (!inWindow(ctx.window, 0.5 * (ca[0] + cb[0]), 0.5 * (ca[1] + cb[1])))
      {
        continue;
      }
      for (const IsoLevel &lv : isobaths)
      {
        classifyCrossing(ctx, c, cs, lv, counts);
      }
    }
  }
  return counts;
}

long countCrossings(const std::vector<std::array<std::array<double, 2>, 2>> &subject,
                    const std::vector<std::array<std::array<double, 2>, 2>> &barrier)
{
  long n = 0;
  for (const auto &s : subject)
  {
    for (const auto &b : barrier)
    {
      if (strictlyCross(s[0], s[1], b[0], b[1]))
      {
        ++n;
        break;
      }
    }
  }
  return n;
}

// Does the hatching land where the chart is thin? Group the audit grid cells by whether any charted
// sounding falls in the cell and compare the mean confidence of the two groups.
void emitConfidenceDensity(std::ostream &out, const SparseChart &chart, const std::vector<GridSample> &samples,
                           const Window &w)
{
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  std::vector<int> soundingsPerCell(samples.size(), 0);
  for (const Sounding &s : chart.soundings)
  {
    const std::array<double, 2> p = chartPointWorld(q, static_cast<double>(s.pos.x), static_cast<double>(s.pos.y));
    if (!inWindow(w, p[0], p[1]))
    {
      continue;
    }
    const int i = std::min(kAuditGrid - 1, static_cast<int>((p[0] - w.x0) / (w.x1 - w.x0) * (kAuditGrid - 1) + 0.5));
    const int j = std::min(kAuditGrid - 1, static_cast<int>((p[1] - w.y0) / (w.y1 - w.y0) * (kAuditGrid - 1) + 0.5));
    ++soundingsPerCell[static_cast<std::size_t>(j * kAuditGrid + i)];
  }
  double sumEmpty = 0.0;
  double sumMeasured = 0.0;
  long nEmpty = 0;
  long nMeasured = 0;
  for (std::size_t c = 0; c < samples.size(); ++c)
  {
    if (!std::isfinite(samples[c].conf))
    {
      continue;
    }
    if (soundingsPerCell[c] > 0)
    {
      sumMeasured += samples[c].conf;
      ++nMeasured;
    }
    else
    {
      sumEmpty += samples[c].conf;
      ++nEmpty;
    }
  }
  out << "STATS conf_cells_measured " << nMeasured << '\n';
  out << "STATS conf_mean_measured " << (nMeasured > 0 ? sumMeasured / nMeasured : 0.0) << '\n';
  out << "STATS conf_cells_empty " << nEmpty << '\n';
  out << "STATS conf_mean_empty " << (nEmpty > 0 ? sumEmpty / nEmpty : 0.0) << '\n';
}

// Smoothness by the project's own measurer (#198/#199): turning angle per 10 m sample, spikes above
// 50 deg, and the unexcused share when the #199 source-break field is supplied — "smooth everywhere
// except near a break of a source isobath" measured on the same window for both surfaces.
struct SmoothStats
{
  std::size_t segments = 0;
  std::size_t chains = 0;
  int spikes50 = 0;
  int unexcusedSpikes50 = 0;
  double maxTurn10 = 0.0;
  double maxUnexcusedTurn10 = 0.0;
  double wiggleKm = 0.0;
};

SmoothStats measureSmoothness(const std::vector<IsoLevel> &isobaths, const IsoBreakField &field, const Quantizer &q,
                              const Window &w)
{
  SmoothStats st;
  for (const IsoLevel &lv : isobaths)
  {
    std::vector<WorldSegment2> segs;
    for (const IsoSeg &s : lv.segs)
    {
      const std::array<double, 2> a = chartPointWorld(q, s.ax, s.ay);
      const std::array<double, 2> b = chartPointWorld(q, s.bx, s.by);
      if (inWindow(w, 0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1])))
      {
        segs.push_back(WorldSegment2{a[0], a[1], b[0], b[1]});
      }
    }
    if (segs.size() < 2)
    {
      continue;
    }
    const IsoStrip strip = field.bracketStrip(lv.level);
    const IsoQualityMetrics m = strip.valid() ? analyzeIsoQuality(segs, field, strip) : analyzeIsoQuality(segs);
    st.segments += m.segmentCount;
    st.chains += m.chainCount;
    st.spikes50 += m.spikes50;
    st.unexcusedSpikes50 += m.unexcusedSpikes50;
    st.maxTurn10 = std::max(st.maxTurn10, m.maxTurn10);
    st.maxUnexcusedTurn10 = std::max(st.maxUnexcusedTurn10, m.maxUnexcusedTurn10);
    st.wiggleKm += m.wiggleKm;
  }
  return st;
}

void printSmoothness(std::ostream &out, const char *tag, const SmoothStats &st)
{
  out << "STATS smooth_" << tag << "_segments " << st.segments << '\n';
  out << "STATS smooth_" << tag << "_chains " << st.chains << '\n';
  out << "STATS smooth_" << tag << "_maxTurn10 " << st.maxTurn10 << '\n';
  out << "STATS smooth_" << tag << "_spikes50 " << st.spikes50 << '\n';
  out << "STATS smooth_" << tag << "_unexcused50 " << st.unexcusedSpikes50 << '\n';
  out << "STATS smooth_" << tag << "_maxUnexcusedTurn10 " << st.maxUnexcusedTurn10 << '\n';
  out << "STATS smooth_" << tag << "_wiggleKm " << st.wiggleKm << '\n';
}

void emitAudit(std::ostream &out, const SparseChart &chart, const SurfaceBuild &naive, const SurfaceBuild &product,
               const TruthBundle &truth, const ConfidenceField &confidence, const Window &w)
{
  const IsobathInvariantStats invN = checkIsobathInvariants(naive.tin, chart, naive.isobaths, naive.landMask);
  const IsobathInvariantStats invP = checkIsobathInvariants(product.tin, chart, product.isobaths, product.landMask);
  out << "STATS invariants_naive_dangling " << invN.danglingInteriorEnds << '\n';
  out << "STATS invariants_naive_on_land " << invN.isobathOnLand << '\n';
  out << "STATS invariants_product_dangling " << invP.danglingInteriorEnds << '\n';
  out << "STATS invariants_product_on_land " << invP.isobathOnLand << '\n';

  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const auto src = sourceSegments(chart, q, w);
  const auto prod = productSegments(product.isobaths, q, w);
  std::vector<std::array<std::array<double, 2>, 2>> walls;
  for (const Wall &wall : chart.walls)
  {
    for (std::size_t i = 1; i < wall.line.size(); ++i)
    {
      const std::array<double, 2> a =
          chartPointWorld(q, static_cast<double>(wall.line[i - 1].x), static_cast<double>(wall.line[i - 1].y));
      const std::array<double, 2> b =
          chartPointWorld(q, static_cast<double>(wall.line[i].x), static_cast<double>(wall.line[i].y));
      walls.push_back({{a, b}});
    }
  }
  IsoBreakField breakField;
  breakField.build(isoLevelSegmentsFromChart(chart, q));
  printSmoothness(out, "naive", measureSmoothness(naive.isobaths, breakField, q, w));
  printSmoothness(out, "product", measureSmoothness(product.isobaths, breakField, q, w));
  const NodeDepthMap nodeDepths = inputNodeDepths(naive.input);
  const CrossingContext crossingCtx{q, chart, w, nodeDepths};
  const CrossingCounts cross = countCrossingsByLevel(product.isobaths, crossingCtx);
  out << "STATS product_source_crossings " << countCrossings(prod, src) << '\n';
  out << "STATS product_source_crossings_diff_level " << cross.differentLevel << '\n';
  out << "STATS product_source_crossings_same_level " << cross.sameLevel << '\n';
  out << "STATS product_source_crossings_allowed_mixed_depth_constraint " << cross.allowedMixedDepthConstraint << '\n';
  for (const std::string &e : cross.examples)
  {
    out << "STATS product_source_crossings_example " << e << '\n';
  }
  const CrossingCounts naiveCross = countCrossingsByLevel(naive.isobaths, crossingCtx);
  out << "STATS naive_source_crossings_diff_level " << naiveCross.differentLevel << '\n';
  out << "STATS naive_source_crossings_same_level " << naiveCross.sameLevel << '\n';
  out << "STATS naive_source_crossings_allowed_mixed_depth_constraint " << naiveCross.allowedMixedDepthConstraint
      << '\n';
  out << "STATS product_wall_crossings " << countCrossings(prod, walls) << '\n';

  const std::vector<GridSample> samples = sampleGrid(chart, naive, product, truth, confidence, w);
  const double step = (w.x1 - w.x0) / (kAuditGrid - 1);
  const std::vector<double> gN = gridSlope(samples, &GridSample::zn, step);
  const std::vector<double> gP = gridSlope(samples, &GridSample::zp, step);
  const std::vector<double> gT = gridSlope(samples, &GridSample::zt, step);
  out << "STATS audit_grid " << kAuditGrid << ' ' << step << '\n';
  printRatioStats(out, "product_over_naive", ratioStats(gP, gN, samples));
  printRatioStats(out, "product_over_truth", ratioStats(gP, gT, samples));
  out << "STATS slope_invented_over3 " << inventedSteepness(gP, gN, gT) << '\n';
  printDiffStats(out, "naive_truth", samples, &GridSample::zn);
  printDiffStats(out, "product_truth", samples, &GridSample::zp);
  emitConfidenceDensity(out, chart, samples, w);
  printAdmittedError(out, samples);

  for (const GridSample &s : samples)
  {
    out << "GRID " << s.x << ' ' << s.y << ' ';
    writeNanOrValue(out, s.zn);
    out << ' ';
    writeNanOrValue(out, s.zp);
    out << ' ';
    writeNanOrValue(out, s.zt);
    out << ' ';
    writeNanOrValue(out, s.conf);
    out << '\n';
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
  SurfaceParams params = args.params;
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
    return ConfidenceField(chart);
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
  mark = nowSeconds();
  {
    LL_PROFILE_SCOPE("headline.emit_audit");
    emitAudit(out, chart, naive, product, truth, confidence, window);
  }
  phase("emit-audit", mark);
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
