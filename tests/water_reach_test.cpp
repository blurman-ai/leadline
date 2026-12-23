#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "compartment_checks.h"
#include "geomorph/embayment.h"
#include "geomorph/ring_topology.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

constexpr std::int64_t kFar = 10000; // the land behind each coast ends well away from the water

// Vertices about every `link` along the corner polyline; the corners themselves are kept.
std::vector<Point> polyline(const std::vector<Point> &corners, double link)
{
  std::vector<Point> out{corners.front()};
  for (std::size_t i = 0; i + 1 < corners.size(); ++i)
  {
    const Point a = corners[i];
    const Point b = corners[i + 1];
    const int n = std::max(1, static_cast<int>(std::lround(dist(a, b) / link)));
    for (int k = 1; k <= n; ++k)
    {
      out.push_back({a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n});
    }
  }
  return out;
}

// A coast given from left to right with land on the side of y = landY.
void addCoast(SparseChart &chart, const std::vector<Point> &coast, std::int64_t landY)
{
  chart.walls.push_back({coast, WallType::Coastline, 0.0});
  std::vector<Point> ring = coast;
  ring.push_back({coast.back().x, landY});
  ring.push_back({coast.front().x, landY});
  ring.push_back(coast.front());
  chart.land.push_back(LandArea{lineSegments(ring)});
}

void addIsland(SparseChart &chart, std::vector<Point> corners, double link)
{
  corners.push_back(corners.front());
  const std::vector<Point> ring = polyline(corners, link);
  chart.walls.push_back({ring, WallType::Coastline, 0.0});
  chart.land.push_back(LandArea{lineSegments(ring)});
}

std::int64_t meander(std::int64_t x) { return std::lround(150.0 * std::sin(static_cast<double>(x) / 400.0)); }

// A winding river 200 wide that enters the chart on the left and leaves it on the right.
SparseChart riverChart(std::int64_t link)
{
  std::vector<Point> north;
  std::vector<Point> south;
  for (std::int64_t x = 0; x <= 3000; x += link)
  {
    north.push_back({x, meander(x) + 100});
    south.push_back({x, meander(x) - 100});
  }
  SparseChart chart;
  addCoast(chart, north, kFar);
  addCoast(chart, south, -kFar);
  return chart;
}

std::vector<const WaterCompartment *> reaches(const WaterCompartmentSet &set)
{
  std::vector<const WaterCompartment *> out;
  for (const WaterCompartment &c : set.compartments)
  {
    if (c.mechanism == CompartmentMechanism::OppositeShores)
    {
      out.push_back(&c);
    }
  }
  return out;
}

bool covers(const WaterCompartment &c, Point p) { return RingRegion(c.boundary).side(p) != RingSide::Outside; }

const WaterCompartment *longest(const std::vector<const WaterCompartment *> &list)
{
  const auto it = std::max_element(list.begin(), list.end(), [](const WaterCompartment *a, const WaterCompartment *b)
                                   { return a->lengthM < b->lengthM; });
  return it == list.end() ? nullptr : *it;
}

const std::vector<Point> kNorthStraight{{0, 300}, {3000, 300}};
const std::vector<Point> kSouthStraight{{0, -300}, {3000, -300}};

SparseChart straitChart()
{
  SparseChart chart;
  addCoast(chart, polyline(kNorthStraight, 50), kFar);
  addCoast(chart, polyline(kSouthStraight, 50), -kFar);
  return chart;
}

// A stem 200 wide that divides at x = 1000 around a wedge of land into two arms 150 wide.
SparseChart forkChart()
{
  SparseChart chart;
  addCoast(chart, polyline({{0, 100}, {1000, 100}, {2500, 850}}, 40), kFar);
  addCoast(chart, polyline({{0, -100}, {1000, -100}, {2500, -850}}, 40), -kFar);
  const std::vector<Point> spur = polyline({{2500, 680}, {1140, 0}, {2500, -680}}, 40);
  chart.walls.push_back({spur, WallType::Coastline, 0.0});
  std::vector<Point> ring = spur;
  ring.push_back(ring.front());
  chart.land.push_back(LandArea{lineSegments(ring)});
  return chart;
}

} // namespace

