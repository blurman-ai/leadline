#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "point.h"
#include "test_harness.h"

using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::Contour;
using leadline::Point;
using leadline::Segment;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::Wall;

namespace
{

// Small chart: 2 soundings, level 10 contour from two adjacent segments (shared vertex),
// one wall polyline.
SparseChart tinyChart()
{
  SparseChart chart;
  chart.soundings = {Sounding{Point{0, 50}, 12.0}, Sounding{Point{40, 50}, 18.0}};
  Contour c;
  c.level = 10.0;
  c.segments = {Segment{Point{0, 0}, Point{10, 0}}, Segment{Point{10, 0}, Point{20, 0}}};
  chart.contours = {c};
  chart.walls = {Wall{{Point{5, 5}, Point{5, 15}}}};
  return chart;
}

int countWallConstraints(const CdtInput &in)
{
  int n = 0;
  for (const auto &c : in.constraints)
  {
    if (c.wall)
    {
      ++n;
    }
  }
  return n;
}

} // namespace

// Shared vertex of adjacent contour segments deduplicated to single node.
LL_TEST(cdt_input_dedups_shared_contour_vertex)
{
  const CdtInput in = cdtInputFromChart(tinyChart());
  // 2 soundings + 3 contour vertices (0,0)(10,0)(20,0) + 2 wall vertices = 7
  CHECK(in.nodes.size() == 7);
  CHECK(in.depth.size() == in.nodes.size());
}

// Contour segments → regular constraints; wall link → wall-constraint.
LL_TEST(cdt_input_flags_walls)
{
  const CdtInput in = cdtInputFromChart(tinyChart());
  CHECK(in.constraints.size() == 3); // 2 contour + 1 wall
  CHECK(countWallConstraints(in) == 1);
}

// Node depth = contour level / sounding value.
LL_TEST(cdt_input_carries_node_depth)
{
  const CdtInput in = cdtInputFromChart(tinyChart());
  CHECK(in.depth[0] == 12.0); // first sounding
  CHECK(in.depth[2] == 10.0); // first contour vertex → level 10
}
