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
#include "geomorph/water_reach.h"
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

// Land between two arms: a coast around the tip, closed behind it where the chart ends.
void addWedge(SparseChart &chart, const std::vector<Point> &corners)
{
  const std::vector<Point> spur = polyline(corners, 40);
  chart.walls.push_back({spur, WallType::Coastline, 0.0});
  std::vector<Point> ring = spur;
  ring.push_back(ring.front());
  chart.land.push_back(LandArea{lineSegments(ring)});
}

// A stem 200 wide that divides at x = 1000 around a wedge of land into two arms 150 wide.
SparseChart forkChart(std::int64_t tip = 1140)
{
  SparseChart chart;
  addCoast(chart, polyline({{0, 100}, {1000, 100}, {2500, 850}}, 40), kFar);
  addCoast(chart, polyline({{0, -100}, {1000, -100}, {2500, -850}}, 40), -kFar);
  addWedge(chart, {{2500, 680}, {tip, 0}, {2500, -680}});
  return chart;
}

const WaterCompartment *reachAt(const WaterCompartmentSet &set, Point p)
{
  const WaterCompartment *best = nullptr; // the smallest one, so that a passage goes before the strait around it
  for (const WaterCompartment *r : reaches(set))
  {
    best = covers(*r, p) && (best == nullptr || r->areaM2 < best->areaM2) ? r : best;
  }
  return best;
}

// The junction at which exactly these compartments end.
const WaterJunction *junctionOf(const WaterCompartmentSet &set, std::vector<int> ids)
{
  std::sort(ids.begin(), ids.end());
  for (const WaterJunction &j : set.junctions)
  {
    std::vector<int> met;
    for (const JunctionEnd &e : j.ends)
    {
      if (e.closure >= 0)
      {
        met.push_back(e.compartment);
      }
    }
    std::sort(met.begin(), met.end());
    if (met == ids)
    {
      return &j;
    }
  }
  return nullptr;
}

