// Isobath vertex density (063-adjacent): median edge length of contour by depth levels.
// Compare synthetic from demo (marching squares on analytic bottom → vertex in EVERY cell,
// contours unnaturally dense) with real ENC charts (isobaths generalized for map scale).
// No argument — builds chart from analytic bottom (like demo); with argument — readChart real one.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "chart_ops.h"
#include "chart_reader.h"
#include "contour_types.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_sampling.h"

using namespace leadline;

namespace
{

double median(std::vector<double> &v)
{
  if (v.empty())
  {
    return 0.0;
  }
  std::sort(v.begin(), v.end());
  const std::size_t m = v.size() / 2;
  return v.size() % 2 ? v[m] : 0.5 * (v[m - 1] + v[m]);
}

double quantile(const std::vector<double> &sorted, double q)
{
  if (sorted.empty())
  {
    return 0.0;
  }
  return sorted[static_cast<std::size_t>(q * static_cast<double>(sorted.size() - 1))];
}

// Lengths of non-zero contour segments in meters (grid/scale).
std::vector<double> segLenMeters(const Contour &c, double scale)
{
  std::vector<double> len;
  for (const Segment &s : c.segments)
  {
    const double dx = static_cast<double>(s.b.x - s.a.x);
    const double dy = static_cast<double>(s.b.y - s.a.y);
    const double d = std::hypot(dx, dy) / scale;
    if (d > 0.0)
    {
      len.push_back(d);
    }
  }
  return len;
}

// Deflection angle (deg) at vertex v with neighbours u,w: 0 = straight, →180 = spike (sharp corner).
double deflectionDeg(const Point &u, const Point &v, const Point &w)
{
  const double ax = static_cast<double>(v.x - u.x);
  const double ay = static_cast<double>(v.y - u.y);
  const double bx = static_cast<double>(w.x - v.x);
  const double by = static_cast<double>(w.y - v.y);
  const double cross = ax * by - ay * bx;
  const double dot = ax * bx + ay * by;
  return std::abs(std::atan2(cross, dot)) * 180.0 / 3.14159265358979323846;
}

// Sharpest turns per level: walk connected runs (segments stored consecutively share endpoints within a
// chain) and report the worst deflection with its world location. Sharp corners (high deflection) do not
// occur on cartographer-generalized isobaths — this is the 086 "острый угол" diagnostic.
void reportAngles(const SparseChart &chart, const char *label)
{
  std::printf("=== %s — sharpest turns ===\n", label);
  std::printf("  level(m)   worstDefl(deg)   at(grid x,y)        nVerts>%.0fdeg\n", 60.0);
  for (const Contour &c : chart.contours)
  {
    double worst = 0.0;
    Point pu{0, 0}, pv{0, 0}, pw{0, 0};
    int sharp = 0;
    for (std::size_t i = 1; i < c.segments.size(); ++i)
    {
      if (c.segments[i - 1].b != c.segments[i].a) // run boundary (chain end)
      {
        continue;
      }
      const double d = deflectionDeg(c.segments[i - 1].a, c.segments[i].a, c.segments[i].b);
      if (d > 60.0)
      {
        ++sharp;
      }
      if (d > worst)
      {
        worst = d;
        pu = c.segments[i - 1].a;
        pv = c.segments[i].a;
        pw = c.segments[i].b;
      }
    }
    std::printf("  %7.2f   %12.1f   u(%lld,%lld) v(%lld,%lld) w(%lld,%lld)   nSharp=%d\n", c.level, worst,
                static_cast<long long>(pu.x), static_cast<long long>(pu.y), static_cast<long long>(pv.x),
                static_cast<long long>(pv.y), static_cast<long long>(pw.x), static_cast<long long>(pw.y), sharp);
  }
}

// Junctions in RAW (unstitched) marching-squares output: vertices touched by >2 segments. A degree-4
// vertex is a saddle cell where two contour branches cross — stitch() must pick the straightest
// continuation there, else it jumps branches and forges a sharp corner (086 root-cause check).
void reportJunctions(const SparseChart &chart, const char *label)
{
  std::printf("=== %s — raw junctions (degree>2) ===\n", label);
  for (const Contour &c : chart.contours)
  {
    std::map<std::pair<std::int64_t, std::int64_t>, int> deg;
    for (const Segment &s : c.segments)
    {
      deg[{s.a.x, s.a.y}] += 1;
      deg[{s.b.x, s.b.y}] += 1;
    }
    int junctions = 0;
    for (const auto &[p, d] : deg)
    {
      if (d > 2)
      {
        std::printf("  level %5.2f  deg=%d at (%lld, %lld)\n", c.level, d, static_cast<long long>(p.first),
                    static_cast<long long>(p.second));
        ++junctions;
      }
    }
    if (junctions == 0)
    {
      std::printf("  level %5.2f  (no junctions)\n", c.level);
    }
  }
}

// Level fit: how far each contour vertex sits from its nominal depth on the TRUE seabed. Corner
// smoothing (086) moves vertices off the marching-squares isobath; large deviation would mean a
// rounded corner cut across a steep feature and may cross an adjacent level (bracket risk).
// Synthetic-only: needs the analytic seabedDepth() formula as ground truth, which a real ENC chart
// has no equivalent of — callers must not run this in chart mode (see main()'s dispatch).
void reportLevelFit(const SparseChart &chart, const char *label)
{
  const SeabedParams sp{};
  std::printf("=== %s — contour level fit (|trueDepth - level|, m) ===\n", label);
  for (const Contour &c : chart.contours)
  {
    double worst = 0.0;
    double sum = 0.0;
    int n = 0;
    for (const Segment &s : c.segments)
    {
      for (const Point &p : {s.a, s.b})
      {
        const double dev =
            std::abs(seabedDepth(sp, chart.originX + p.x / chart.scaleX, chart.originY + p.y / chart.scaleY) - c.level);
        worst = std::max(worst, dev);
        sum += dev;
        ++n;
      }
    }
    std::printf("  level %5.2f  maxDev=%.3f  meanDev=%.3f  (%d verts)\n", c.level, worst, n ? sum / n : 0.0, n);
  }
}

void reportChart(const SparseChart &chart, const char *label)
{
  std::printf("=== %s  (scale=%.3g units/m, %zu contours) ===\n", label, chart.scaleX, chart.contours.size());
  std::printf("  level(m)   nSeg   median(m)   p25    p75     min     max\n");
  for (const Contour &c : chart.contours)
  {
    std::vector<double> len = segLenMeters(c, chart.scaleX);
    const double med = median(len); // median() sorts len in-place
    std::printf("  %7.2f  %6zu   %8.2f  %6.2f %6.2f  %6.2f  %7.2f\n", c.level, len.size(), med, quantile(len, 0.25),
                quantile(len, 0.75), len.empty() ? 0.0 : len.front(), len.empty() ? 0.0 : len.back());
  }
}

} // namespace