LL_TEST(water_reach_river_between_two_coasts)
{
  // Dense and sparse digitizing must describe the same river.
  for (const std::int64_t link : {25, 50, 150})
  {
    const WaterCompartmentSet set = detectChecked(riverChart(link));
    const std::vector<const WaterCompartment *> found = reaches(set);
    REQUIRE(found.size() == 1);
    const WaterCompartment &river = *found.front();
    CHECK(river.kind == WaterCompartmentKind::OpenCorridor);
    CHECK(river.strength == CompartmentStrength::Marked);
    CHECK(river.evidence == CompartmentEvidence::EvidenceEmpty);
    CHECK(river.closures.size() == 2);
    CHECK(!river.closures[0].mouth && !river.closures[1].mouth);
    CHECK(river.headPoints.empty());
    CHECK(river.widthM > 150.0 && river.widthM < 210.0); // 200 along y, less across the bends
    CHECK(river.minWidthM > 130.0 && river.maxWidthM < 260.0);
    CHECK(river.lengthM > 2800.0 && river.lengthM < 3500.0);
    for (std::int64_t x = 0; x <= 3000; x += 300)
    {
      CHECK(covers(river, {x, meander(x)}));
    }
    // Each bank is one whole coast.
    REQUIRE(river.banks.size() == 2);
    REQUIRE(river.boundarySegments.size() == 4);
    CHECK(river.boundarySegments[0].source == CompartmentBoundarySource::Coastline);
    CHECK(river.boundarySegments[1].source == CompartmentBoundarySource::OpenClosure);
    CHECK(river.boundarySegments[0].objectIndex != river.boundarySegments[2].objectIndex);
    for (const CompartmentBank &bank : river.banks)
    {
      const bool north = river.boundary[static_cast<std::size_t>(bank.first)].y >
                         meander(river.boundary[static_cast<std::size_t>(bank.first)].x);
      for (int i = bank.first; i <= bank.last; ++i)
      {
        const Point p = river.boundary[static_cast<std::size_t>(i)];
        CHECK((p.y > meander(p.x)) == north);
      }
    }
  }
}

LL_TEST(water_reach_strait_keeps_the_island_as_a_hole)
{
  SparseChart chart = straitChart();
  addIsland(chart, {{1300, -60}, {1700, -60}, {1700, 60}, {1300, 60}}, 50);
  const WaterCompartmentSet set = detectChecked(chart);
  const WaterCompartment *strait = longest(reaches(set));
  REQUIRE(strait != nullptr);
  CHECK(strait->lengthM > 2700.0);
  CHECK(strait->closures.size() == 2);
  REQUIRE(strait->holes.size() == 1);
  CHECK(strait->holes[0].objectIndex == 2);
  CHECK(covers(*strait, {200, 0}) && covers(*strait, {2800, 0}));
  // The passages on both sides of the island are inside the strait, never a second owner of its ends.
  for (const WaterCompartment *r : reaches(set))
  {
    CHECK(r == strait || r->parent == strait->id);
    CHECK(r == strait || r->lengthM < 1000.0);
  }
}

LL_TEST(water_reach_island_as_long_as_the_strait_gives_two_passages)
{
  SparseChart chart = straitChart();
  addIsland(chart, {{300, -100}, {2700, -100}, {2700, 100}, {300, 100}}, 50);
  const WaterCompartmentSet set = detectChecked(chart);
  int passages = 0;
  for (const WaterCompartment *r : reaches(set))
  {
    const bool north = covers(*r, {1500, 200});
    const bool south = covers(*r, {1500, -200});
    passages += north != south && r->lengthM > 2000.0 ? 1 : 0;
    CHECK(!(north && south) || r->holes.size() == 1);
  }
  CHECK(passages == 2);
}

LL_TEST(water_reach_fork_is_three_reaches_that_meet)
{
  const WaterCompartmentSet set = detectChecked(forkChart());
  const std::vector<const WaterCompartment *> found = reaches(set);
  REQUIRE(found.size() == 3);
  const std::vector<Point> axis{{500, 0}, {2000, 510}, {2000, -510}};
  std::vector<const WaterCompartment *> byArm;
  for (const Point p : axis)
  {
    const auto it = std::find_if(found.begin(), found.end(), [&](const WaterCompartment *r) { return covers(*r, p); });
    REQUIRE(it != found.end());
    byArm.push_back(*it);
  }
  for (std::size_t i = 0; i < 3; ++i)
  {
    for (std::size_t j = 0; j < 3; ++j)
    {
      CHECK(covers(*byArm[i], axis[j]) == (i == j));
      CHECK(i == j || std::count(byArm[i]->adjacent.begin(), byArm[i]->adjacent.end(), byArm[j]->id) == 1);
    }
  }
}

