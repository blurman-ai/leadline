#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "compartment_checks.h"
#include "geomorph/embayment.h"
#include "geomorph/ring_topology.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

SparseChart fixtureChart(const std::string &relative)
{
  return readChart(std::string(LEADLINE_FIXTURES_DIR) + "/" + relative);
}

SparseChart regionChart(const std::string &name) { return fixtureChart("synthetic/regions/" + name); }

// Coast from x=0 to x=1000 with land to the north of it.
SparseChart northLandChart(const std::vector<Point> &coast)
{
  SparseChart chart;
  chart.walls.push_back({coast, WallType::Coastline, 0.0});
  std::vector<Point> ring{{0, 1400}, {1000, 1400}};
  ring.insert(ring.end(), coast.rbegin(), coast.rend());
  ring.push_back(ring.front());
  chart.land.push_back(LandArea{lineSegments(ring)});
  return chart;
}

void addContour(SparseChart &chart, double level, const std::vector<Point> &line)
{
  chart.contours.push_back({level, lineSegments(line)});
}

void addSounding(SparseChart &chart, Point p, double depth)
{
  chart.soundings.push_back({p, depth, SoundingRole::Cartographic});
}

std::vector<Point> northLine(std::int64_t x)
{
  std::vector<Point> out;
  for (std::int64_t y = 100; y <= 1100; y += 100)
  {
    out.push_back({x, y});
  }
  return out;
}

// Two 10 m isobaths that run from one edge of the charted extent to the other.
SparseChart parallelIsobaths()
{
  SparseChart chart;
  addContour(chart, 10.0, northLine(100));
  addContour(chart, 10.0, northLine(160));
  return chart;
}

void addStripDepare(SparseChart &chart, std::int64_t x0, std::int64_t x1, std::pair<double, double> range)
{
  std::vector<Point> ring = northLine(x0);
  const std::vector<Point> right = northLine(x1);
  ring.insert(ring.end(), right.rbegin(), right.rend());
  ring.push_back(ring.front());
  chart.depare.push_back({range.first, range.second, lineSegments(ring)});
}

bool hasPoint(const std::vector<Point> &points, Point p)
{
  return std::find(points.begin(), points.end(), p) != points.end();
}

const WaterCompartment *byMouth(const WaterCompartmentSet &set, Point p, Point q)
{
  for (const WaterCompartment &c : set.compartments)
  {
    if (c.closures.size() == 1 && ((c.closures[0].a.pos == p && c.closures[0].b.pos == q) ||
                                   (c.closures[0].a.pos == q && c.closures[0].b.pos == p)))
    {
      return &c;
    }
  }
  return nullptr;
}

std::string exported(const WaterCompartmentSet &set)
{
  std::ostringstream out;
  writeWaterCompartments(out, set);
  return out.str();
}

// Split every side into links of about 50 m; the corner coordinates divide evenly.
std::vector<Point> densified(const std::vector<Point> &corners, std::int64_t links)
{
  std::vector<Point> out;
  for (std::size_t i = 0; i < corners.size(); ++i)
  {
    const Point a = corners[i];
    const Point b = corners[(i + 1) % corners.size()];
    for (std::int64_t k = 0; k < links; ++k)
    {
      out.push_back({a.x + (b.x - a.x) * k / links, a.y + (b.y - a.y) * k / links});
    }
  }
  return out;
}

const std::vector<Point> &islandCoast()
{
  // A square island with one deep notch in its eastern side; clockwise, so the water is on the left.
  static const std::vector<Point> coast =
      densified({{0, 0}, {0, 1000}, {1000, 1000}, {1000, 660}, {600, 500}, {1000, 340}, {1000, 0}}, 8);
  return coast;
}

SparseChart islandChart(std::size_t firstVertex, bool reversed)
{
  std::vector<Point> line = islandCoast();
  std::rotate(line.begin(), line.begin() + static_cast<std::ptrdiff_t>(firstVertex), line.end());
  line.push_back(line.front());
  if (reversed)
  {
    std::reverse(line.begin(), line.end());
  }
  SparseChart chart;
  chart.walls.push_back({line, WallType::Coastline, 0.0});
  chart.land.push_back(LandArea{lineSegments(line)});
  return chart;
}

} // namespace

LL_TEST(embayment_finds_the_evidence_empty_bay_between_its_corners)
{
  const WaterCompartmentSet result = detectChecked(regionChart("evidence_empty_bay.chart"));
  REQUIRE(result.compartments.size() == 1);
  const WaterCompartment &bay = result.compartments.front();
  CHECK(byMouth(result, {200, 500}, {800, 500}) == &bay);
  CHECK(bay.kind == WaterCompartmentKind::Embayment);
  CHECK(bay.evidence == CompartmentEvidence::EvidenceEmpty);
  REQUIRE(bay.headPoints.size() == 1);
  CHECK(bay.headPoints.front().pos == (Point{500, 760}));
  CHECK(bay.closures.front().role == ClosureRole::Mouth);
  CHECK(bay.widthM == 600.0);
  CHECK(bay.indentDepthM == 260.0);
  CHECK(bay.areaM2 == 86000.0); // trapezoids 100*(80/2 + 150 + 240) on each side of the axis
}

LL_TEST(embayment_does_not_depend_on_how_the_coast_was_digitized)
{
  SparseChart chart = regionChart("evidence_empty_bay.chart");
  const WaterCompartmentSet forward = detectChecked(chart);
  std::reverse(chart.walls[0].line.begin(), chart.walls[0].line.end());
  const WaterCompartmentSet backward = detectChecked(chart);
  REQUIRE(forward.compartments.size() == 1 && backward.compartments.size() == 1);
  CHECK(forward.compartments[0].boundary == backward.compartments[0].boundary);
  CHECK(forward.compartments[0].headPoints[0].pos == backward.compartments[0].headPoints[0].pos);
  CHECK(forward.compartments[0].boundarySegments[0].reversed != backward.compartments[0].boundarySegments[0].reversed);
}

