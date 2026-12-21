// #238: source-evidence channel-axis detector on analytic analysis grids.

#include <algorithm>
#include <cmath>
#include <vector>

#include "geomorph/channel_axes.h"
#include "test_harness.h"

using namespace leadline::channels;

namespace
{

// Plain 6 m bed, dx 10 m, 200 x 160 cells. `channel`: a straight channel 120 m wide, 4 m deep,
// along y = 800 m from the left grid edge (open there) to x = 1500 m. `pit`: the same trough closed
// at both ends (x 600..1200 m). Soundings every 60 m along the axis and on the banks.
AnalysisGrid makeGrid(bool channel, double xEnd, double xStart, ChartSources &src)
{
  AnalysisGrid g;
  g.nx = 200, g.ny = 160, g.dx = 10.0;
  g.z.resize(static_cast<std::size_t>(g.nx) * g.ny);
  const auto depthAt = [&](double x, double y)
  {
    const double along = x < xStart ? xStart - x : (x > xEnd ? x - xEnd : 0.0);
    const double d = std::hypot(along, y - 800.0);
    const double cut = std::max(0.0, 4.0 - std::max(0.0, d - 30.0) * (4.0 / 30.0));
    return 6.0 + (channel ? cut : 0.0);
  };
  for (int j = 0; j < g.ny; ++j)
    for (int i = 0; i < g.nx; ++i)
      g.z[static_cast<std::size_t>(j) * g.nx + i] = depthAt(i * g.dx, j * g.dx);
  for (double x = 0; x <= 1990; x += 60)
    for (double y : {800.0, 600.0, 1000.0})
      src.soundings.push_back({x, y, depthAt(x, y)});
  return g;
}

} // namespace

LL_TEST(channel_axes_open_channel_found)
{
  ChartSources src;
  const AnalysisGrid g = makeGrid(true, 1500.0, -1e9, src);
  const std::vector<ChannelAxis> axes = detectChannelAxes(g, src);
  REQUIRE(!axes.empty());
  int supported = 0;
  double maxOff = 0.0;
  for (const ChannelAxis &a : axes)
    for (std::size_t k = 0; k < a.points.size(); ++k)
      if (a.evidence[k].status == SectionStatus::Supported)
      {
        ++supported;
        maxOff = std::max(maxOff, std::abs(a.points[k][1] - 800.0));
      }
  CHECK(supported >= 60); // >= 600 m of supported axis at 10 m spacing
  CHECK(maxOff <= 20.0);  // the axis sits on the channel centreline (within 2 dx)
}

LL_TEST(channel_axes_flat_bed_has_none)
{
  ChartSources src;
  const AnalysisGrid g = makeGrid(false, 1500.0, -1e9, src);
  CHECK(detectChannelAxes(g, src).empty());
}

LL_TEST(channel_axes_closed_pit_rejected)
{
  // Closed elongated pit 600 m long, 120 m wide (aspect 5): class N2/N3, not a channel.
  ChartSources src;
  const AnalysisGrid g = makeGrid(true, 1200.0, 600.0, src);
  int supported = 0;
  for (const ChannelAxis &a : detectChannelAxes(g, src))
    for (const SectionEvidence &e : a.evidence)
      supported += e.status == SectionStatus::Supported ? 1 : 0;
  CHECK(supported == 0);
}

LL_TEST(channel_axes_tiled_matches_single_tile)
{
  ChartSources src;
  const AnalysisGrid g = makeGrid(true, 1500.0, -1e9, src);
  // one tile covering the grid: identical to the untiled detector
  const std::vector<ChannelAxis> a = detectChannelAxes(g, src);
  const std::vector<ChannelAxis> b = detectChannelAxesTiled(g, src, 400, 0, 2);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
    CHECK(a[i].points.size() == b[i].points.size());
}

LL_TEST(channel_axes_tiled_stitches_axis_across_seams)
{
  // The open channel runs along y = 800 m from x = 0 to 1500 m. 100-cell tiles put a column seam at
  // x = 995 m and a row seam at y = 995 m, so the channel crosses one seam and stays clear of the
  // other. The two tile pieces must come back as one axis spanning the seam.
  ChartSources src;
  const AnalysisGrid g = makeGrid(true, 1500.0, -1e9, src);
  const std::vector<ChannelAxis> axes = detectChannelAxesTiled(g, src, 100, 40, 2);
  REQUIRE(!axes.empty());
  bool spans = false;
  for (const ChannelAxis &a : axes)
  {
    REQUIRE(a.points.size() == a.widthM.size());
    REQUIRE(a.points.size() == a.evidence.size());
    double lo = 1e9, hi = -1e9;
    for (const auto &p : a.points)
      if (std::abs(p[1] - 800.0) <= 20.0)
        lo = std::min(lo, p[0]), hi = std::max(hi, p[0]);
    spans = spans || (lo < 900.0 && hi > 1100.0);
  }
  CHECK(spans);
  // Worker count does not change the stitched output.
  const std::vector<ChannelAxis> one = detectChannelAxesTiled(g, src, 100, 40, 1);
  REQUIRE(one.size() == axes.size());
  for (std::size_t i = 0; i < axes.size(); ++i)
    CHECK(one[i].points == axes[i].points);
}
