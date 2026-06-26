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

// Прямоугольная арея [x0,x1]×[y0,y1] как 4 граничных сегмента, диапазон глубин [zmin,zmax].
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

// Две смежные ареи [0,5] и [5,10], делящие ребро, дают РОВНО одну изобату уровня 5 на стыке;
// внешние (односторонние) рёбра изобат не дают.
LL_TEST(depare_shared_edge_makes_isobath_at_meeting_value)
{
  const std::vector<DeparePolygon> depare = {rectArea(0, 0, 10, 10, 0.0, 5.0), rectArea(0, 10, 10, 20, 5.0, 10.0)};
  const std::vector<Contour> cs = contoursFromDepare(depare);
  CHECK(cs.size() == 1);
  CHECK(countAtLevel(cs, 5.0) == 1); // ровно стыковое ребро (0,10)-(10,10)
  CHECK(countAtLevel(cs, 0.0) == 0); // внешние рёбра — не изобаты
  CHECK(countAtLevel(cs, 10.0) == 0);
}

// Нестыкующиеся диапазоны на общем ребре ([0,5] и [7,10]) изобату НЕ дают (S-58 Check 44).
LL_TEST(depare_nonmeeting_ranges_make_no_isobath)
{
  const std::vector<DeparePolygon> depare = {rectArea(0, 0, 10, 10, 0.0, 5.0), rectArea(0, 10, 10, 20, 7.0, 10.0)};
  const std::vector<Contour> cs = contoursFromDepare(depare);
  CHECK(cs.empty());
}

// Изобата лежит на стыке диапазонов обеих арей (bracket): уровень = max(zmin) = min(zmax),
// не мельче мелкой и не глубже глубокой ареи.
LL_TEST(depare_isobath_brackets_both_ranges)
{
  const std::vector<DeparePolygon> depare = {rectArea(0, 0, 10, 10, 2.0, 8.0), rectArea(0, 10, 10, 20, 8.0, 15.0)};
  const std::vector<Contour> cs = contoursFromDepare(depare);
  REQUIRE(cs.size() == 1);
  const double lv = cs[0].level;
  CHECK(lv == 8.0);
  CHECK(lv >= 2.0 && lv <= 8.0);  // в диапазоне мелкой ареи
  CHECK(lv >= 8.0 && lv <= 15.0); // и в диапазоне глубокой ареи
}