LL_TEST(embayment_does_not_depend_on_the_density_of_the_vertices)
{
  // The same trapezoid bay with every side, or only its back, split into equal links.
  const std::vector<Point> corners{{0, 500}, {100, 500}, {200, 800}, {800, 800}, {900, 500}, {1000, 500}};
  for (const std::int64_t links : {1, 2, 5, 20, 100})
  {
    for (const bool onlyBack : {false, true})
    {
      std::vector<Point> coast;
      for (std::size_t i = 0; i + 1 < corners.size(); ++i)
      {
        const std::int64_t n = onlyBack && i != 2 ? 1 : links;
        for (std::int64_t k = 0; k < n; ++k)
        {
          coast.push_back({corners[i].x + (corners[i + 1].x - corners[i].x) * k / n,
                           corners[i].y + (corners[i + 1].y - corners[i].y) * k / n});
        }
      }
      coast.push_back(corners.back());
      const WaterCompartmentSet result = detectChecked(northLandChart(coast));
      const WaterCompartment *bay = byMouth(result, {100, 500}, {900, 500});
      CHECK(result.compartments.size() == 1);
      REQUIRE(bay != nullptr);
      CHECK(bay->indentDepthM == 300.0);
      CHECK(bay->areaM2 == 210000.0);
      CHECK(bay->strength == CompartmentStrength::Marked);
    }
  }
}

LL_TEST(embayment_small_bay_in_a_long_coast_is_found_at_any_density)
{
  // Bays of very different size on one coast; the straight parts are digitized with ever longer links.
  for (const std::int64_t link : {50, 200, 1000, 5000})
  {
    std::vector<Point> coast;
    const auto straightTo = [&](std::int64_t from, std::int64_t to)
    {
      for (std::int64_t x = from; x < to; x += link)
      {
        coast.push_back({x, 500});
      }
      coast.push_back({to, 500});
    };
    straightTo(0, 5000);
    coast.insert(coast.end(), {{5050, 700}, {5250, 700}});
    straightTo(5300, 10300);
    coast.insert(coast.end(), {{11000, 3000}, {15000, 3000}});
    straightTo(16000, 21000);
    SparseChart chart;
    chart.walls.push_back({coast, WallType::Coastline, 0.0});
    std::vector<Point> ring = coast;
    ring.insert(ring.end(), {{21000, 9000}, {0, 9000}, {0, 500}});
    chart.land.push_back(LandArea{lineSegments(ring)});
    const WaterCompartmentSet result = detectChecked(chart);
    CHECK(result.compartments.size() == 2);
    CHECK(byMouth(result, {5000, 500}, {5300, 500}) != nullptr);
    CHECK(byMouth(result, {10300, 500}, {16000, 500}) != nullptr);
  }
}

LL_TEST(embayment_round_bay_keeps_its_class_at_any_density)
{
  // Parabolas behind a mouth 1200 wide. Their sides start with the slope 4 * depth / width, so at a depth of 300
  // the tangents turn by 2 * 45 degrees between the very ends and by less over any window: a bend. At 450 they
  // turn by 2 * 56 degrees, 103 over windows of 300. The links are 25 to 200 long.
  for (const auto &[depth, strength] : {std::pair{450.0, CompartmentStrength::Marked},
                                        {300.0, CompartmentStrength::Weak},
                                        {180.0, CompartmentStrength::Weak}})
  {
    for (const std::int64_t link : {25, 50, 100, 200})
    {
      std::vector<Point> coast;
      for (std::int64_t x = 0; x <= 2000; x += link)
      {
        const double u = static_cast<double>(x - 1000) / 600.0;
        coast.push_back({x, 500 + (std::abs(u) < 1.0 ? std::lround(depth * (1.0 - u * u)) : 0)});
      }
      std::vector<Point> ring = coast;
      ring.insert(ring.end(), {{2000, 3000}, {0, 3000}, {0, 500}});
      SparseChart chart;
      chart.walls.push_back({coast, WallType::Coastline, 0.0});
      chart.land.push_back(LandArea{lineSegments(ring)});
      const WaterCompartmentSet result = detectChecked(chart);
      const WaterCompartment *bay = byMouth(result, {400, 500}, {1600, 500});
      CHECK(result.compartments.size() == 1);
      REQUIRE(bay != nullptr);
      CHECK(bay->strength == strength);
    }
  }
}

LL_TEST(embayment_flat_bay_head_is_represented_by_its_middle)
{
  const WaterCompartmentSet result = detectChecked(northLandChart({{0, 500},
                                                                   {100, 500},
                                                                   {200, 500},
                                                                   {300, 500},
                                                                   {300, 600},
                                                                   {300, 700},
                                                                   {400, 700},
                                                                   {500, 700},
                                                                   {600, 700},
                                                                   {700, 700},
                                                                   {700, 600},
                                                                   {700, 500},
                                                                   {800, 500},
                                                                   {900, 500},
                                                                   {1000, 500}}));
  const WaterCompartment *dock = byMouth(result, {300, 500}, {700, 500});
  REQUIRE(dock != nullptr);
  REQUIRE(dock->headPoints.size() == 1);
  CHECK(dock->headPoints.front().pos == (Point{500, 700}));
}

LL_TEST(embayment_rejects_straight_and_gently_bending_coast)
{
  CHECK(detectChecked(northLandChart({{0, 500}, {200, 500}, {400, 500}, {600, 500}, {800, 500}, {1000, 500}}))
            .compartments.empty());
  // One bend of the whole coast, and a landward convex coast: neither has a second headland.
  CHECK(detectChecked(northLandChart({{0, 500}, {200, 500}, {400, 520}, {600, 560}, {800, 620}, {1000, 700}}))
            .compartments.empty());
  CHECK(detectChecked(northLandChart({{0, 700}, {200, 560}, {400, 500}, {600, 500}, {800, 560}, {1000, 700}}))
            .compartments.empty());
}