// Stem, two arms and the water between them, for a fork whose parts lie around the given points.
void checkFork(const SparseChart &chart, const std::vector<Point> &parts)
{
  const WaterCompartmentSet set = detectChecked(chart);
  std::vector<int> ids;
  for (const Point p : parts)
  {
    const WaterCompartment *r = reachAt(set, p);
    REQUIRE(r != nullptr);
    ids.push_back(r->id);
  }
  const WaterJunction *fork = junctionOf(set, ids);
  REQUIRE(fork != nullptr);
  CHECK(fork->ends.size() == ids.size());
  CHECK(fork->areaM2 > 0.0);
  // The reaches do not overlap each other or the junction.
  for (const int id : ids)
  {
    const WaterCompartment &r = set.compartments[static_cast<std::size_t>(id)];
    for (const int other : ids)
    {
      const RingRegion region(set.compartments[static_cast<std::size_t>(other)].boundary);
      for (std::size_t i = 0; i < r.boundary.size() && other != id; ++i)
      {
        CHECK(!region.entered(r.boundary[i], r.boundary[(i + 1) % r.boundary.size()]));
      }
    }
  }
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
    CHECK(river.closures[0].role == ClosureRole::OpenEnd && river.closures[1].role == ClosureRole::OpenEnd);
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
  // At both tips of the island the two passages meet the strait, which runs on through the junction.
  int tips = 0;
  for (const WaterJunction &j : set.junctions)
  {
    const auto through = std::count_if(j.ends.begin(), j.ends.end(), [&](const JunctionEnd &e)
                                       { return e.compartment == strait->id && e.closure < 0; });
    tips += through == 1 && j.ends.size() == 3 ? 1 : 0;
  }
  CHECK(tips == 2);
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

LL_TEST(water_reach_ends_at_a_fork_share_one_junction)
{
  // The apex between the coast corners, before them and behind them.
  for (const std::int64_t tip : {1000, 1140, 1200})
  {
    checkFork(forkChart(tip), {{500, 0}, {2000, 510}, {2000, -510}});
  }
}

LL_TEST(water_reach_asymmetric_fork_has_a_junction)
{
  // The stem runs on almost straight; an arm of 120 leaves it to the north.
  SparseChart chart;
  addCoast(chart, polyline({{0, 100}, {1000, 100}, {2200, 1300}}, 40), kFar);
  addCoast(chart, polyline({{0, -100}, {1200, -100}, {3000, -300}}, 40), -kFar);
  addWedge(chart, {{2370, 1300}, {1170, 100}, {3000, -120}});
  checkFork(chart, {{500, 0}, {1700, 720}, {2200, -110}});
}

LL_TEST(water_reach_fork_beside_an_island_has_a_junction)
{
  // An island in the stem close to the fork: the stem is the river with the island in it.
  SparseChart chart = forkChart();
  addIsland(chart, {{760, -20}, {840, -20}, {840, 20}, {760, 20}}, 40);
  checkFork(chart, {{300, 0}, {2000, 510}, {2000, -510}});
  // The same island inside an arm.
  chart = forkChart();
  addIsland(chart, {{1500, 250}, {1560, 280}, {1550, 300}, {1490, 270}}, 40);
  checkFork(chart, {{500, 0}, {2300, 660}, {2000, -510}});
}

LL_TEST(water_reach_junction_leaves_out_a_cove_behind_attached_land)
{
  // Land that touches the outer shore at one vertex right beside the junction.
  SparseChart chart = forkChart();
  chart.land.push_back(LandArea{lineSegments({{1000, 100}, {1010, 60}, {1040, 70}, {1000, 100}})});
  checkFork(chart, {{500, 0}, {2000, 510}, {2000, -510}});
}

LL_TEST(water_reach_two_forks_close_together_meet_in_junctions)
{
  // A second wedge divides the northern arm 160 wide, right behind the first fork or 900 further. In the first case
  // the piece between the forks is shorter than wide, and four ends meet in one junction.
  for (const bool close : {true, false})
  {
    const std::int64_t at = close ? 1130 : 2050;
    SparseChart chart;
    addCoast(chart, polyline({{0, 100}, {at, 100}, {3600, 1400}}, 40), kFar);
    addCoast(chart, polyline({{0, -100}, {1000, -100}, {3600, -1000}}, 40), -kFar);
    addWedge(chart, {{3600, 1250}, {at + 150, 60}, {3600, 330}});
    addWedge(chart, {{3600, 180}, {at + 100, -60}, {1130, -60}, {3600, -850}});
    const WaterCompartmentSet set = detectChecked(chart);
    const WaterCompartment *stem = reachAt(set, {500, 0});
    const WaterCompartment *south = reachAt(set, {2500, -550});
    const WaterCompartment *north = reachAt(set, {3590, 1316});
    const WaterCompartment *middle = reachAt(set, {3590, 253});
    REQUIRE(stem != nullptr && south != nullptr && north != nullptr && middle != nullptr);
    if (close)
    {
      CHECK(junctionOf(set, {stem->id, south->id, north->id, middle->id}) != nullptr);
      continue;
    }
    const WaterCompartment *between = reachAt(set, {1700, 20});
    REQUIRE(between != nullptr);
    CHECK(junctionOf(set, {stem->id, south->id, between->id}) != nullptr);
    CHECK(junctionOf(set, {between->id, north->id, middle->id}) != nullptr);
  }
}

LL_TEST(water_reach_every_closure_has_a_role)
{
  const WaterCompartmentSet set = detectChecked(forkChart());
  const WaterCompartment *stem = reachAt(set, {500, 0});
  REQUIRE(stem != nullptr && stem->closures.size() == 2);
  int atFork = 0;
  for (const CompartmentClosure &c : stem->closures)
  {
    const bool west = c.a.pos.x == 0 && c.b.pos.x == 0;
    CHECK(c.role == (west ? ClosureRole::OpenEnd : ClosureRole::Junction));
    CHECK((c.junction >= 0) == !west);
    atFork += west ? 0 : 1;
  }
  CHECK(atFork == 1);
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
  // The creek ends exactly at the side mouth, with no water between.
  const WaterCompartment *creek = reachAt(set, {1495, 400});
  REQUIRE(creek != nullptr);
  const WaterJunction *mouth = junctionOf(set, {river->id, creek->id});
  REQUIRE(mouth != nullptr);
  CHECK(mouth->boundary.empty());
  CHECK(river->closures[2].role == ClosureRole::SideMouth);
  CHECK(river->closures[2].junction == mouth->id);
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

LL_TEST(water_reach_cove_in_a_bank_names_its_reach)
{
  SparseChart chart;
  addCoast(chart, polyline({{0, 300}, {1400, 300}, {1420, 420}, {1580, 420}, {1600, 300}, {3000, 300}}, 40), kFar);
  addCoast(chart, polyline(kSouthStraight, 40), -kFar);
  const WaterCompartmentSet set = detectChecked(chart);
  const WaterCompartment *strait = longest(reaches(set));
  const auto cove = std::find_if(set.compartments.begin(), set.compartments.end(),
                                 [](const WaterCompartment &c) { return c.kind == WaterCompartmentKind::Embayment; });
  REQUIRE(strait != nullptr && cove != set.compartments.end());
  CHECK(cove->insideReach == strait->id);
  CHECK(cove->baysAround == 0);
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
    // The passages have the two sides of the island as banks; what lies off its square ends belongs to the junctions.
    CHECK(c.parent < 0 || (c.parent == river->id && c.adjacent.empty()));
    const auto meetsHere = [&](const WaterJunction &j)
    { return std::any_of(j.ends.begin(), j.ends.end(), [&](const JunctionEnd &e) { return e.compartment == c.id; }); };
    CHECK(c.parent < 0 || std::count_if(set.junctions.begin(), set.junctions.end(), meetsHere) == 2);
    CHECK(c.holes.empty() || c.id == river->id);
  }
}

// Half of the symmetries of the grid; with `flip` the other half.
Point turned(Point p, int quarters, bool flip)
{
  Point out{flip ? -p.x : p.x, p.y};
  for (int k = 0; k < quarters; ++k)
  {
    out = {-out.y, out.x};
  }
  return out;
}

SparseChart turnedChart(SparseChart chart, int quarters, bool flip)
{
  for (Wall &w : chart.walls)
  {
    std::transform(w.line.begin(), w.line.end(), w.line.begin(), [&](Point p) { return turned(p, quarters, flip); });
  }
  for (LandArea &l : chart.land)
  {
    std::transform(l.boundary.begin(), l.boundary.end(), l.boundary.begin(),
                   [&](const Segment &s) { return Segment{turned(s.a, quarters, flip), turned(s.b, quarters, flip)}; });
  }
  return chart;
}

LL_TEST(water_reach_blunt_island_splits_the_river_the_same_way_however_the_chart_is_turned)
{
  // The square end of the island and the two bank vertices abreast of it lie on one circle, so the triangulation may
  // draw either diagonal there. Neither passage may gain the triangle behind that diagonal.
  const SparseChart chart =
      readChart(std::string(LEADLINE_FIXTURES_DIR) + "/synthetic/regions/river_island_fork.chart");
  for (int k = 0; k < 8; ++k)
  {
    const bool flip = k >= 4;
    const WaterCompartmentSet set = detectChecked(turnedChart(chart, k % 4, flip));
    const WaterCompartment *north = reachAt(set, turned({650, 1060}, k % 4, flip));
    const WaterCompartment *south = reachAt(set, turned({650, 940}, k % 4, flip));
    REQUIRE(north != nullptr && south != nullptr && north != south);
    CHECK(std::abs(north->lengthM - south->lengthM) < 1e-6);
    CHECK(std::abs(north->widthM - 70.0) < 1e-6 && std::abs(south->widthM - 70.0) < 1e-6);
    CHECK(set.compartments.size() == 5 && set.junctions.size() == 3);
  }
}

LL_TEST(water_reach_creek_at_a_tie_is_a_side_mouth_however_the_chart_is_turned)
{
  // A creek 40 wide leaves a river 200 wide. Its corners and two vertices of the bank opposite lie on one circle.
  SparseChart chart;
  std::vector<Point> north = polyline({{0, 100}, {980, 100}}, 49);
  const std::vector<Point> creek = polyline({{980, 100}, {980, 700}, {1020, 700}, {1020, 100}}, 40);
  const std::vector<Point> rest = polyline({{1020, 100}, {2000, 100}}, 49);
  north.insert(north.end(), creek.begin() + 1, creek.end());
  north.insert(north.end(), rest.begin() + 1, rest.end());
  addCoast(chart, north, kFar);
  addCoast(chart, {{0, -100}, {500, -100}, {980, -100}, {1020, -100}, {1500, -100}, {2000, -100}}, -kFar);
  std::vector<double> lengths;
  for (int k = 0; k < 8; ++k)
  {
    const bool flip = k >= 4;
    const WaterCompartmentSet set = detectChecked(turnedChart(chart, k % 4, flip));
    const WaterCompartment *river = reachAt(set, turned({500, 0}, k % 4, flip));
    REQUIRE(river != nullptr);
    CHECK(river == reachAt(set, turned({1500, 0}, k % 4, flip)));
    lengths.push_back(river->lengthM);
    CHECK(lengths.back() > 1800.0 && std::abs(lengths.back() - lengths.front()) < 1e-6);
    CHECK(reachAt(set, turned({1000, 500}, k % 4, flip)) != nullptr);
  }
}

LL_TEST(water_reach_crossing_shores_are_reported_not_fatal)
{
  // A square of land without a coastline sticks out of the south bank: its outline crosses the bank twice.
  const std::vector<Point> square{{1420, -350}, {1530, -350}, {1530, -250}, {1420, -250}, {1420, -350}};
  for (const bool first : {false, true})
  {
    SparseChart chart = straitChart();
    chart.land.insert(first ? chart.land.begin() : chart.land.end(), LandArea{lineSegments(square)});
    const int index = first ? 0 : 2;
    const WaterCompartmentSet set = detectChecked(chart);
    REQUIRE(set.rejectedShores.size() == 1);
    CHECK(set.rejectedShores[0].source == CompartmentBoundarySource::LandArea);
    CHECK(set.rejectedShores[0].objectIndex == index);
    CHECK(set.rejectedShores[0].crossesObject >= 0 && set.rejectedShores[0].crossesObject != index);
    // The strait is found from its two coasts, and the square is reported in it.
    const WaterCompartment *strait = longest(reaches(set));
    REQUIRE(strait != nullptr);
    CHECK(strait->lengthM > 2900.0);
    CHECK(std::any_of(strait->barriers.begin(), strait->barriers.end(), [&](const CompartmentBarrier &b)
                      { return b.part.source == CompartmentBoundarySource::LandArea && b.part.objectIndex == index; }));
  }
}

LL_TEST(water_reach_shore_that_crosses_itself_is_left_out)
{
  SparseChart chart = straitChart();
  const std::vector<Point> bow{{1400, 0}, {1500, 100}, {1500, 0}, {1400, 100}, {1400, 0}};
  chart.land.push_back(LandArea{lineSegments(bow)});
  const WaterCompartmentSet set = detectChecked(chart);
  REQUIRE(set.rejectedShores.size() == 1);
  CHECK(set.rejectedShores[0].objectIndex == 2 && set.rejectedShores[0].crossesObject == 2);
  CHECK(longest(reaches(set)) != nullptr);
}

LL_TEST(water_reach_default_rules_read_the_shore_with_all_islands)
{
  // Without a first island scale there is one reading, of the shore as charted: two passages beside the island.
  std::vector<ShoreEdge> shore;
  const auto addRing = [&](const std::vector<Point> &ring, int land)
  {
    for (std::size_t i = 0; i < ring.size(); ++i)
    {
      shore.push_back({ring[i], ring[(i + 1) % ring.size()], true, land});
    }
  };
  addRing({{0, 300}, {1000, 300}, {2000, 300}, {3000, 300}, {3000, 900}, {0, 900}}, 0);
  addRing({{0, -900}, {3000, -900}, {3000, -300}, {2000, -300}, {1000, -300}, {0, -300}}, 1);
  const ChartQueries anywhere{[](Point, Point) { return true; }, [](Point, Point, Point) { return true; }};
  CHECK(findWaterReaches(shore, {}, {}, anywhere).reaches.size() == 1);
  addRing({{1000, -50}, {2000, -50}, {2000, 50}, {1000, 50}}, 2);
  const WaterReachSet beside = findWaterReaches(shore, {}, {}, anywhere);
  CHECK(std::count_if(beside.reaches.begin(), beside.reaches.end(),
                      [](const WaterReach &r) { return r.minWidthM == 250.0; }) == 2);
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

// Land on the left of `coast`, closed behind it over the given corners.
void addCoastWith(SparseChart &chart, const std::vector<Point> &coast, const std::vector<Point> &behind)
{
  chart.walls.push_back({coast, WallType::Coastline, 0.0});
  std::vector<Point> ring = coast;
  ring.insert(ring.end(), behind.begin(), behind.end());
  ring.push_back(ring.front());
  chart.land.push_back(LandArea{lineSegments(ring)});
}

LL_TEST(water_reach_river_ends_at_the_cape_where_one_bank_turns_away)
{
  // A river 100 wide. The north coast turns away at a cape at x = 2000, the south coast runs straight on for 4000.
  // Chords from the cape swing down that coast; only the shortest crosses the river, whatever the links are.
  for (const double link : {25.0, 50.0, 200.0})
  {
    SparseChart chart;
    addCoastWith(chart, polyline({{0, 50}, {2000, 50}, {1900, 3000}}, link), {{0, 3000}});
    addCoast(chart, polyline({{0, -50}, {6000, -50}}, link), -kFar);
    const WaterCompartmentSet set = detectChecked(chart);
    const WaterCompartment *river = longest(reaches(set));
    REQUIRE(river != nullptr);
    CHECK(river->lengthM > 1900.0 && river->lengthM < 2150.0);
    CHECK(covers(*river, {1900, 0}));
    CHECK(!covers(*river, {2000 + 2 * static_cast<std::int64_t>(link) + 100, -40}));
  }
}

LL_TEST(water_reach_funnel_ends_where_its_shorter_bank_ends)
{
  // The banks open by 60 degrees from x = 1000. The north bank ends at a cape after 800, the south bank goes on for
  // 2500 as an open coast. The funnel belongs to the river as far as both banks accompany it.
  SparseChart chart;
  addCoastWith(chart, polyline({{0, 150}, {1000, 150}, {1693, 550}, {1600, 3000}}, 40), {{0, 3000}});
  addCoastWith(chart, polyline({{0, -150}, {1000, -150}, {3165, -1400}}, 40), {{3165, -3000}, {0, -3000}});
  const WaterCompartmentSet set = detectChecked(chart);
  const WaterCompartment *river = longest(reaches(set));
  REQUIRE(river != nullptr);
  CHECK(covers(*river, {1500, 0}));
  for (const Point p : river->boundary)
  {
    CHECK(p.x < 1900); // as far along the south bank as the cape is along the north bank, give or take a few links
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
