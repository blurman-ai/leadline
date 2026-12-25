#include <optional>
#include <vector>

#include "interpolate/depare_index.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

// Two stacked rectangles on a metres grid (scale 1 unit = 1 m): [10,20] below y=100, [20,50] above,
// sharing the y=100 edge; plus a [5,5] exact-depth hole punched inside the lower rectangle's ring
// list (even-odd parity must exclude the hole's interior).
SparseChart depareChart()
{
  SparseChart chart;
  chart.scaleX = 1.0;
  chart.scaleY = 1.0;
  DeparePolygon lower;
  lower.zmin = 10.0;
  lower.zmax = 20.0;
  for (int x = 0; x < 200; x += 100)
  {
    lower.boundary.push_back(Segment{Point{x, 0}, Point{x + 100, 0}});
    lower.boundary.push_back(Segment{Point{x, 100}, Point{x + 100, 100}});
  }
  for (int y = 0; y < 100; y += 100)
  {
    lower.boundary.push_back(Segment{Point{0, y}, Point{0, y + 100}});
    lower.boundary.push_back(Segment{Point{200, y}, Point{200, y + 100}});
  }
  chart.depare.push_back(lower);
  DeparePolygon upper;
  upper.zmin = 20.0;
  upper.zmax = 50.0;
  for (int x = 0; x < 200; x += 100)
  {
    upper.boundary.push_back(Segment{Point{x, 100}, Point{x + 100, 100}});
    upper.boundary.push_back(Segment{Point{x, 200}, Point{x + 100, 200}});
  }
  upper.boundary.push_back(Segment{Point{0, 100}, Point{0, 200}});
  upper.boundary.push_back(Segment{Point{200, 100}, Point{200, 200}});
  chart.depare.push_back(upper);
  return chart;
}

} // namespace

LL_TEST(depare_index_contains_and_most_specific)
{
  const SparseChart chart = depareChart();
  const DepareIndex idx(chart.depare, Quantizer(1.0, 0.0, 0.0), 100.0);
  REQUIRE(!idx.empty());

  const std::optional<DepareRange> low = idx.containing(Point{100, 50});
  REQUIRE(low.has_value());
  CHECK(low->zmin == 10.0);
  CHECK(low->zmax == 20.0);

  const std::optional<DepareRange> high = idx.containing(Point{100, 150});
  REQUIRE(high.has_value());
  CHECK(high->zmin == 20.0);
  CHECK(high->zmax == 50.0);

  CHECK(!idx.containing(Point{300, 50}).has_value());  // outside every area (x)
  CHECK(!idx.containing(Point{100, 250}).has_value()); // outside every area (y)
}

LL_TEST(depare_index_exact_depth_area_wins)
{
  SparseChart chart = depareChart();
  DeparePolygon exact;
  exact.zmin = 13.6;
  exact.zmax = 13.6; // dredged project depth: zero-span bracket inside the lower rectangle
  for (int x = 50; x < 150; x += 50)
  {
    exact.boundary.push_back(Segment{Point{x, 25}, Point{x + 50, 25}});
    exact.boundary.push_back(Segment{Point{x, 75}, Point{x + 50, 75}});
  }
  exact.boundary.push_back(Segment{Point{50, 25}, Point{50, 75}});
  exact.boundary.push_back(Segment{Point{150, 25}, Point{150, 75}});
  chart.depare.push_back(exact);
  const DepareIndex idx(chart.depare, Quantizer(1.0, 0.0, 0.0), 100.0);

  const std::optional<DepareRange> dredged = idx.containing(Point{100, 50});
  REQUIRE(dredged.has_value());
  CHECK(dredged->zmin == 13.6); // most-specific (smallest span) area wins
  CHECK(dredged->zmax == 13.6);

  const std::optional<DepareRange> beside = idx.containing(Point{20, 50});
  REQUIRE(beside.has_value());
  CHECK(beside->zmin == 10.0);
  CHECK(beside->zmax == 20.0);
}

LL_TEST(depare_index_empty_chart_is_empty)
{
  const SparseChart chart = depareChart();
  const DepareIndex none(chart.depare, Quantizer(1.0, 0.0, 0.0), 100.0);
  REQUIRE(!none.empty());
  SparseChart bare;
  bare.scaleX = 1.0;
  bare.scaleY = 1.0;
  const DepareIndex empty(bare.depare, Quantizer(1.0, 0.0, 0.0), 100.0);
  CHECK(empty.empty());
  CHECK(!empty.containing(Point{100, 50}).has_value());
}

// #262: an area with a deeper sounding inside does not bound the water between its soundings; its other bound and the
// neighbour stay as charted.
LL_TEST(depare_index_opens_the_bound_that_a_sounding_breaks)
{
  const auto box = [](std::int64_t x0, std::int64_t x1, double zmin, double zmax)
  {
    const Point a{x0, 0};
    const Point b{x1, 0};
    const Point c{x1, 100};
    const Point d{x0, 100};
    DeparePolygon out;
    out.zmin = zmin;
    out.zmax = zmax;
    out.boundary = {Segment{a, b}, Segment{b, c}, Segment{c, d}, Segment{d, a}};
    return out;
  };
  DepareIndex index({box(0, 100, 3.6, 9.1), box(100, 200, 3.6, 9.1), box(200, 300, 3.6, 9.1)}, Quantizer(1.0, 0.0, 0.0),
                    100.0);
  Sounding support{Point{150, 50}, 20.0};
  support.role = SoundingRole::NeatlineSupport;
  index.openBrokenBounds(
      {Sounding{Point{50, 50}, 13.4}, Sounding{Point{50, 60}, 9.1}, support, Sounding{Point{250, 50}, 2.0}});
  const std::optional<DepareRange> deep = index.containing(Point{20, 20});
  const std::optional<DepareRange> kept = index.containing(Point{120, 20});
  const std::optional<DepareRange> shoal = index.containing(Point{220, 20});
  REQUIRE(deep.has_value() && kept.has_value() && shoal.has_value());
  CHECK(std::isinf(deep->zmax));
  CHECK(deep->zmin == 3.6);
  CHECK(kept->zmin == 3.6);
  CHECK(kept->zmax == 9.1);
  CHECK(std::isinf(shoal->zmin));
  CHECK(shoal->zmax == 9.1);
}