LL_TEST(embayment_gentle_bend_is_weak_and_a_wide_bay_with_real_sides_is_not)
{
  // One mouth 1200 wide in a straight coast, several shapes behind it. A flat arc is a bend of the coast; the
  // same depth with steep sides, or a deeper arc, is a bay. All of them stay in the output.
  const auto bayBehindMouth = [](const std::vector<Point> &shore)
  {
    std::vector<Point> coast;
    for (std::int64_t x = 0; x < 400; x += 50)
    {
      coast.push_back({x, 500});
    }
    coast.insert(coast.end(), shore.begin(), shore.end());
    for (std::int64_t x = 1650; x <= 2000; x += 50)
    {
      coast.push_back({x, 500});
    }
    SparseChart chart;
    chart.walls.push_back({coast, WallType::Coastline, 0.0});
    std::vector<Point> ring = coast;
    ring.push_back({2000, 3000});
    ring.push_back({0, 3000});
    ring.push_back(ring.front());
    chart.land.push_back(LandArea{lineSegments(ring)});
    const WaterCompartmentSet set = detectChecked(chart);
    const WaterCompartment *bay = byMouth(set, {400, 500}, {1600, 500});
    CHECK(bay != nullptr);
    return bay != nullptr ? *bay : WaterCompartment{};
  };
  const auto arc = [](double depth)
  {
    std::vector<Point> out;
    for (std::int64_t x = 400; x <= 1600; x += 50)
    {
      const double u = static_cast<double>(x - 1000) / 600.0;
      out.push_back({x, 500 + std::lround(depth * (1.0 - u * u))});
    }
    return out;
  };
  const WaterCompartment bend = bayBehindMouth(arc(180.0));
  CHECK(bend.strength == CompartmentStrength::Weak);
  CHECK(bend.evidence == CompartmentEvidence::EvidenceEmpty);
  // The tangents at the mouth ends have the slope 4 * 180 / 1200 = 0.6, that is 31 degrees on either side.
  CHECK(bend.shoreTurnDeg > 45.0 && bend.shoreTurnDeg < 62.0);
  const WaterCompartment deeper = bayBehindMouth(arc(450.0));
  CHECK(deeper.strength == CompartmentStrength::Marked);
  std::vector<Point> steep{{400, 500}, {410, 560}, {420, 620}, {440, 670}};
  for (std::int64_t x = 490; x <= 1510; x += 51)
  {
    steep.push_back({x, 680});
  }
  steep.insert(steep.end(), {{1560, 670}, {1580, 620}, {1590, 560}, {1600, 500}});
  const WaterCompartment wide = bayBehindMouth(steep);
  CHECK(wide.strength == CompartmentStrength::Marked);
  CHECK(wide.indentDepthM == bend.indentDepthM); // the ratio of depth to width cannot tell these two apart
  CHECK(wide.widthM == bend.widthM);
}

LL_TEST(embayment_deepest_point_near_one_end_does_not_make_a_bay)
{
  // The coast steps back by 200 over 100 and returns over 700: it turns by 63.4 + 15.9 degrees at the one corner,
  // wherever that corner lies. A circle through the three points would turn by twice as much.
  SparseChart chart;
  const std::vector<Point> coast{{0, 500}, {400, 500}, {500, 700}, {1200, 500}, {2000, 500}};
  std::vector<Point> ring = coast;
  ring.insert(ring.end(), {{2000, 3000}, {0, 3000}, {0, 500}});
  chart.walls.push_back({coast, WallType::Coastline, 0.0});
  chart.land.push_back(LandArea{lineSegments(ring)});
  const WaterCompartmentSet result = detectChecked(chart);
  const WaterCompartment *bend = byMouth(result, {400, 500}, {1200, 500});
  REQUIRE(bend != nullptr);
  CHECK(bend->strength == CompartmentStrength::Weak);
  CHECK(bend->shoreTurnDeg > 79.3 && bend->shoreTurnDeg < 79.5);
}

LL_TEST(embayment_step_in_a_straight_coast_does_not_make_a_bay)
{
  // A bend 60 deep over 1200 with a square step of 60 in the middle of its back. The step has sides at right
  // angles to the coast, but they are far shorter than a side of a bay with this mouth.
  const std::vector<Point> coast{{0, 500},    {400, 500},  {600, 560},  {980, 560},  {980, 620},
                                 {1040, 620}, {1040, 560}, {1400, 560}, {1600, 500}, {2000, 500}};
  std::vector<Point> ring = coast;
  ring.insert(ring.end(), {{2000, 3000}, {0, 3000}, {0, 500}});
  SparseChart chart;
  chart.walls.push_back({coast, WallType::Coastline, 0.0});
  chart.land.push_back(LandArea{lineSegments(ring)});
  const WaterCompartmentSet result = detectChecked(chart);
  const WaterCompartment *bend = byMouth(result, {400, 500}, {1600, 500});
  const WaterCompartment *step = byMouth(result, {980, 560}, {1040, 560});
  REQUIRE(bend != nullptr && step != nullptr);
  CHECK(bend->strength == CompartmentStrength::Weak);
  CHECK(step->strength == CompartmentStrength::Marked);
  // Around the step lie the bend and the part of it from (400, 500) to the far corner of the step.
  CHECK(step->baysAround == 2 && step->widthShare == 60.0 / std::hypot(640.0, 60.0));
}