LL_TEST(water_reach_narrow_creek_is_a_side_mouth_of_the_river)
{
  SparseChart chart;
  addCoast(chart, polyline({{0, 100}, {1480, 100}, {1480, 700}, {1510, 700}, {1510, 100}, {3000, 100}}, 30), kFar);
  addCoast(chart, polyline({{0, -100}, {3000, -100}}, 30), -kFar);
  const WaterCompartmentSet set = detectChecked(chart);
  const WaterCompartment *river = longest(reaches(set));
  REQUIRE(river != nullptr);
  CHECK(river->lengthM > 2800.0);
  CHECK(river->closures.size() == 3);
  CHECK(!covers(*river, {1495, 400}));
  CHECK(std::any_of(set.compartments.begin(), set.compartments.end(),
                    [&](const WaterCompartment &c) { return &c != river && covers(c, {1495, 400}); }));
}

LL_TEST(water_reach_funnel_estuary_ends_where_the_coasts_turn_away)
{
  // 100 wide at the head end, 700 wide at the mouth 1500 further; then both coasts turn away at 90 degrees.
  SparseChart chart;
  addCoast(chart, polyline({{0, 50}, {1500, 350}, {1500, 3000}}, 50), kFar);
  addCoast(chart, polyline({{0, -50}, {1500, -350}, {1500, -3000}}, 50), -kFar);
  chart.land[0].boundary = lineSegments(
      [&]
      {
        std::vector<Point> ring = chart.walls[0].line;
        ring.push_back({0, 3000});
        ring.push_back(ring.front());
        return ring;
      }());
  chart.land[1].boundary = lineSegments(
      [&]
      {
        std::vector<Point> ring = chart.walls[1].line;
        ring.push_back({0, -3000});
        ring.push_back(ring.front());
        return ring;
      }());
  for (std::int64_t y = -3000; y <= 3000; y += 500)
  {
    chart.soundings.push_back({{4000, y}, 20.0, SoundingRole::Cartographic});
  }
  const WaterCompartmentSet set = detectChecked(chart);
  const WaterCompartment *estuary = longest(reaches(set));
  REQUIRE(estuary != nullptr);
  CHECK(covers(*estuary, {50, 0}));
  CHECK(covers(*estuary, {1400, 0}));
  CHECK(estuary->minWidthM < 150.0);
  CHECK(estuary->maxWidthM > 550.0 && estuary->maxWidthM < 1100.0);
  for (const Point p : estuary->boundary)
  {
    CHECK(p.y >= -700 && p.y <= 700);
  }
}

LL_TEST(water_reach_coasts_across_open_sea_are_unrelated)
{
  SparseChart chart;
  addCoast(chart, polyline({{0, 1500}, {1200, 1620}, {3000, 1500}}, 50), kFar);
  addCoast(chart, polyline({{0, -1500}, {1500, -1400}, {3000, -1500}}, 50), -kFar);
  CHECK(reaches(detectChecked(chart)).empty());
}

LL_TEST(water_reach_single_open_coast_has_none)
{
  for (const std::int64_t bend : {0, 100, 300})
  {
    SparseChart chart;
    addCoast(chart, polyline({{0, 500}, {1000, 500 + bend}, {2000, 500 + bend}, {3000, 500}}, 50), kFar);
    chart.soundings.push_back({{1500, -500}, 12.0, SoundingRole::Cartographic});
    CHECK(reaches(detectChecked(chart)).empty());
  }
}

LL_TEST(water_reach_coast_passing_a_rock_is_not_a_channel)
{
  SparseChart chart;
  addCoast(chart, polyline({{0, 300}, {3000, 300}}, 50), kFar);
  addIsland(chart, {{1480, 0}, {1520, 0}, {1520, 40}, {1480, 40}}, 40);
  CHECK(reaches(detectChecked(chart)).empty());
}

LL_TEST(water_reach_does_not_depend_on_how_the_coasts_are_listed)
{
  const SparseChart chart = forkChart();
  SparseChart shuffled = chart;
  std::reverse(shuffled.walls.begin(), shuffled.walls.end());
  std::reverse(shuffled.land.begin(), shuffled.land.end());
  for (Wall &wall : shuffled.walls)
  {
    std::reverse(wall.line.begin(), wall.line.end());
  }
  const WaterCompartmentSet a = detectChecked(chart);
  const WaterCompartmentSet b = detectChecked(shuffled);
  REQUIRE(reaches(a).size() == 3 && reaches(b).size() == 3);
  for (const WaterCompartment *r : reaches(a))
  {
    const std::vector<const WaterCompartment *> others = reaches(b);
    CHECK(std::any_of(others.begin(), others.end(),
                      [&](const WaterCompartment *o) { return o->boundary == r->boundary; }));
  }
}

