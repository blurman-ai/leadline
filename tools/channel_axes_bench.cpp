// #238 channel_axes_bench: run the C++ channel-axis detector on a whole chart (or a window) and
// write the axes; optionally dump the internal analysis grid (raw float64, row-major) so the #237
// Python reference can be run on the identical grid. Timings go to stderr.
//
// usage: channel_axes_bench --chart <file.chart> --out <axes.txt> [--dx D] [--window x0 x1 y0 y1]
//                           [--grid-out <file.f64>]

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "dcel.h"
#include "geomorph/channel_axes.h"
#include "stage4.h"
#include "stage4_mesh.h"
#include "tin_face.h"

namespace leadline
{
[[nodiscard]] SparseChart readChart(const std::string &path);
[[nodiscard]] int locateFace(const Dcel &dcel, Point q, int startFace);
[[nodiscard]] double baryDepth(const TinField &tin, int face, Point q);
} // namespace leadline

using namespace leadline;

int main(int argc, char **argv)
{
  std::string chartPath, outPath, gridOut;
  double dx = 0.0, wx0 = 0, wx1 = 0, wy0 = 0, wy1 = 0;
  bool window = false;
  for (int a = 1; a < argc; ++a)
  {
    const std::string k = argv[a];
    if (k == "--chart" && a + 1 < argc)
      chartPath = argv[++a];
    else if (k == "--out" && a + 1 < argc)
      outPath = argv[++a];
    else if (k == "--grid-out" && a + 1 < argc)
      gridOut = argv[++a];
    else if (k == "--dx" && a + 1 < argc)
      dx = std::atof(argv[++a]);
    else if (k == "--window" && a + 4 < argc)
    {
      wx0 = std::atof(argv[++a]), wx1 = std::atof(argv[++a]), wy0 = std::atof(argv[++a]), wy1 = std::atof(argv[++a]);
      window = true;
    }
    else
    {
      std::fprintf(stderr, "usage: %s --chart C --out A [--dx D] [--window x0 x1 y0 y1] [--grid-out G]\n", argv[0]);
      return 2;
    }
  }
  if (chartPath.empty() || outPath.empty())
    return 2;
  const auto t0 = std::chrono::steady_clock::now();
  const SparseChart chart = readChart(chartPath);
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const auto t1 = std::chrono::steady_clock::now();
  channels::ChartSources src;
  double bx0 = 1e300, by0 = 1e300, bx1 = -1e300, by1 = -1e300;
  const auto grow = [&](double x, double y)
  { bx0 = std::min(bx0, x), bx1 = std::max(bx1, x), by0 = std::min(by0, y), by1 = std::max(by1, y); };
  for (const Sounding &s : chart.soundings)
  {
    const double x = mesh.quant.toWorldX(s.pos.x), y = mesh.quant.toWorldY(s.pos.y);
    src.soundings.push_back({x, y, s.depth});
    grow(x, y);
  }
  for (const Contour &c : chart.contours)
    for (const Segment &sg : c.segments)
    {
      const double ax = mesh.quant.toWorldX(sg.a.x), ay = mesh.quant.toWorldY(sg.a.y);
      const double bx = mesh.quant.toWorldX(sg.b.x), by = mesh.quant.toWorldY(sg.b.y);
      src.contourSegs.push_back({ax, ay, bx, by});
      src.contourLevel.push_back(c.level);
      grow(ax, ay), grow(bx, by);
    }
  if (window)
    bx0 = wx0, bx1 = wx1, by0 = wy0, by1 = wy1;
  if (dx <= 0.0)
    dx = std::clamp(std::ceil(std::sqrt((bx1 - bx0) * (by1 - by0) / 8.0e6) / 5.0) * 5.0, 15.0, 60.0);
  channels::AnalysisGrid g;
  g.dx = dx, g.x0 = bx0, g.y0 = by0;
  g.nx = static_cast<int>((bx1 - bx0) / dx) + 1;
  g.ny = static_cast<int>((by1 - by0) / dx) + 1;
  g.z.assign(static_cast<std::size_t>(g.nx) * g.ny, std::nan(""));
  int hint = 0;
  for (int j = 0; j < g.ny; ++j)
    for (int i = 0; i < g.nx; ++i)
    {
      const Point q = mesh.quant.toGrid(g.x0 + i * dx, g.y0 + j * dx);
      const int f = locateFace(mesh.dcel, q, hint);
      if (f >= 0)
      {
        hint = f;
        g.z[static_cast<std::size_t>(j) * g.nx + i] = baryDepth(mesh.tin, f, q);
      }
    }
  const auto t2 = std::chrono::steady_clock::now();
  if (!gridOut.empty())
  {
    std::ofstream go(gridOut, std::ios::binary);
    go.write(reinterpret_cast<const char *>(g.z.data()), static_cast<std::streamsize>(g.z.size() * sizeof(double)));
  }
  const std::vector<channels::ChannelAxis> axes =
      std::getenv("CH_UNTILED") ? channels::detectChannelAxes(g, src) : channels::detectChannelAxesTiled(g, src);
  const auto t3 = std::chrono::steady_clock::now();
  std::ofstream out(outPath);
  out.precision(10);
  out << "# grid nx=" << g.nx << " ny=" << g.ny << " dx=" << g.dx << " x0=" << g.x0 << " y0=" << g.y0 << "\n";
  for (const channels::ChannelAxis &a : axes)
  {
    out << "AXIS " << a.points.size() << "\n";
    for (std::size_t k = 0; k < a.points.size(); ++k)
      out << a.points[k][0] << " " << a.points[k][1] << " " << a.widthM[k] << " "
          << static_cast<int>(a.evidence[k].status) << "\n";
  }
  const auto ms = [](auto a, auto b) { return std::chrono::duration<double, std::milli>(b - a).count(); };
  std::fprintf(stderr, "TIMING mesh_ms=%.0f grid_ms=%.0f detect_ms=%.0f total_ms=%.0f grid=%dx%d dx=%g axes=%zu\n",
               ms(t0, t1), ms(t1, t2), ms(t2, t3), ms(t0, t3), g.nx, g.ny, g.dx, axes.size());
  return 0;
}