LL_TEST(embayment_narrow_inlet_in_a_gentle_bend_does_not_mark_the_bend)
{
  // The same bend, 60 deep over 1200, with an inlet 60 wide and 400 deep. Its walls are longer than the shortest
  // side of the bend (a quarter of 1200), but 60 of water is no room for a side of the bend: the inlet is a bay
  // of its own, and the bend around it is what it is without the inlet.
  const std::vector<Point> coast{{0, 500},    {400, 500},  {600, 560},  {980, 560},  {980, 960},
                                 {1040, 960}, {1040, 560}, {1400, 560}, {1600, 500}, {2000, 500}};
  std::vector<Point> ring = coast;
  ring.insert(ring.end(), {{2000, 3000}, {0, 3000}, {0, 500}});
  SparseChart chart;
  chart.walls.push_back({coast, WallType::Coastline, 0.0});
  chart.land.push_back(LandArea{lineSegments(ring)});
  const WaterCompartmentSet result = detectChecked(chart);
  const WaterCompartment *bend = byMouth(result, {400, 500}, {1600, 500});
  const WaterCompartment *inlet = byMouth(result, {980, 560}, {1040, 560});
  REQUIRE(bend != nullptr && inlet != nullptr);
  CHECK(bend->strength == CompartmentStrength::Weak);
  // The window of 300 takes in the slope, hypot(200, 60) = 208.8 long, and 91.2 of the straight back:
  // twice atan(60 / (200 + 91.2)).
  CHECK(bend->shoreTurnDeg > 23.2 && bend->shoreTurnDeg < 23.4);
  CHECK(inlet->strength == CompartmentStrength::Marked);
}

LL_TEST(embayment_detail_limits_the_depth_of_a_bay_not_its_width)
{
  // One detail is 5 here. An inlet 2 wide and 100 deep is water that the chart shows; a dent 100 wide and 4 deep is
  // below what the chart is drawn for.
  const SparseChart inlet = northLandChart({{0, 500}, {499, 500}, {499, 600}, {501, 600}, {501, 500}, {1000, 500}});
  WaterCompartmentParams params;
  params.detailsPerExtent *= detectWaterCompartments(inlet).detailM / 5.0;
  const WaterCompartmentSet found = detectWaterCompartments(inlet, params);
  REQUIRE(found.compartments.size() == 1);
  CHECK(std::abs(found.detailM - 5.0) < 1e-9);
  CHECK(found.compartments[0].widthM == 2.0 && found.compartments[0].strength == CompartmentStrength::Marked);
  const SparseChart dent = northLandChart({{0, 500}, {450, 500}, {450, 504}, {550, 504}, {550, 500}, {1000, 500}});
  CHECK(detectWaterCompartments(dent, params).compartments.empty());
}

LL_TEST(embayment_detail_follows_the_extent_and_can_be_held)
{
  // A notch 6 deep counts on a chart of extent 1345 (detail 1.3). On a sheet ten times as large it does not (detail
  // over 13), unless the caller keeps the detail of the smaller chart.
  SparseChart chart = northLandChart({{0, 500}, {450, 500}, {450, 506}, {460, 506}, {460, 500}, {1000, 500}});
  const WaterCompartmentSet small = detectWaterCompartments(chart);
  REQUIRE(small.compartments.size() == 1);
  addSounding(chart, {9000, -9000}, 20.0);
  const WaterCompartmentSet padded = detectWaterCompartments(chart);
  CHECK(padded.compartments.empty());
  WaterCompartmentParams held;
  held.detailsPerExtent *= padded.detailM / small.detailM;
  const WaterCompartmentSet same = detectWaterCompartments(chart, held);
  CHECK(std::abs(same.detailM - small.detailM) < 1e-9);
  REQUIRE(same.compartments.size() == 1);
  CHECK(same.compartments[0].boundary == small.compartments[0].boundary);
}

LL_TEST(embayment_target_bay_is_marked)
{
  const WaterCompartmentSet result = detectChecked(regionChart("evidence_empty_bay.chart"));
  REQUIRE(result.compartments.size() == 1);
  CHECK(result.compartments[0].strength == CompartmentStrength::Marked);
}

LL_TEST(embayment_evidence_class_follows_what_lies_inside)
{
  SparseChart chart = regionChart("evidence_empty_bay.chart");
  addSounding(chart, {500, 300}, 9.0);
  addContour(chart, 10.0, {{100, 200}, {900, 200}});
  REQUIRE(detectChecked(chart).compartments.size() == 1);
  CHECK(detectChecked(chart).compartments[0].evidence == CompartmentEvidence::EvidenceEmpty);
  SparseChart sounded = chart;
  addSounding(sounded, {500, 550}, 4.0);
  CHECK(detectChecked(sounded).compartments[0].evidence == CompartmentEvidence::SoundingsOnly);
  // One charted link from shore to shore: both endpoints are on the boundary, the line is not.
  addContour(chart, 2.0, {{300, 580}, {700, 580}});
  CHECK(detectChecked(chart).compartments[0].evidence == CompartmentEvidence::ContourEvidence);
}

LL_TEST(embayment_reports_each_island_once)
{
  SparseChart chart = regionChart("evidence_empty_bay.chart");
  const std::vector<Point> island{{470, 530}, {530, 530}, {530, 600}, {470, 600}, {470, 530}};
  LandArea withLake{lineSegments(island)};
  const std::vector<Segment> lake = lineSegments({{490, 550}, {510, 550}, {500, 570}, {490, 550}});
  withLake.boundary.insert(withLake.boundary.end(), lake.begin(), lake.end());
  chart.land.push_back(withLake);
  chart.walls.push_back({{island.rbegin(), island.rend()}, WallType::Coastline, 0.0}); // the same shore again
  chart.land.push_back(LandArea{lineSegments({{480, 300}, {520, 300}, {500, 340}, {480, 300}})}); // outside
  const WaterCompartmentSet result = detectChecked(chart);
  const WaterCompartment *bay = byMouth(result, {200, 500}, {800, 500});
  REQUIRE(bay != nullptr);
  REQUIRE(bay->holes.size() == 1);
  CHECK(bay->holes[0].source == CompartmentBoundarySource::LandArea);
  CHECK(bay->holes[0].ring.size() == 4);
  CHECK(hasPoint(bay->holes[0].ring, {530, 600}));
  CHECK(!bay->holes[0].attached);
  CHECK(bay->areaM2 == 86000.0 - 60.0 * 70.0); // water only
}