LL_TEST(water_reach_notch_in_the_chart_limits_is_not_a_channel)
{
  SparseChart chart = riverChart(50);
  const std::vector<Point> elsewhere{{5000, -400}, {8000, -400}, {8000, 400}, {5000, 400}, {5000, -400}};
  chart.depare.push_back({0.0, 5.0, lineSegments(elsewhere)});
  // Without a depth area over it the river is still known by its two coasts.
  CHECK(reaches(detectChecked(chart)).size() == 1);
  // The same gap between two land areas without a coastline is only the limit of the chart.
  chart.walls.clear();
  chart.contours.push_back({10.0, lineSegments(polyline({{5000, 0}, {8000, 0}}, 50))}); // keeps a link length
  const WaterCompartmentSet limits = detectChecked(chart);
  CHECK(reaches(limits).empty());
  CHECK(limits.unchartedReaches > 0);
  // A depth area over it makes it water again.
  chart.depare[0].boundary = lineSegments({{-10, -400}, {3010, -400}, {3010, 400}, {-10, 400}, {-10, -400}});
  CHECK(reaches(detectChecked(chart)).size() == 1);
}

LL_TEST(water_reach_gate_scene_has_a_river_with_an_island_and_two_arms)
{
  const SparseChart chart =
      readChart(std::string(LEADLINE_FIXTURES_DIR) + "/synthetic/regions/river_island_fork.chart");
  const WaterCompartmentSet set = detectChecked(chart);
  // The river, its two arms, and the two passages beside the island inside the river.
  REQUIRE(set.compartments.size() == 5);
  const auto river = std::find_if(set.compartments.begin(), set.compartments.end(),
                                  [](const WaterCompartment &c) { return covers(c, {200, 1000}); });
  REQUIRE(river != set.compartments.end());
  CHECK(river->holes.size() == 1);
  CHECK(river->children.size() == 2);
  for (const WaterCompartment &c : set.compartments)
  {
    CHECK(c.mechanism == CompartmentMechanism::OppositeShores);
    CHECK(c.parent >= 0 || c.adjacent.size() == 2);
    CHECK(c.parent < 0 || (c.parent == river->id && c.adjacent.size() == 1));
    CHECK(c.holes.empty() || c.id == river->id);
  }
}

LL_TEST(water_reach_open_end_crosses_the_channel)
{
  // A river 100 wide leaves the coast between two capes; one coast then runs on alone for 5000. The last
  // triangle reaches its far vertex, but a chord along the bank is not the end of the river.
  SparseChart chart;
  addCoast(chart, polyline({{0, 50}, {2000, 50}}, 50), kFar);
  std::vector<Point> south = polyline({{0, -50}, {2000, -50}}, 50);
  south.push_back({7000, -50});
  addCoast(chart, south, -kFar);
  const WaterCompartmentSet set = detectChecked(chart);
  const WaterCompartment *river = longest(reaches(set));
  REQUIRE(river != nullptr);
  CHECK(river->lengthM > 1900.0 && river->lengthM < 2100.0);
  REQUIRE(river->closures.size() == 2);
  for (const CompartmentClosure &c : river->closures)
  {
    CHECK(dist(c.a.pos, c.b.pos) < 150.0);
  }
}

LL_TEST(water_reach_keeps_a_channel_with_piers_and_attached_land)
{
  // A pier from the north shore, a T-shaped one from the south, and a land area that touches the shore at a vertex.
  SparseChart chart = straitChart();
  chart.walls.push_back({{{1000, 300}, {1000, 150}}, WallType::Quay, 0.0});
  chart.walls.push_back({{{1500, -300}, {1500, -200}, {1450, -200}}, WallType::Quay, 0.0});
  chart.walls.push_back({{{1500, -200}, {1550, -200}}, WallType::Quay, 0.0});
  chart.land.push_back(LandArea{lineSegments({{2000, 300}, {1970, 220}, {2030, 220}, {2000, 300}})});
  const WaterCompartmentSet set = detectChecked(chart);
  CHECK(set.unusableReachRings == 0);
  const WaterCompartment *strait = longest(reaches(set));
  REQUIRE(strait != nullptr);
  CHECK(strait->lengthM > 2500.0);
  REQUIRE(strait->holes.size() == 1);
  CHECK(strait->holes[0].attached);
  CHECK(strait->barriers.size() == 3);
  CHECK(!strait->divided);
}
