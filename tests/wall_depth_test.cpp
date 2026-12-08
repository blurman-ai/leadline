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

// Sounding grid 5x5 (depth 10+i) + vertical wall x=250. Wall nodes have no depth
// (placeholder 0) -> resolveWallNodeDepth must take depth from nearest sounding (10..14).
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

// "Spikes": before fix wall nodes = 0 (spike), after — real neighbor depth; non-wall untouched.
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

// Regression for the #191 contract: an inner wall inside a closed wall polygon has no direct non-wall
// one-ring neighbour. Propagation through wall nodes must still tie it to chart depth evidence.
LL_TEST(wall_depth_propagates_through_wall_only_rings)
{
  SparseChart c;
  c.soundings = {Sounding{Point{-100, 50}, 12.0}, Sounding{Point{200, 50}, 13.0}, Sounding{Point{50, -100}, 14.0},
                 Sounding{Point{50, 200}, 15.0}};
  Wall outer;
  for (const Point p : {Point{0, 0}, Point{100, 0}, Point{100, 100}, Point{0, 100}, Point{0, 0}})
  {
    outer.line.push_back(p);
  }
  Wall inner;
  for (int y = 30; y <= 70; y += 5)
  {
    inner.line.push_back(Point{50, y});
  }
  c.walls = {outer, inner};

  CdtInput in = cdtInputFromChart(c);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  const Dcel d = buildDcel(ct);
  int wallOnlyOneRings = 0;
  for (std::size_t v = 0; v < in.wallNode.size(); ++v)
  {
    if (!in.wallNode[v])
    {
      continue;
    }
    bool hasNonWall = false;
    for (std::size_t h = 0; h < d.halfEdges.size(); ++h)
    {
      if (d.halfEdges[h].origin == static_cast<int>(v) && !in.wallNode[static_cast<std::size_t>(halfEdgeDest(d, h))])
      {
        hasNonWall = true;
      }
    }
    wallOnlyOneRings += hasNonWall ? 0 : 1;
  }
  REQUIRE(wallOnlyOneRings > 0);

  const int resolved = resolveWallNodeDepth(d, in);
  int walls = 0;
  for (std::size_t i = 0; i < in.wallNode.size(); ++i)
  {
    if (!in.wallNode[i])
    {
      continue;
    }
    ++walls;
    CHECK(in.depth[i] >= 12.0);
    CHECK(in.depth[i] <= 15.0);
  }
  CHECK(resolved == walls);
}