LL_TEST(embayment_mouth_never_touches_an_island)
{
  SparseChart across = regionChart("evidence_empty_bay.chart");
  across.land.push_back(LandArea{lineSegments({{480, 480}, {520, 480}, {520, 520}, {480, 520}, {480, 480}})});
  CHECK(byMouth(detectChecked(across), {200, 500}, {800, 500}) == nullptr);
  SparseChart atVertex = regionChart("evidence_empty_bay.chart");
  atVertex.land.push_back(LandArea{lineSegments({{480, 500}, {500, 480}, {520, 500}, {500, 520}, {480, 500}})});
  CHECK(byMouth(detectChecked(atVertex), {200, 500}, {800, 500}) == nullptr);
}

LL_TEST(embayment_keeps_a_bay_with_land_attached_to_its_shore)
{
  SparseChart chart = regionChart("evidence_empty_bay.chart");
  chart.land.push_back(LandArea{lineSegments({{500, 760}, {480, 650}, {520, 650}, {500, 760}})});
  const WaterCompartmentSet result = detectChecked(chart);
  const WaterCompartment *bay = byMouth(result, {200, 500}, {800, 500});
  REQUIRE(bay != nullptr);
  REQUIRE(bay->holes.size() == 1);
  CHECK(bay->holes[0].attached);
  CHECK(bay->barriers.empty());
  CHECK(!bay->divided); // it touches the shore in one place
  CHECK(bay->areaM2 == 86000.0 - 2200.0);
}

LL_TEST(embayment_keeps_a_bay_with_a_pier)
{
  // A free-standing pier, one that starts at a shore vertex, and one from shore to shore.
  const auto withPier = [](const std::vector<Point> &pier)
  {
    SparseChart chart = regionChart("evidence_empty_bay.chart");
    chart.walls.push_back({pier, WallType::Quay, 0.0});
    const WaterCompartmentSet result = detectChecked(chart);
    const WaterCompartment *bay = byMouth(result, {200, 500}, {800, 500});
    REQUIRE(bay != nullptr);
    CHECK(bay->holes.empty());
    REQUIRE(bay->barriers.size() == 1);
    CHECK(bay->barriers[0].part.source == CompartmentBoundarySource::QuayWall);
    CHECK(bay->barriers[0].part.objectIndex == 1);
    CHECK(bay->barriers[0].line == pier);
    CHECK(bay->headPoints[0].pos == (Point{500, 760}));
    CHECK(bay->divided == (pier.size() == 3));
  };
  withPier({{500, 550}, {500, 650}});
  withPier({{500, 760}, {500, 650}});
  withPier({{400, 720}, {500, 640}, {600, 720}});
}

LL_TEST(embayment_gate_scene_shows_island_attached_land_and_pier)
{
  const WaterCompartmentSet result = detectChecked(regionChart("bay_island_pier.chart"));
  const WaterCompartment *bay = byMouth(result, {200, 500}, {800, 500});
  REQUIRE(bay != nullptr);
  REQUIRE(bay->holes.size() == 2);
  CHECK(!bay->holes[0].attached);
  CHECK(bay->holes[1].attached);
  REQUIRE(bay->barriers.size() == 1);
  CHECK(bay->barriers[0].line.size() == 3);
  CHECK(!bay->divided);
}

LL_TEST(embayment_coast_runs_on_past_a_pier_whatever_is_listed_first)
{
  // Piers at three shore vertices, one of them T-shaped, listed before or after the coast. Without land areas the
  // type of the wall tells the pier from the coast.
  const std::vector<std::vector<Point>> piers{{{500, 760}, {500, 650}},
                                              {{300, 580}, {350, 560}, {350, 540}},
                                              {{350, 560}, {400, 560}},
                                              {{700, 580}, {650, 560}}};
  for (const bool withLand : {true, false})
  {
    for (const bool piersFirst : {true, false})
    {
      SparseChart chart = regionChart("evidence_empty_bay.chart");
      if (!withLand)
      {
        chart.land.clear();
        addSounding(chart, {400, 420}, 5.0);
        addSounding(chart, {600, 420}, 5.0);
        addSounding(chart, {100, 420}, 5.0);
        addSounding(chart, {900, 420}, 5.0);
      }
      for (const std::vector<Point> &pier : piers)
      {
        chart.walls.insert(piersFirst ? chart.walls.begin() : chart.walls.end(), {pier, WallType::Quay, 0.0});
      }
      const WaterCompartmentSet result = detectChecked(chart);
      const WaterCompartment *bay = byMouth(result, {200, 500}, {800, 500});
      REQUIRE(bay != nullptr);
      CHECK(bay->barriers.size() == piers.size());
      CHECK(!bay->divided);
      CHECK(bay->headPoints[0].pos == (Point{500, 760}));
    }
  }
}

