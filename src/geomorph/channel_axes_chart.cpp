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

std::vector<channels::ChannelAxis> detectChartChannelAxes(const TinField &baseTin, const SparseChart &chart)
{
  const Quantizer q = quantizerFromChart(chart);
  channels::ChartSources src;
  double bx0 = 1e300, by0 = 1e300, bx1 = -1e300, by1 = -1e300;
  const auto grow = [&](double x, double y)
  { bx0 = std::min(bx0, x), bx1 = std::max(bx1, x), by0 = std::min(by0, y), by1 = std::max(by1, y); };
  for (const Sounding &s : chart.soundings)
  {
    const double x = q.toWorldX(s.pos.x), y = q.toWorldY(s.pos.y);
    src.soundings.push_back({x, y, s.depth});
    grow(x, y);
  }
  for (const Contour &c : chart.contours)
    for (const Segment &sg : c.segments)
    {
      const double ax = q.toWorldX(sg.a.x), ay = q.toWorldY(sg.a.y), bx = q.toWorldX(sg.b.x), by = q.toWorldY(sg.b.y);
      src.contourSegs.push_back({ax, ay, bx, by});
      src.contourLevel.push_back(c.level);
      grow(ax, ay), grow(bx, by);
    }
  if (!(bx1 > bx0 && by1 > by0))
    return {};
  const double dx = std::clamp(std::ceil(std::sqrt((bx1 - bx0) * (by1 - by0) / 8.0e6) / 5.0) * 5.0, 15.0, 60.0);
  channels::AnalysisGrid g;
  g.dx = dx, g.x0 = bx0, g.y0 = by0;
  g.nx = static_cast<int>((bx1 - bx0) / dx) + 1;
  g.ny = static_cast<int>((by1 - by0) / dx) + 1;
  g.z.assign(static_cast<std::size_t>(g.nx) * static_cast<std::size_t>(g.ny), std::numeric_limits<double>::quiet_NaN());
  const Dcel dcel = buildDcel(baseTin.ct);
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
              const Point p = q.toGrid(g.x0 + i * dx, g.y0 + j * dx);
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
  return channels::detectChannelAxesTiled(g, src);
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