int main(int argc, char **argv)
{
  if (argc >= 2 && std::string(argv[1]).find(".chart") != std::string::npos)
  {
    const SparseChart chart = readChart(argv[1]);
    reportChart(chart, argv[1]);
    reportAngles(chart, argv[1]);    // format-agnostic (walks chart.contours) — chart-capable as-is
    reportJunctions(chart, argv[1]); // structural degree check on segments — chart-capable as-is
    std::printf("levelfit: skipped (synthetic-only; needs analytic truth)\n");
    return 0;
  }
  // No .chart file: demo synthetic. Optional argument — scale denominator for
  // Douglas-Peucker generalization (086); without it — over-dense raw marching-squares.
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  if (argc >= 2)
  {
    opts.targetScaleDenom = std::atof(argv[1]);
    opts.smoothContourCorners = argc < 3; // 086: 3rd arg present → smoothing OFF (before/after compare)
    const SparseChart gen = buildSparseChart(truth, quant, opts);
    reportChart(gen, "ANALYTIC DEMO (generalized)");
    reportAngles(gen, "ANALYTIC DEMO (generalized)");
    reportLevelFit(gen, "ANALYTIC DEMO (generalized)");
    ChartBuildOptions rawOpts;
    rawOpts.soundingStep = 10; // denom=0: un-stitched marching squares, to expose saddle junctions
    reportJunctions(buildSparseChart(truth, quant, rawOpts), "ANALYTIC DEMO (raw)");
    return 0;
  }
  reportChart(buildSparseChart(truth, quant, opts), "ANALYTIC DEMO (marching squares)");
  return 0;
}