LL_TEST(embayment_forked_inlet_has_two_arms_that_meet_at_the_spur)
{
  const WaterCompartmentSet result = detectChecked(regionChart("forked_inlet_geometry.chart"));
  const Point leftTip{280, 850};
  const Point rightTip{520, 850};
  const WaterCompartment *root = byMouth(result, {200, 500}, {800, 500});
  const WaterCompartment *leftArm = byMouth(result, {300, 700}, {400, 700});
  const WaterCompartment *rightArm = byMouth(result, {400, 700}, {500, 700});
  REQUIRE(root != nullptr && leftArm != nullptr && rightArm != nullptr);
  CHECK(root->parent == -1);
  CHECK(root->headPoints.size() == 2); // both tips are equally far from the mouth
  REQUIRE(leftArm->headPoints.size() == 1 && rightArm->headPoints.size() == 1);
  CHECK(leftArm->headPoints[0].pos == leftTip);
  CHECK(rightArm->headPoints[0].pos == rightTip);
  CHECK(leftArm->parent == rightArm->parent);
  CHECK(leftArm->adjacent == std::vector<int>{rightArm->id});
  CHECK(rightArm->adjacent == std::vector<int>{leftArm->id});
  for (const WaterCompartment &c : result.compartments)
  {
    CHECK(RingRegion(root->boundary).contains(c.boundary));
    // No compartment mixes the spur with the outer mouth: such a chord cuts across the trunk.
    CHECK(byMouth(result, {200, 500}, {400, 700}) == nullptr);
    for (const CompartmentPoint &head : c.headPoints)
    {
      CHECK(head.pos == leftTip || head.pos == rightTip);
    }
  }
}

LL_TEST(embayment_nests_a_cove_inside_a_bay)
{
  // Bay 100..900 with one cove 450..550 in its back wall.
  const WaterCompartmentSet result = detectChecked(northLandChart(
      {{0, 500},   {50, 500},  {100, 500}, {150, 600}, {200, 700}, {250, 800}, {300, 800}, {350, 800}, {400, 800},
       {450, 800}, {450, 850}, {450, 900}, {500, 950}, {550, 900}, {550, 850}, {550, 800}, {600, 800}, {650, 800},
       {700, 800}, {750, 800}, {800, 700}, {850, 600}, {900, 500}, {950, 500}, {1000, 500}}));
  const WaterCompartment *bay = byMouth(result, {100, 500}, {900, 500});
  const WaterCompartment *cove = byMouth(result, {450, 800}, {550, 800});
  REQUIRE(bay != nullptr && cove != nullptr);
  CHECK(cove->parent == bay->id);
  CHECK(bay->children == std::vector<int>{cove->id});
  CHECK(cove->headPoints[0].pos == (Point{500, 950}));
  CHECK(cove->baysAround == 1 && cove->insideReach == -1);
  CHECK(cove->widthShare == 0.125); // 100 of 800
  CHECK(bay->baysAround == 0 && bay->widthShare == 0.0);
}

LL_TEST(embayment_finds_a_bay_on_an_island_from_any_start_vertex)
{
  for (std::size_t first = 0; first < islandCoast().size(); first += 5)
  {
    for (const bool reversed : {false, true})
    {
      const WaterCompartmentSet result = detectChecked(islandChart(first, reversed));
      const WaterCompartment *notch = byMouth(result, {1000, 660}, {1000, 340});
      CHECK(result.compartments.size() == 1);
      REQUIRE(notch != nullptr);
      CHECK(notch->headPoints[0].pos == (Point{600, 500}));
      CHECK(notch->areaM2 == 64000.0);
    }
  }
}

LL_TEST(embayment_corridor_between_parallel_isobaths)
{
  const WaterCompartmentSet result = detectChecked(regionChart("contour_corridor_geometry.chart"));
  REQUIRE(result.compartments.size() == 1);
  const WaterCompartment &corridor = result.compartments.front();
  CHECK(corridor.kind == WaterCompartmentKind::OpenCorridor);
  CHECK(corridor.interior == CorridorInterior::Unknown);
  CHECK(corridor.evidence == CompartmentEvidence::EvidenceEmpty);
  CHECK(corridor.closures.size() == 2);
  CHECK(corridor.closures[0].role == ClosureRole::OpenEnd && corridor.closures[1].role == ClosureRole::OpenEnd);
  CHECK(corridor.headPoints.empty());
  CHECK(corridor.widthM == 60.0);
  CHECK(corridor.lengthM == 1000.0);
  CHECK(corridor.areaM2 == 60000.0);
}

LL_TEST(embayment_corridor_reaching_the_chart_edge_needs_depth_evidence)
{
  CHECK(detectChecked(parallelIsobaths()).compartments.empty()); // shelf or channel: undecidable

  SparseChart channel = parallelIsobaths();
  addStripDepare(channel, 100, 160, {10.0, 15.0});
  const WaterCompartmentSet byArea = detectChecked(channel);
  REQUIRE(byArea.compartments.size() == 1);
  CHECK(byArea.compartments[0].interior == CorridorInterior::Deeper);

  SparseChart sounded = parallelIsobaths();
  addSounding(sounded, {130, 600}, 12.0);
  REQUIRE(detectChecked(sounded).compartments.size() == 1);
  CHECK(detectChecked(sounded).compartments[0].interior == CorridorInterior::Deeper);
}

LL_TEST(embayment_corridor_near_the_chart_edge_does_not_depend_on_the_links)
{
  // The corridor of the fixture ends at y = 100. Whether that is the edge of the chart is a matter of distance; the
  // length of the links that draw the isobaths says nothing about it.
  for (const std::int64_t link : {100, 50, 20})
  {
    const auto count = [&](std::int64_t edgeY)
    {
      SparseChart chart = regionChart("contour_corridor_geometry.chart");
      for (Contour &c : chart.contours)
      {
        const std::int64_t x = c.segments.front().a.x;
        c.segments.clear();
        for (std::int64_t y = 100; y < 1100; y += link)
        {
          c.segments.push_back({{x, y}, {x, y + link}});
        }
      }
      chart.soundings.clear();
      addSounding(chart, {-500, edgeY}, 8.0);
      addSounding(chart, {700, 1500}, 8.0);
      return detectChecked(chart).compartments.size();
    };
    CHECK(count(40) == 1); // 60 away, over 30 details
    CHECK(count(99) == 0); // half a detail away
  }
}

