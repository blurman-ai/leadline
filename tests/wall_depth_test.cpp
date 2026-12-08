#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "point.h"
#include "test_harness.h"

using leadline::buildDcel;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::Dcel;
using leadline::delaunayConstrained;
using leadline::Point;
using leadline::resolveWallNodeDepth;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::Wall;

namespace
{

// Sounding grid 5x5 (depth 10+i) on both sides of vertical wall x=250. Such a two-sided
// water wall keeps the legacy rule: copy depth from the nearest sounding (10..14).
SparseChart wallChart()
{
  SparseChart c;
  for (int j = 0; j < 5; ++j)
  {
    for (int i = 0; i < 5; ++i)
    {
      c.soundings.push_back(Sounding{Point{i * 100, j * 100}, 10.0 + i});
    }
  }
  c.walls = {Wall{{Point{250, 50}, Point{250, 350}}}};
  return c;
}

CdtInput resolvedInput()
{
  CdtInput in = cdtInputFromChart(wallChart());
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const Dcel d = buildDcel(ct);
  resolveWallNodeDepth(d, in);
  return in;
}

} // namespace

// Two-sided wall: before resolution wall nodes are stubs; after — real neighbor depth; non-wall untouched.
LL_TEST(wall_depth_fix_kills_zero_spike)
{
  CdtInput in = cdtInputFromChart(wallChart());
  int wallIdx = -1;
  for (std::size_t i = 0; i < in.wallNode.size(); ++i)
  {
    if (in.wallNode[i])
    {
      wallIdx = static_cast<int>(i);
      break;
    }
  }
  REQUIRE(wallIdx >= 0);
  CHECK(in.depth[static_cast<std::size_t>(wallIdx)] == 0.0); // placeholder before fix

  const std::vector<double> before = in.depth;
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);

  for (std::size_t i = 0; i < in.wallNode.size(); ++i)
  {
    if (in.wallNode[i])
    {
      CHECK(in.depth[i] != 0.0);                         // spike killed
      CHECK(in.depth[i] >= 10.0 && in.depth[i] <= 14.0); // real sounding depth
    }
    else
    {
      CHECK(in.depth[i] == before[i]); // non-wall unchanged
    }
  }
}

// Determinism: two runs yield identical depths.
LL_TEST(wall_depth_is_deterministic)
{
  const CdtInput a = resolvedInput();
  const CdtInput b = resolvedInput();
  REQUIRE(a.depth.size() == b.depth.size());
  for (std::size_t i = 0; i < a.depth.size(); ++i)
  {
    CHECK(a.depth[i] == b.depth[i]);
  }
}

// Regression for the #191 contract after the author's COALNE correction: when chart evidence exists only
// on the wet side, the empty dry side is land at datum 0. The wall node must not inherit water depth.
LL_TEST(wall_depth_empty_dry_side_stays_at_zero_datum)
{
  SparseChart c;
  for (int y = 100; y <= 900; y += 100)
  {
    c.soundings.push_back(Sounding{Point{300, y}, 12.0});
    c.soundings.push_back(Sounding{Point{450, y}, 14.0});
  }
  Wall w;
  for (int y = 0; y <= 1000; y += 50)
  {
    w.line.push_back(Point{500, y});
  }
  c.walls = {w};

  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const Dcel d = buildDcel(ct);
  const int resolved = resolveWallNodeDepth(d, in);
  int walls = 0;
  for (std::size_t i = 0; i < in.wallNode.size(); ++i)
  {
    if (!in.wallNode[i])
    {
      continue;
    }
    ++walls;
    CHECK(in.depth[i] == 0.0);
  }
  CHECK(walls > 0);
  CHECK(resolved == 0);
}
