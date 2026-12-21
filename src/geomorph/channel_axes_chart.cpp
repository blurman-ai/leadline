#include "geomorph/channel_axes_chart.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <ostream>
#include <thread>

#include "chart.h"
#include "chart_quantizer.h"
#include "dcel.h"
#include "interpolate/sample.h"
#include "tin_field.h"

namespace leadline
{

namespace
{

struct ChartExtent
{
  double x0, y0, x1, y1;
};

struct ChartInput
{
  channels::ChartSources src;
  ChartExtent ext;
};

[[nodiscard]] ChartInput collectChartSources(const SparseChart &chart, const Quantizer &q)
{
  ChartInput in;
  in.ext = {1e300, 1e300, -1e300, -1e300};
  const auto grow = [&](double x, double y)
  {
    in.ext.x0 = std::min(in.ext.x0, x), in.ext.x1 = std::max(in.ext.x1, x);
    in.ext.y0 = std::min(in.ext.y0, y), in.ext.y1 = std::max(in.ext.y1, y);
  };
  for (const Sounding &s : chart.soundings)
  {
    const double x = q.toWorldX(s.pos.x), y = q.toWorldY(s.pos.y);
    in.src.soundings.push_back({x, y, s.depth});
    grow(x, y);
  }
  for (const Contour &c : chart.contours)
    for (const Segment &sg : c.segments)
    {
      const double ax = q.toWorldX(sg.a.x), ay = q.toWorldY(sg.a.y), bx = q.toWorldX(sg.b.x), by = q.toWorldY(sg.b.y);
      in.src.contourSegs.push_back({ax, ay, bx, by});
      in.src.contourLevel.push_back(c.level);
      grow(ax, ay), grow(bx, by);
    }
  return in;
}

[[nodiscard]] channels::AnalysisGrid analysisGrid(const ChartExtent &e)
{
  const double dx = std::clamp(std::ceil(std::sqrt((e.x1 - e.x0) * (e.y1 - e.y0) / 8.0e6) / 5.0) * 5.0, 15.0, 60.0);
  channels::AnalysisGrid g;
  g.dx = dx, g.x0 = e.x0, g.y0 = e.y0;
  g.nx = static_cast<int>((e.x1 - e.x0) / dx) + 1;
  g.ny = static_cast<int>((e.y1 - e.y0) / dx) + 1;
  g.z.assign(static_cast<std::size_t>(g.nx) * static_cast<std::size_t>(g.ny), std::numeric_limits<double>::quiet_NaN());
  return g;
}

void fillGridDepth(channels::AnalysisGrid &g, const TinField &baseTin, const Quantizer &q, const Dcel &dcel)
{
  const int nth = static_cast<int>(std::max(1u, std::min(16u, std::thread::hardware_concurrency())));
  std::vector<std::thread> pool;
  for (int t = 0; t < nth; ++t)
    pool.emplace_back(
        [&, t]()
        {
          int hint = 0;
          for (int j = t; j < g.ny; j += nth)
            for (int i = 0; i < g.nx; ++i)
            {
              const Point p = q.toGrid(g.x0 + i * g.dx, g.y0 + j * g.dx);
              const int f = locateFace(dcel, p, hint);
              if (f >= 0)
              {
                hint = f;
                g.z[static_cast<std::size_t>(j) * static_cast<std::size_t>(g.nx) + static_cast<std::size_t>(i)] =
                    baryDepth(baseTin, f, p);
              }
            }
        });
  for (std::thread &th : pool)
    th.join();
}

} // namespace

std::vector<channels::ChannelAxis> detectChartChannelAxes(const TinField &baseTin, const SparseChart &chart)
{
  const Quantizer q = quantizerFromChart(chart);
  const ChartInput in = collectChartSources(chart, q);
  if (!(in.ext.x1 > in.ext.x0 && in.ext.y1 > in.ext.y0))
    return {};
  channels::AnalysisGrid g = analysisGrid(in.ext);
  fillGridDepth(g, baseTin, q, buildDcel(baseTin.ct));
  return channels::detectChannelAxesTiled(g, in.src);
}

void writeChannelAxes(std::ostream &out, const std::vector<channels::ChannelAxis> &axes)
{
  out << "# leadline channel axes v1 (#238): world m of the chart META frame; per axis \"AXIS n\" then n lines\n"
         "# \"x y width_m status\" with status 0 supported, 1 weak, 2 absent, 3 insufficient (source evidence:\n"
         "# chart sounding or isobath bracket at the S-57 CATZOC A1 bar). Advisory, not navigational.\n";
  const auto prec = out.precision(10);
  for (const channels::ChannelAxis &a : axes)
  {
    out << "AXIS " << a.points.size() << "\n";
    for (std::size_t k = 0; k < a.points.size(); ++k)
      out << a.points[k][0] << " " << a.points[k][1] << " " << a.widthM[k] << " "
          << static_cast<int>(a.evidence[k].status) << "\n";
  }
  out.precision(prec);
}

} // namespace leadline