LL_TEST(embayment_ridge_between_equal_isobaths_is_not_a_corridor)
{
  SparseChart ridge = regionChart("contour_corridor_geometry.chart");
  addSounding(ridge, {130, 600}, 7.0);
  const WaterCompartmentSet bySounding = detectChecked(ridge);
  CHECK(bySounding.compartments.empty());
  CHECK(bySounding.shallowCorridors == 1);

  // The areas outside the banks are deep; only the side of the shared edge tells them from a channel.
  SparseChart areas = parallelIsobaths();
  addStripDepare(areas, 40, 100, {10.0, 20.0});
  addStripDepare(areas, 100, 160, {5.0, 10.0});
  addStripDepare(areas, 160, 220, {10.0, 20.0});
  CHECK(detectChecked(areas).compartments.empty());
}

LL_TEST(embayment_corridor_banks_are_consecutive_lines)
{
  // Channel, ridge, channel: the outermost pair and the middle pair are not corridors.
  SparseChart chart;
  for (const std::int64_t x : {100, 160, 220, 280})
  {
    addContour(chart, 10.0, northLine(x));
  }
  addStripDepare(chart, 100, 160, {10.0, 20.0});
  addStripDepare(chart, 160, 220, {5.0, 10.0});
  addStripDepare(chart, 220, 280, {10.0, 20.0});
  const WaterCompartmentSet result = detectChecked(chart);
  REQUIRE(result.compartments.size() == 2);
  for (const WaterCompartment &c : result.compartments)
  {
    CHECK(c.widthM == 60.0);
    CHECK(!RingRegion(c.boundary).entered({190, 100}, {190, 1100}));
  }
}

LL_TEST(embayment_corridor_reports_a_wall_along_its_bank)
{
  // The shoreline repeats the first half link of the right bank.
  SparseChart chart = parallelIsobaths();
  addStripDepare(chart, 100, 160, {10.0, 20.0});
  addSounding(chart, {-500, -500}, 8.0);
  addSounding(chart, {700, 1500}, 8.0);
  chart.walls.push_back({{{160, 100}, {160, 150}}, WallType::Coastline, 0.0});
  const WaterCompartmentSet result = detectChecked(chart);
  REQUIRE(result.compartments.size() == 1);
  REQUIRE(result.compartments[0].barriers.size() == 1);
  CHECK(result.compartments[0].barriers[0].line == (std::vector<Point>{{160, 100}, {160, 150}}));
  CHECK(!result.compartments[0].divided);
  // The same with a shoreline that repeats whole links of the bank and then turns away from the corridor.
  chart.walls[0].line = {{160, 100}, {160, 200}, {160, 300}, {250, 340}};
  const WaterCompartmentSet along = detectChecked(chart);
  REQUIRE(along.compartments.size() == 1);
  REQUIRE(along.compartments[0].barriers.size() == 1);
  CHECK(along.compartments[0].barriers[0].line == (std::vector<Point>{{160, 100}, {160, 200}, {160, 300}}));
  // A shoreline across the bank leaves no definite interior.
  chart.walls[0].line = {{130, 450}, {190, 450}};
  CHECK(detectChecked(chart).compartments.empty());
  // A wall that only ends on the bank end is outside the corridor and is not reported.
  chart.walls[0].line = {{160, 100}, {250, 60}};
  REQUIRE(detectChecked(chart).compartments.size() == 1);
  CHECK(detectChecked(chart).compartments[0].barriers.empty());
}

LL_TEST(embayment_corridor_with_a_shallow_patch_is_flagged_not_dropped)
{
  // Deep areas along most of both banks and one shallow patch at the right bank.
  const auto corridorWithPatch = [](std::int64_t from, std::int64_t to)
  {
    SparseChart chart = parallelIsobaths();
    addSounding(chart, {-500, -500}, 8.0);
    addSounding(chart, {700, 1500}, 8.0);
    const auto area = [&](std::int64_t x0, std::int64_t y0, std::int64_t y1, std::pair<double, double> range)
    {
      std::vector<Point> ring;
      for (std::int64_t y = y0; y <= y1; y += 100)
      {
        ring.push_back({x0, y});
      }
      for (std::int64_t y = y1; y >= y0; y -= 100)
      {
        ring.push_back({160, y});
      }
      ring.push_back(ring.front());
      chart.depare.push_back({range.first, range.second, lineSegments(ring)});
    };
    if (from > 100)
    {
      area(100, 100, from, {10.0, 20.0});
    }
    area(100, to, 1100, {10.0, 20.0});
    area(140, from, to, {0.0, 10.0});
    return detectChecked(chart);
  };
  const WaterCompartmentSet patch = corridorWithPatch(400, 600);
  REQUIRE(patch.compartments.size() == 1);
  CHECK(patch.compartments[0].interior == CorridorInterior::Mixed);
  // Shallower along most of the charted bank: this is a bank with a dip, not a channel.
  CHECK(corridorWithPatch(100, 1000).compartments.empty());
}

