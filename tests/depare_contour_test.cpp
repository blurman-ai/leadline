#include <cstdint>
#include <vector>

#include "chart.h"
#include "depare_contour.h"
#include "point.h"
#include "test_harness.h"

using leadline::Contour;
using leadline::contoursFromDepare;
using leadline::DeparePolygon;
using leadline::Point;
using leadline::Segment;

namespace
{

// Rectangular area [x0,x1]×[y0,y1] as 4 boundary segments, depth range [zmin,zmax].
DeparePolygon rectArea(std::int64_t x0, std::int64_t y0, std::int64_t x1, std::int64_t y1, double zmin, double zmax)
{
  DeparePolygon dp;
  dp.zmin = zmin;
  dp.zmax = zmax;
  dp.boundary = {Segment{Point{x0, y0}, Point{x1, y0}}, Segment{Point{x1, y0}, Point{x1, y1}},
                 Segment{Point{x1, y1}, Point{x0, y1}}, Segment{Point{x0, y1}, Point{x0, y0}}};
  return dp;
}

int countAtLevel(const std::vector<Contour> &cs, double level)
{
  for (const Contour &c : cs)
  {
    if (c.level == level)
    {
      return static_cast<int>(c.segments.size());
    }
  }
  return 0;
}

} // namespace

// Two adjacent areas [0,5] and [5,10], sharing edge, give EXACTLY one isobath at level 5 at junction;
// outer (one-sided) edges produce no isobaths.
LL_TEST(depare_shared_edge_makes_isobath_at_meeting_value)
{
  const std::vector<DeparePolygon> depare = {rectArea(0, 0, 10, 10, 0.0, 5.0), rectArea(0, 10, 10, 20, 5.0, 10.0)};
  const std::vector<Contour> cs = contoursFromDepare(depare);
  CHECK(cs.size() == 1);
  CHECK(countAtLevel(cs, 5.0) == 1); // exactly the junction edge (0,10)-(10,10)
  CHECK(countAtLevel(cs, 0.0) == 0); // outer edges — not isobaths
  CHECK(countAtLevel(cs, 10.0) == 0);
}

// Non-meeting ranges on shared edge ([0,5] and [7,10]) do NOT produce isobath (S-58 Check 44).
LL_TEST(depare_nonmeeting_ranges_make_no_isobath)
{
  const std::vector<DeparePolygon> depare = {rectArea(0, 0, 10, 10, 0.0, 5.0), rectArea(0, 10, 10, 20, 7.0, 10.0)};
  const std::vector<Contour> cs = contoursFromDepare(depare);
  CHECK(cs.empty());
}

// Isobath lies at junction of ranges of both areas (bracket): level = max(zmin) = min(zmax),
// not shallower than shallow area and not deeper than deep area.
LL_TEST(depare_isobath_brackets_both_ranges)
{
  const std::vector<DeparePolygon> depare = {rectArea(0, 0, 10, 10, 2.0, 8.0), rectArea(0, 10, 10, 20, 8.0, 15.0)};
  const std::vector<Contour> cs = contoursFromDepare(depare);
  REQUIRE(cs.size() == 1);
  const double lv = cs[0].level;
  CHECK(lv == 8.0);
  CHECK(lv >= 2.0 && lv <= 8.0);  // in range of shallow area
  CHECK(lv >= 8.0 && lv <= 15.0); // and in range of deep area
}