LL_TEST(embayment_output_does_not_depend_on_the_block_order)
{
  // Two bays on separate coasts, two corridors with depth areas and two islands in one bay.
  const auto build = [](bool swapped)
  {
    SparseChart chart = northLandChart({{0, 500}, {100, 500}, {200, 800}, {800, 800}, {900, 500}, {1000, 500}});
    const SparseChart second = northLandChart({{0, 500}, {300, 500}, {350, 700}, {650, 700}, {700, 500}, {1000, 500}});
    const auto shifted = [](Point p) { return Point{p.x + 3000, p.y}; };
    chart.walls.push_back(second.walls[0]);
    chart.land.push_back(second.land[0]);
    std::transform(chart.walls[1].line.begin(), chart.walls[1].line.end(), chart.walls[1].line.begin(), shifted);
    for (Segment &s : chart.land[1].boundary)
    {
      s = {shifted(s.a), shifted(s.b)};
    }
    for (const std::int64_t x : {300, 600})
    {
      const std::vector<Point> island{{x, 600}, {x + 50, 600}, {x + 50, 650}, {x, 650}, {x, 600}};
      chart.land.push_back(LandArea{lineSegments(island)});
    }
    for (const std::int64_t x : {1500, 1560, 2000, 2060})
    {
      addContour(chart, 10.0, northLine(x));
    }
    addStripDepare(chart, 1500, 1560, {10.0, 20.0});
    addStripDepare(chart, 2000, 2060, {10.0, 20.0});
    if (swapped)
    {
      std::reverse(chart.walls.begin(), chart.walls.end());
      std::reverse(chart.land.begin(), chart.land.end());
      std::reverse(chart.contours.begin(), chart.contours.end());
      std::reverse(chart.depare.begin(), chart.depare.end());
    }
    return detectChecked(chart);
  };
  const WaterCompartmentSet a = build(false);
  const WaterCompartmentSet b = build(true);
  CHECK(a.compartments.size() >= 4);
  REQUIRE(a.compartments.size() == b.compartments.size());
  for (std::size_t i = 0; i < a.compartments.size(); ++i)
  {
    CHECK(a.compartments[i].id == static_cast<int>(i) && b.compartments[i].id == static_cast<int>(i));
    CHECK(a.compartments[i].boundary == b.compartments[i].boundary);
    REQUIRE(a.compartments[i].holes.size() == b.compartments[i].holes.size());
    for (std::size_t h = 0; h < a.compartments[i].holes.size(); ++h)
    {
      CHECK(a.compartments[i].holes[h].ring == b.compartments[i].holes[h].ring);
    }
    REQUIRE(a.compartments[i].closures.size() == b.compartments[i].closures.size());
    for (std::size_t c = 0; c < a.compartments[i].closures.size(); ++c)
    {
      CHECK(a.compartments[i].closures[c].a.pos == b.compartments[i].closures[c].a.pos);
      CHECK(a.compartments[i].closures[c].b.pos == b.compartments[i].closures[c].b.pos);
    }
  }
}

LL_TEST(embayment_trapezoid_channel_is_a_corridor_between_its_foot_isobaths)
{
  const WaterCompartmentSet result = detectChecked(regionChart("trapezoid_channel.chart"));
  REQUIRE(!result.compartments.empty());
  for (const WaterCompartment &c : result.compartments)
  {
    CHECK(c.kind == WaterCompartmentKind::OpenCorridor);
    CHECK(c.interior == CorridorInterior::Deeper);
    CHECK(RingRegion(c.boundary).side({60000, 50000}) == RingSide::Inside); // the channel axis
  }
}

LL_TEST(embayment_negative_scenes_stay_empty)
{
  for (const char *name : {"flat_shelf.chart", "linear_slope_stripes.chart", "pit_in_shelf.chart", "curved_basin.chart",
                           "bank_on_slope.chart"})
  {
    CHECK(detectChecked(regionChart(name)).compartments.empty());
  }
  // Two closed pits side by side are not the banks of a channel.
  SparseChart pits;
  addContour(pits, 10.0, {{100, 100}, {200, 100}, {200, 200}, {100, 200}, {100, 100}});
  addContour(pits, 10.0, {{260, 100}, {360, 100}, {360, 200}, {260, 200}, {260, 100}});
  addSounding(pits, {150, 150}, 14.0);
  CHECK(detectChecked(pits).compartments.empty());
}

LL_TEST(embayment_flat_pocket_at_a_wall_base_is_not_a_compartment)
{
  // A straight quay with an isobath that leaves the wall foot and returns to it, and a second isobath
  // that runs along the quay: flat water against a wall, but no indentation and no opposite bank.
  std::vector<Point> quay;
  for (std::int64_t x = 0; x <= 1000; x += 100)
  {
    quay.push_back({x, 500});
  }
  SparseChart chart = northLandChart(quay);
  chart.walls[0].type = WallType::Quay;
  addContour(chart, 5.0, {{300, 500}, {350, 440}, {450, 420}, {550, 420}, {650, 440}, {700, 500}});
  addContour(chart, 10.0, {{0, 380}, {200, 380}, {400, 380}, {600, 380}, {800, 380}, {1000, 380}});
  addSounding(chart, {500, 460}, 4.0);
  CHECK(detectChecked(chart).compartments.empty());
}

LL_TEST(embayment_real_enc_fixtures_keep_the_invariants)
{
  // The cut-outs hold short shoreline pieces and one-sided contours: nothing there is a compartment.
  CHECK(detectChecked(fixtureChart("real/enc_us5ny1cm_sub.chart")).compartments.empty());
  CHECK(detectChecked(fixtureChart("real/enc_us5ny1cm_wall_sub.chart")).compartments.empty());
}

LL_TEST(embayment_export_repeats_and_lists_every_record)
{
  const SparseChart chart = regionChart("forked_inlet_geometry.chart");
  const std::string first = exported(detectWaterCompartments(chart));
  CHECK(first == exported(detectWaterCompartments(chart)));
  const WaterCompartmentSet set = detectWaterCompartments(chart);
  const WaterCompartment *root = byMouth(set, {200, 500}, {800, 500});
  REQUIRE(root != nullptr);
  const std::string id = std::to_string(root->id);
  CHECK(first.find("\nCLOSURE " + id + " 1 800 500 200 500 -1\n") != std::string::npos);
  CHECK(first.find("\nBOUNDARY " + id + " 0 0 ") != std::string::npos);
  CHECK(first.find("\nRELATIONS " + id + " children ") != std::string::npos);
}
