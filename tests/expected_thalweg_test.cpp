#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "cdt.h"
#include "chart_reader.h"
#include "compartment_checks.h"
#include "densify.h"
#include "geomorph/channel_middle.h"
#include "geomorph/channel_net.h"
#include "geomorph/charted_faces.h"
#include "geomorph/charted_lines.h"
#include "geomorph/expected_thalweg.h"
#include "geomorph/flat_drain.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"
#include "geomorph/thalweg_meetings.h"
#include "geomorph/water_faces.h"
#include "stage4.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{

constexpr double kBank = 5.0;

// Vertices at most `step` apart along the corners.
std::vector<Point> dense(const std::vector<Point> &corners, double step = 50.0)
{
  std::vector<Point> out{corners.front()};
  for (std::size_t i = 1; i < corners.size(); ++i)
  {
    const Point a = corners[i - 1];
    const Point b = corners[i];
    const auto n = static_cast<std::int64_t>(std::ceil(dist(a, b) / step));
    for (std::int64_t k = 1; k <= n; ++k)
    {
      out.push_back({a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n});
    }
  }
  return out;
}

void addShoalsAndSea(SparseChart &chart)
{
  for (std::int64_t x = 200; x <= 1800; x += 400)
  {
    chart.soundings.push_back({{x, 1500}, 2.0});
    chart.soundings.push_back({{x, -1500}, 2.0});
  }
  for (std::int64_t y = -1500; y <= 1500; y += 500)
  {
    chart.soundings.push_back({{2500, y}, 7.0});
    chart.soundings.push_back({{3000, y}, 9.0});
    chart.soundings.push_back({{3500, y}, 11.0});
  }
}

// A 5 m isobath with a bay without depths: 2000 long, 200 wide, open to the sea in the east.
SparseChart bay()
{
  SparseChart chart;
  chart.contours.push_back(
      {kBank,
       lineSegments(dense({{2000, 2000}, {2000, 100}, {100, 100}, {0, 0}, {100, -100}, {2000, -100}, {2000, -2000}}))});
  addShoalsAndSea(chart);
  return chart;
}

// The same with an arm to the north, a third as long.
SparseChart bayWithArm(double step = 50.0)
{
  SparseChart chart;
  chart.contours.push_back({kBank, lineSegments(dense({{2000, 2000},
                                                       {2000, 100},
                                                       {1100, 100},
                                                       {1100, 600},
                                                       {1000, 700},
                                                       {900, 600},
                                                       {900, 100},
                                                       {100, 100},
                                                       {0, 0},
                                                       {100, -100},
                                                       {2000, -100},
                                                       {2000, -2000}},
                                                      step))});
  addShoalsAndSea(chart);
  return chart;
}

std::vector<Segment> rhombus(Point at, std::int64_t half)
{
  return lineSegments(
      {{at.x - half, at.y}, {at.x, at.y + half}, {at.x + half, at.y}, {at.x, at.y - half}, {at.x - half, at.y}});
}

std::vector<ThalwegLine> linesOf(const SparseChart &chart)
{
  return findThalwegs(chart, buildMeshFromChart(chart).tin, {});
}

std::vector<IsobathPair> channelsOf(const SparseChart &chart)
{
  IsobathPairParams params;
  params.channelsOnly = true;
  return findIsobathPairs(chart, params);
}

// Strictly inside a closed line, all coordinates times `by`; even-odd, exact.
bool isInside(Point p, const std::vector<Segment> &ring, std::int64_t by)
{
  bool odd = false;
  for (const Segment &s : ring)
  {
    const Point a{s.a.x * by, s.a.y * by};
    const Point b{s.b.x * by, s.b.y * by};
    const std::int64_t turn = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
    const bool inBox = std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) && std::min(a.y, b.y) <= p.y &&
                       p.y <= std::max(a.y, b.y);
    if (turn == 0 && inBox)
    {
      return false;
    }
    odd = odd != ((a.y > p.y) != (b.y > p.y) && (turn > 0) == (b.y > a.y));
  }
  return odd;
}

// Some place of the lines lies strictly inside a closed line. Tells it from the places themselves, not from crossed
// edges: a way in and out at two vertices crosses none.
bool runsInside(const std::vector<ThalwegLine> &lines, const std::vector<Segment> &ring)
{
  constexpr std::int64_t kParts = 64;
  for (const ThalwegLine &l : lines)
  {
    for (std::size_t i = 1; i < l.line.size(); ++i)
    {
      const Point a = l.line[i - 1];
      const Point b = l.line[i];
      for (std::int64_t k = 0; k <= kParts; ++k)
      {
        if (isInside({a.x * (kParts - k) + b.x * k, a.y * (kParts - k) + b.y * k}, ring, kParts))
        {
          return true;
        }
      }
    }
  }
  return false;
}

// Every line ends on a vertex of the line it joins, and no stretch is laid twice or there and back.
bool isOneNet(const std::vector<ThalwegLine> &lines)
{
  std::set<std::array<std::int64_t, 4>> steps;
  for (const ThalwegLine &l : lines)
  {
    if (l.joins >= 0)
    {
      const std::vector<Point> &other = lines[static_cast<std::size_t>(l.joins)].line;
      if (std::find(other.begin(), other.end(), l.line.back()) == other.end())
      {
        return false;
      }
    }
    std::set<std::pair<std::int64_t, std::int64_t>> places;
    for (std::size_t i = 0; i < l.line.size(); ++i)
    {
      const Point b = l.line[i];
      const Point a = l.line[i == 0 ? 0 : i - 1];
      const bool forth = std::make_pair(a.x, a.y) < std::make_pair(b.x, b.y);
      const std::array<std::int64_t, 4> step =
          forth ? std::array<std::int64_t, 4>{a.x, a.y, b.x, b.y} : std::array<std::int64_t, 4>{b.x, b.y, a.x, a.y};
      if (!places.emplace(b.x, b.y).second || (i > 0 && !steps.insert(step).second))
      {
        return false;
      }
    }
  }
  return true;
}

// The stretches of a line do not meet but at the vertex between two of them.
bool meetsItself(const ThalwegLine &l)
{
  const std::vector<Segment> own = lineSegments(l.line);
  for (std::size_t i = 0; i < own.size(); ++i)
  {
    for (std::size_t j = i + 2; j < own.size(); ++j)
    {
      if (segmentsTouch(own[i].a, own[i].b, own[j].a, own[j].b))
      {
        return true;
      }
    }
  }
  return false;
}

std::vector<Segment> square(std::int64_t x, std::int64_t y, std::int64_t half)
{
  return lineSegments(
      {{x - half, y - half}, {x + half, y - half}, {x + half, y + half}, {x - half, y + half}, {x - half, y - half}});
}

constexpr std::int64_t kLength = 4000;
constexpr std::int64_t kHalf = 60; // from the middle to a wall
constexpr std::int64_t kMouth = 1960;

std::int64_t middleAt(std::int64_t x) { return std::lround(250.0 * std::sin(static_cast<double>(x) / 500.0)); }

// Two winding 5 m isobaths side by side with shoals outside and depths between. The northern one has a side bay if
// asked for.
SparseChart channel(bool sideBay)
{
  SparseChart chart;
  for (const std::int64_t side : {kHalf, -kHalf})
  {
    std::vector<Point> wall;
    for (std::int64_t x = 0; x <= kLength; x += 40)
    {
      wall.push_back({x, middleAt(x) + side});
      if (sideBay && side > 0 && x == kMouth)
      {
        const std::int64_t y = wall.back().y;
        const std::vector<Point> bank = dense({{x, y}, {x, y + 440}, {x + 20, y + 460}, {x + 40, y + 440}});
        wall.insert(wall.end(), bank.begin() + 1, bank.end());
      }
    }
    chart.contours.push_back({kBank, lineSegments(wall)});
    for (std::int64_t x = 200; x < kLength; x += 400)
    {
      chart.soundings.push_back({{x, middleAt(x) + side * 6}, 1.0});
    }
  }
  for (std::int64_t x = 200; x < kLength; x += 400)
  {
    chart.soundings.push_back({{x, middleAt(x) + 7}, 9.0});
  }
  return chart;
}

std::size_t countOf(const std::vector<ThalwegLine> &lines, ThalwegRank rank)
{
  return static_cast<std::size_t>(
      std::count_if(lines.begin(), lines.end(), [&](const ThalwegLine &l) { return l.rank == rank; }));
}

DrainRules anyWater()
{
  DrainRules rules;
  rules.outlet = [](const DrainNode &) { return std::optional<double>(); };
  rules.wet = [](const DrainNode &, const DrainNode &) { return true; };
  return rules;
}

} // namespace

LL_TEST(thalweg_of_an_empty_bay_runs_along_its_middle_to_the_first_depth_and_on_down)
{
  const std::vector<ThalwegLine> lines = linesOf(bay());
  REQUIRE(lines.size() == 1);
  const ThalwegLine &l = lines.front();
  CHECK(l.rank == ThalwegRank::Main);
  CHECK(l.joins == -1);
  CHECK(l.line.size() == l.width.size() && l.line.size() == l.source.size());
  CHECK(l.line.front().x <= 100);
  for (std::size_t i = 0; i < l.line.size(); ++i)
  {
    CHECK(l.line[i].x <= 200 || l.line[i].x >= 1900 || std::abs(l.line[i].y) <= 20);
    CHECK(l.line[i].x >= 1900 || l.source[i] == ThalwegSource::Shape);
  }
  CHECK(l.line.back().x >= 3000);
  CHECK(l.source.back() == ThalwegSource::Depths);
}

LL_TEST(thalweg_farthest_head_goes_first_and_the_arm_joins_it)
{
  const std::vector<ThalwegLine> lines = linesOf(bayWithArm());
  REQUIRE(lines.size() == 2);
  CHECK(lines[0].rank == ThalwegRank::Main);
  CHECK(lines[0].line.front().x <= 100);
  CHECK(lines[1].rank == ThalwegRank::Branch);
  CHECK(lines[1].joins == 0);
  CHECK(lines[1].line.front().y >= 600);
  const Point end = lines[1].line.back();
  CHECK(std::find(lines[0].line.begin(), lines[0].line.end(), end) != lines[0].line.end());
}

LL_TEST(thalweg_stops_at_the_next_deep_place)
{
  SparseChart chart = bay();
  chart.soundings.push_back({{1000, 0}, 12.0});
  chart.soundings.push_back({{1500, 0}, 6.0});
  const std::vector<ThalwegLine> lines = linesOf(chart);
  REQUIRE(!lines.empty());
  CHECK(lines[0].line.front().x <= 100);
  CHECK(lines[0].line.back() == (Point{1000, 0}));
}

LL_TEST(thalweg_is_not_drawn_where_a_bend_is_wider_than_long)
{
  SparseChart chart;
  chart.contours.push_back(
      {kBank, lineSegments(dense({{2000, 2000}, {2000, 600}, {1800, 0}, {2000, -600}, {2000, -2000}}))});
  addShoalsAndSea(chart);
  CHECK(linesOf(chart).empty());
}

LL_TEST(thalweg_keeps_off_land_without_a_coast)
{
  SparseChart chart = bay();
  chart.land.push_back({square(2300, 0, 60)});
  const std::vector<ThalwegLine> lines = linesOf(chart);
  CHECK(!runsInside(lines, chart.land.front().boundary));
}

LL_TEST(thalweg_of_a_channel_is_the_line_of_its_bed_and_the_only_one)
{
  const SparseChart chart = channel(false);
  const std::vector<IsobathPair> pairs = channelsOf(chart);
  REQUIRE(pairs.size() == 1);
  const std::vector<ThalwegLine> lines = findThalwegs(chart, buildMeshFromChart(chart).tin, pairs);
  REQUIRE(lines.size() == 1);
  CHECK(lines[0].rank == ThalwegRank::Channel);
  CHECK(lines[0].line == channelMiddle(pairs[0]).at);
}

LL_TEST(thalweg_of_a_side_bay_joins_the_channel)
{
  const SparseChart chart = channel(true);
  const std::vector<IsobathPair> pairs = channelsOf(chart);
  const std::vector<ThalwegLine> lines = findThalwegs(chart, buildMeshFromChart(chart).tin, pairs);
  CHECK(countOf(lines, ThalwegRank::Channel) == 1);
  REQUIRE(countOf(lines, ThalwegRank::Main) == 1);
  const ThalwegLine &side = lines.back();
  CHECK(side.line.front().y >= middleAt(kMouth) + 450);
  REQUIRE(side.joins == 0);
  CHECK(std::find(lines[0].line.begin(), lines[0].line.end(), side.line.back()) != lines[0].line.end());
}

LL_TEST(thalweg_of_a_channel_goes_around_a_bank)
{
  SparseChart chart = channel(false);
  chart.contours.push_back({kBank, square(2000, middleAt(2000), 15)});
  chart.soundings.push_back({{2000, middleAt(2000)}, 2.0});
  const std::vector<IsobathPair> pairs = channelsOf(chart);
  const std::vector<ThalwegLine> lines = findThalwegs(chart, buildMeshFromChart(chart).tin, pairs);
  REQUIRE(!lines.empty());
  CHECK(!runsInside(lines, chart.contours.back().segments));
  const ThalwegLine &l = lines.front();
  CHECK(l.rank == ThalwegRank::Channel);
  CHECK(std::min(l.line.front().x, l.line.back().x) < 1000);
  CHECK(std::max(l.line.front().x, l.line.back().x) > 3000);
}

LL_TEST(thalweg_is_mirrored_with_the_chart)
{
  SparseChart chart = bayWithArm();
  const std::vector<ThalwegLine> lines = linesOf(chart);
  for (Contour &c : chart.contours)
  {
    for (Segment &s : c.segments)
    {
      s = {{s.b.x, -s.b.y}, {s.a.x, -s.a.y}};
    }
  }
  for (Sounding &s : chart.soundings)
  {
    s.pos.y = -s.pos.y;
  }
  const std::vector<ThalwegLine> mirrored = linesOf(chart);
  REQUIRE(mirrored.size() == lines.size());
  for (std::size_t i = 0; i < lines.size(); ++i)
  {
    CHECK(mirrored[i].rank == lines[i].rank);
    CHECK(mirrored[i].line.front() == (Point{lines[i].line.front().x, -lines[i].line.front().y}));
  }
}

LL_TEST(thalweg_does_not_depend_on_how_densely_the_banks_are_drawn)
{
  const std::vector<ThalwegLine> lines = linesOf(bayWithArm(50.0));
  for (const double step : {20.0, 100.0})
  {
    const std::vector<ThalwegLine> other = linesOf(bayWithArm(step));
    REQUIRE(other.size() == lines.size());
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
      CHECK(other[i].rank == lines[i].rank);
      CHECK(dist(other[i].line.front(), lines[i].line.front()) <= 150.0); // the point of the head may be another vertex
      CHECK(dist(other[i].line.back(), lines[i].line.back()) <= 100.0);
    }
  }
}

LL_TEST(thalwegs_are_part_of_the_product_surface)
{
  const SparseChart chart = channel(true);
  SurfaceParams params;
  const auto text = [&]
  {
    std::ostringstream out;
    writeThalwegs(out, chart, buildSurface(chart, surface::kDefaultSurfaceMethod, params).thalwegs);
    return out.str();
  };
  const std::string withBeds = text();
  CHECK(withBeds.find("\nLINE ") != std::string::npos);
  CHECK(withBeds == text());
  params.tension.channelBeds = false;
  CHECK(withBeds == text());
}

LL_TEST(thalweg_goes_around_a_shoal_on_one_side_only)
{
  // Two bays beside each other open into a strait between their coast and one long shoal.
  SparseChart chart;
  chart.contours.push_back({kBank, lineSegments(dense({{0, 3000},
                                                       {0, 1100},
                                                       {-1400, 1050},
                                                       {-1500, 1000},
                                                       {-1400, 950},
                                                       {0, 900},
                                                       {0, -900},
                                                       {-1000, -950},
                                                       {-1100, -1000},
                                                       {-1000, -1050},
                                                       {0, -1100},
                                                       {0, -3000}}))});
  chart.contours.push_back(
      {kBank, lineSegments(dense({{300, -1300}, {600, -1300}, {600, 1300}, {300, 1300}, {300, -1300}}))});
  for (std::int64_t y = -1200; y <= 1200; y += 400)
  {
    chart.soundings.push_back({{450, y}, 3.0});
  }
  for (std::int64_t y = -2800; y <= 2800; y += 400)
  {
    chart.soundings.push_back({{-1800, y}, 2.0});
    chart.soundings.push_back({{1500, y}, 9.0});
    chart.soundings.push_back({{2200, y}, 11.0});
  }
  const std::vector<ThalwegLine> lines = linesOf(chart);
  REQUIRE(lines.size() == 2);
  CHECK(lines[0].line.front().x <= -1400);
  CHECK(lines[1].line.front().x <= -1000 && lines[1].line.front().x > -1400);
  CHECK(lines[1].joins == 0);
  CHECK(lines[1].line.back().x < 300); // in the strait, not behind the shoal
}

LL_TEST(thalweg_does_not_run_beside_a_shoal_that_has_a_line)
{
  // A wide bay with a long shoal in the middle; the notch in its northern bank is no bay.
  SparseChart chart;
  chart.contours.push_back({kBank, lineSegments(dense({{3000, 2000},
                                                       {3000, 400},
                                                       {1050, 400},
                                                       {1025, 430},
                                                       {1000, 400},
                                                       {300, 400},
                                                       {0, 100},
                                                       {300, -400},
                                                       {3000, -400},
                                                       {3000, -2000}}))});
  chart.contours.push_back(
      {kBank, lineSegments(dense({{700, -200}, {2600, -200}, {2600, 200}, {700, 200}, {700, -200}}))});
  chart.soundings.push_back({{-500, 0}, 2.0});
  for (std::int64_t x = 800; x < 2600; x += 300)
  {
    chart.soundings.push_back({{x, 0}, 3.0});
    chart.soundings.push_back({{x, 1500}, 2.0});
    chart.soundings.push_back({{x, -1500}, 2.0});
  }
  for (std::int64_t y = -1500; y <= 1500; y += 500)
  {
    chart.soundings.push_back({{3500, y}, 7.0});
    chart.soundings.push_back({{4000, y}, 9.0});
    chart.soundings.push_back({{4500, y}, 11.0});
  }
  const std::vector<ThalwegLine> lines = linesOf(chart);
  REQUIRE(lines.size() == 1);
  CHECK(lines[0].line.front().x <= 300);
}

LL_TEST(thalweg_does_not_climb_over_a_shoal_on_its_way_into_a_channel)
{
  SparseChart chart = channel(false);
  const std::vector<IsobathPair> pairs = channelsOf(chart);
  const Point shoal{2000, middleAt(2000) + 34};
  chart.contours.push_back({7.0, square(shoal.x, shoal.y, 18)});
  chart.soundings.push_back({shoal, 6.0});
  const TinField base = buildMeshFromChart(chart).tin;
  const ChartedLines charted(chart, base, base);
  const ChannelNet net(charted, ChartedFaces(base, chart, offLand(chart, base)), pairs);
  REQUIRE(net.lines().size() == 1);
  const Point from{2000, middleAt(2000) + 56};
  const auto to = net.from(from, kBank, kBank, kBank);
  if (to)
  {
    const std::vector<ThalwegLine> way{ThalwegLine{ThalwegRank::Main, {from, net.at(*to)}, {}, {}, -1}};
    CHECK(!runsInside(way, chart.contours.back().segments));
  }
  CHECK(!charted.descends(from, {2000, middleAt(2000)}, kBank)); // over the shoal: 7 m twice
  CHECK(charted.descends(from, {2000, shoal.y + 4}, kBank));
  CHECK(!charted.descends(from, {2000, shoal.y + 4}, 7.0));
}

LL_TEST(thalweg_drain_ends_on_a_deeper_isobath_and_does_not_run_along_it)
{
  SparseChart chart = bay();
  chart.contours.push_back({8.0, lineSegments(dense({{2600, -1900}, {2600, 1900}}))});
  const TinField base = buildMeshFromChart(chart).tin;
  DrainRules rules = anyWater();
  // The farther from the axis, the farther is the outlet: along the isobath it would be nearer.
  rules.outlet = [](const DrainNode &n) -> std::optional<double> {
    return n.at.x == 2600 ? std::optional<double>(1000.0 + 2.0 * static_cast<double>(std::abs(n.at.y))) : std::nullopt;
  };
  const std::vector<FlatDrain> drains = flatDrains(chart, base, offLand(chart, base), rules);
  REQUIRE(!drains.empty());
  std::size_t met = 0;
  for (const DrainNode &n : drains.front().nodes)
  {
    met += n.at.x == 2600 ? 1 : 0;
    CHECK(n.at.x != 2600 || n.next < 0);
  }
  CHECK(met > 2);
}

LL_TEST(thalweg_drain_does_not_run_along_the_edge_of_the_chart)
{
  // The chart ends across the bay, just behind a row of depths.
  SparseChart chart;
  chart.contours.push_back({kBank, lineSegments(dense({{1500, 100}, {100, 100}, {0, 0}, {100, -100}, {1500, -100}}))});
  for (std::int64_t x = -300; x <= 1500; x += 300)
  {
    chart.soundings.push_back({{x, 1000}, 2.0});
    chart.soundings.push_back({{x, -1000}, 2.0});
  }
  chart.soundings.push_back({{1490, -50}, 6.0});
  chart.soundings.push_back({{1490, 0}, 8.0});
  chart.soundings.push_back({{1490, 50}, 10.0});
  const TinField base = buildMeshFromChart(chart).tin;
  const std::vector<FlatDrain> drains = flatDrains(chart, base, offLand(chart, base), anyWater());
  REQUIRE(!drains.empty());
  const std::vector<DrainNode> &nodes = drains.front().nodes;
  const auto near = std::find_if(nodes.begin(), nodes.end(), [](const DrainNode &n) { return n.at == Point{1490, 0}; });
  REQUIRE(near != nodes.end());
  CHECK(near->next < 0); // not on to the deeper one beside it
}

LL_TEST(thalweg_of_a_narrow_channel_goes_down_into_a_deeper_one)
{
  // A canal 30 wide between 3 m isobaths ends 140 above the middle of a channel 120 wide between 5 m isobaths.
  SparseChart chart = channel(false);
  const std::int64_t mouth = middleAt(2000) + 140;
  for (const std::int64_t side : {-15, 15})
  {
    chart.contours.push_back({3.0, lineSegments(dense({{2000 + side, mouth}, {2000 + side, mouth + 1600}}, 20.0))});
  }
  for (std::int64_t y = mouth + 100; y < mouth + 1600; y += 200)
  {
    chart.soundings.push_back({{2000, y}, 4.0});
    chart.soundings.push_back({{1800, y}, 1.0});
    chart.soundings.push_back({{2200, y}, 1.0});
  }
  const std::vector<IsobathPair> pairs = channelsOf(chart);
  const std::vector<ThalwegLine> lines = findThalwegs(chart, buildMeshFromChart(chart).tin, pairs);
  REQUIRE(countOf(lines, ThalwegRank::Channel) == 2);
  CHECK(lines[1].line.front().y > mouth + 1000);
  CHECK(lines[1].joins == 0);
}

LL_TEST(thalweg_of_a_channel_goes_down_at_one_end_only)
{
  // An arch 30 wide between 3 m isobaths, both ends 125 above bends of the deeper channel.
  SparseChart chart = channel(false);
  for (const std::int64_t half : {770, 800})
  {
    const std::int64_t left = 1571 - half;
    const std::int64_t right = 1571 + half;
    const std::int64_t top = 1000 + half;
    chart.contours.push_back({3.0, lineSegments(dense({{left, middleAt(left) + 125},
                                                       {left, top - 100},
                                                       {left + 100, top},
                                                       {right - 100, top},
                                                       {right, top - 100},
                                                       {right, middleAt(right) + 125}},
                                                      20.0))});
  }
  for (std::int64_t y = 500; y <= 1600; y += 100)
  {
    chart.soundings.push_back({{786, y}, 4.0});
    chart.soundings.push_back({{2356, y}, 4.0});
    chart.soundings.push_back({{600, y}, 1.0});
    chart.soundings.push_back({{1571, y}, 1.0});
    chart.soundings.push_back({{2550, y}, 1.0});
  }
  const std::vector<ThalwegLine> lines = findThalwegs(chart, buildMeshFromChart(chart).tin, channelsOf(chart));
  REQUIRE(countOf(lines, ThalwegRank::Channel) == 2);
  const std::vector<Point> &deep = lines[0].line;
  const auto meets = [&](Point p) { return std::find(deep.begin(), deep.end(), p) != deep.end() ? 1 : 0; };
  CHECK(meets(lines[1].line.front()) + meets(lines[1].line.back()) == 1);
}

LL_TEST(thalweg_goes_around_an_island_and_does_not_enter_it_at_its_corners)
{
  for (const std::int64_t x : {900, 987, 1000, 1025})
  {
    for (const std::int64_t y : {-21, 0, 6, 40})
    {
      SparseChart chart = bay();
      chart.land.push_back({rhombus({x, y}, 30)});
      const std::vector<ThalwegLine> lines = linesOf(chart);
      CHECK(!runsInside(lines, chart.land.front().boundary));
      const auto whole = std::count_if(lines.begin(), lines.end(), [](const ThalwegLine &l)
                                       { return l.line.front().x <= 100 && l.line.back().x >= 3000; });
      CHECK(whole == 1);
    }
  }
}

LL_TEST(thalweg_branch_ends_on_a_vertex_of_the_line_it_joins)
{
  // An island where the arm opens moves both lines off the axis.
  for (std::int64_t x = 900; x <= 1100; x += 25)
  {
    for (std::int64_t y = -60; y <= 100; y += 20)
    {
      SparseChart chart = bayWithArm();
      chart.land.push_back({rhombus({x, y}, 25)});
      const std::vector<ThalwegLine> lines = linesOf(chart);
      CHECK(isOneNet(lines));
      CHECK(!runsInside(lines, chart.land.front().boundary));
    }
  }
}

LL_TEST(thalweg_of_a_channel_that_goes_on_between_shallower_banks_is_laid_once)
{
  // Two 5 m isobaths end half way, the 3 m ones around them go on.
  SparseChart chart;
  for (const std::int64_t side : {-1, 1})
  {
    std::vector<Point> deep;
    std::vector<Point> wall;
    for (std::int64_t x = 0; x <= kLength; x += 40)
    {
      wall.push_back({x, middleAt(x) + side * 90});
      if (x <= kLength / 2)
      {
        deep.push_back({x, middleAt(x) + side * kHalf});
      }
    }
    chart.contours.push_back({kBank, lineSegments(deep)});
    chart.contours.push_back({3.0, lineSegments(wall)});
    for (std::int64_t x = 200; x < kLength; x += 400)
    {
      chart.soundings.push_back({{x, middleAt(x) + side * 360}, 1.0});
    }
  }
  for (std::int64_t x = 200; x < kLength; x += 400)
  {
    chart.soundings.push_back({{x, middleAt(x) + 7}, x < kLength / 2 ? 9.0 : 4.0});
  }
  const std::vector<ThalwegLine> lines = findThalwegs(chart, buildMeshFromChart(chart).tin, channelsOf(chart));
  REQUIRE(countOf(lines, ThalwegRank::Channel) == 2);
  CHECK(lines[1].joins == 0);
  CHECK(isOneNet(lines));
  CHECK(!meetsItself(lines[0]) && !meetsItself(lines[1]));
}

LL_TEST(thalweg_does_not_climb_over_depths_on_its_way_into_a_channel)
{
  // Soundings of 5.5 m beside the bed, no isobath around them: from 9 m the way over them goes up.
  SparseChart chart = channel(false);
  const std::vector<IsobathPair> pairs = channelsOf(chart);
  for (std::int64_t x = 1500; x <= 2500; x += 10)
  {
    chart.soundings.push_back({{x, middleAt(x) + 30}, 5.5});
  }
  const TinField base = buildMeshFromChart(chart).tin;
  const ChartedLines charted(chart, base, base);
  const ChannelNet net(charted, ChartedFaces(base, chart, offLand(chart, base)), pairs);
  const Point from{2000, middleAt(2000) + 45};
  CHECK(net.from(from, kBank, kBank, kBank).has_value());
  CHECK(!net.from(from, kBank, 9.0, 9.0).has_value());
}

LL_TEST(thalweg_passes_a_quay_that_closes_a_gap_in_the_isobath)
{
  SparseChart chart = bay();
  chart.contours.front().segments = lineSegments(dense({{2000, 2000}, {2000, 100}, {1012, 100}}));
  const std::vector<Segment> rest =
      lineSegments(dense({{1000, 100}, {100, 100}, {0, 0}, {100, -100}, {2000, -100}, {2000, -2000}}));
  chart.contours.front().segments.insert(chart.contours.front().segments.end(), rest.begin(), rest.end());
  chart.walls.push_back({{{1000, 100}, {1006, 100}, {1012, 100}}});
  const std::vector<ThalwegLine> lines = linesOf(chart);
  REQUIRE(lines.size() == 1);
  CHECK(lines[0].line.front().x <= 100);
  CHECK(lines[0].line.back().x >= 3000);
}

LL_TEST(thalweg_does_not_run_along_the_shore_of_an_island_wider_than_its_water)
{
  // A bay of the 5 m isobath, all but filled by an island: 200 m on each side, where the ground slopes from one to the
  // other.
  SparseChart chart;
  chart.land.push_back({lineSegments(dense({{300, -500}, {1700, -500}, {1700, 500}, {300, 500}, {300, -500}}))});
  chart.contours.push_back(
      {kBank,
       lineSegments(dense({{2000, 2000}, {2000, 700}, {100, 700}, {0, 0}, {100, -700}, {2000, -700}, {2000, -2000}}))});
  addShoalsAndSea(chart);
  const std::vector<ThalwegLine> lines = linesOf(chart);
  CHECK(std::none_of(lines.begin(), lines.end(), [](const ThalwegLine &l) { return l.line.front().x < 1700; }));
}

LL_TEST(thalweg_way_over_an_island_from_corner_to_corner_is_not_wet)
{
  SparseChart chart = bay();
  chart.land.push_back({rhombus({1000, 0}, 30)});
  const TinField base = buildMeshFromChart(chart).tin;
  const ChartedLines charted(chart, base, base);
  CHECK(!charted.staysWet({900, 0}, {1100, 0})); // in and out at corners
  CHECK(!charted.staysWet({970, 0}, {1030, 0})); // from corner to corner
  CHECK(!charted.staysWet({990, 0}, {1010, 5})); // all of it on land
  CHECK(charted.staysWet({900, 0}, {970, 0}));
  CHECK(charted.staysWet({900, 40}, {1100, 40}));
}

LL_TEST(thalwegs_that_cross_are_one_from_there_on)
{
  const auto line = [](std::vector<Point> at, int joins)
  {
    const std::size_t n = at.size();
    return ThalwegLine{joins < 0 ? ThalwegRank::Main : ThalwegRank::Branch, std::move(at), std::vector<double>(n, 1.0),
                       std::vector<ThalwegSource>(n, ThalwegSource::Shape), joins};
  };
  std::vector<ThalwegLine> lines{line({{0, 0}, {100, 0}, {200, 0}}, -1), line({{50, 50}, {50, -50}, {60, -90}}, -1)};
  endAtMeetings(lines);
  CHECK(lines[1].joins == 0);
  CHECK(lines[1].line.back() == (Point{50, 0}));
  CHECK(isOneNet(lines));

  // The second one has a branch beyond the crossing: then the first one ends.
  lines = {line({{0, 0}, {100, 0}, {200, 0}}, -1), line({{50, 50}, {50, -50}, {60, -90}}, -1),
           line({{0, -50}, {50, -50}}, 1)};
  endAtMeetings(lines);
  CHECK(lines[0].joins == 1);
  CHECK(lines[1].joins == -1);
  CHECK(isOneNet(lines));
}

LL_TEST(thalweg_way_between_two_banks_is_no_climb_and_a_shoal_on_it_is_one)
{
  // Between the soundings of 7.0 and 7.1 m the triangles join bank to bank: 5 m there is not charted.
  SparseChart chart;
  for (const std::int64_t y : {-100, 100})
  {
    chart.contours.push_back({kBank, lineSegments(dense({{0, y}, {2000, y}}))});
    chart.soundings.push_back({{1000, 10 * y}, 1.0});
  }
  chart.soundings.push_back({{500, 0}, 7.0});
  chart.soundings.push_back({{1500, 0}, 7.1});
  const TinField base = buildMeshFromChart(chart).tin;
  const ChartedLines charted(chart, base, base);
  CHECK(!charted.holds({500, 0}, {1500, 0}, surely(7.0)));
  const ChartedLines::Descent way = charted.descent({500, 0}, {1500, 0}, 7.0);
  CHECK(!way.climbs);
  CHECK(std::fabs(way.reached - 7.1) < 1e-9);

  chart.soundings.push_back({{1000, 0}, 6.0});
  const TinField withShoal = buildMeshFromChart(chart).tin;
  const ChartedLines told(chart, withShoal, withShoal);
  CHECK(told.descent({500, 0}, {1500, 0}, 7.0).climbs);
  CHECK(!told.descent({500, 0}, {1500, 0}, 6.4).climbs); // no more than a charted depth is uncertain, but 7.1 is met
}

LL_TEST(thalweg_way_that_ends_inside_a_triangle_is_read_there_too)
{
  // From the sounding of 18 m to a place in a triangle with two soundings of 10 m: no side is met on the way.
  SparseChart chart;
  chart.contours.push_back({kBank, lineSegments(dense({{0, -2000}, {3000, -2000}}))});
  chart.contours.push_back({kBank, lineSegments(dense({{0, 2000}, {3000, 2000}}))});
  chart.soundings = {{{1000, 0}, 18.0}, {{1600, 300}, 10.0}, {{1600, -300}, 10.0}};
  const TinField base = buildMeshFromChart(chart).tin;
  const ChartedLines charted(chart, base, base);
  CHECK(charted.descent({1000, 0}, {1500, 0}, 18.0).climbs);
  CHECK(!charted.descent({1000, 0}, {1010, 0}, 18.0).climbs);

  // A triangle that is shallow only for its banks tells nothing: a false dam ends no line.
  SparseChart banks;
  banks.contours.push_back({kBank, lineSegments({{1600, -300}, {1600, 300}})});
  banks.soundings = {{{1000, 0}, 18.0}, {{2200, 0}, 18.0}};
  const TinField between = buildMeshFromChart(banks).tin;
  CHECK(!ChartedLines(banks, between, between).descent({1000, 0}, {1500, 0}, 18.0).climbs);
}

LL_TEST(thalweg_way_over_an_isobath_out_of_a_hole_climbs)
{
  SparseChart chart = bay();
  chart.contours.push_back({8.0, rhombus({1000, 0}, 60)});
  chart.soundings.push_back({{1000, 0}, 10.0});
  const TinField base = buildMeshFromChart(chart).tin;
  const ChartedLines charted(chart, base, base);
  CHECK(!charted.descent({700, 0}, {1000, 0}, kBank).climbs);
  CHECK(charted.descent({1000, 0}, {1300, 0}, 10.0).climbs);
}

LL_TEST(thalweg_coast_beside_a_drying_height_is_no_deeper)
{
  const std::vector<Point> points{{0, 0}, {1000, 0}, {1000, 1000}, {0, 1000}, {400, 500}, {600, 500}};
  std::vector<ConstraintSegment> coast;
  for (int i = 0; i < 4; ++i)
  {
    coast.push_back({i, (i + 1) % 4, true});
  }
  const TinField base = buildTinField(delaunayConstrained(points, coast), {0.0, 0.0, 0.0, 0.0, -1.8, -0.5});
  const std::vector<std::array<double, 3>> depths = cornerDepths(base);
  for (std::size_t f = 0; f < depths.size(); ++f)
  {
    const Triangle &t = base.ct.mesh.triangles[f];
    const std::array<int, 3> v{t.a, t.b, t.c};
    for (std::size_t k = 0; k < 3; ++k)
    {
      CHECK(depths[f][k] == (v[k] < 4 ? -1.8 : base.depth[static_cast<std::size_t>(v[k])]));
    }
  }
}

LL_TEST(thalweg_does_not_go_up_into_a_channel_from_a_deeper_place)
{
  const SparseChart chart = channel(false);
  const TinField base = buildMeshFromChart(chart).tin;
  const ChartedLines charted(chart, base, base);
  const ChannelNet net(charted, ChartedFaces(base, chart, offLand(chart, base)), channelsOf(chart));
  const Point from{1000, middleAt(1000) + 30};
  const auto to = net.from(from, kBank, kBank, kBank);
  REQUIRE(to.has_value());
  CHECK(!charted.descent(from, net.at(*to), kBank).climbs);
  CHECK(!net.from(from, kBank, kBank, 30.0));
}

LL_TEST(thalweg_from_a_hole_does_not_join_a_line_in_shallower_water)
{
  // The arm holds a sounding of 14 m; the line of the bay goes on over 7, 9 and 11 m.
  SparseChart chart = bayWithArm();
  chart.soundings.push_back({{1000, 400}, 14.0});
  const std::vector<ThalwegLine> lines = linesOf(chart);
  const auto toHole =
      std::find_if(lines.begin(), lines.end(), [](const ThalwegLine &l) { return l.line.back() == Point{1000, 400}; });
  REQUIRE(toHole != lines.end());
  CHECK(toHole->joins < 0);
  CHECK(std::none_of(lines.begin(), lines.end(), [](const ThalwegLine &l) { return l.joins >= 0; }));
}

LL_TEST(thalweg_drain_takes_no_link_that_climbs)
{
  const SparseChart chart = bay();
  const TinField base = buildMeshFromChart(chart).tin;
  const auto into = [](const DrainNode &n) { return n.at == Point{2500, 0}; };
  for (const bool climbs : {false, true})
  {
    DrainRules rules = anyWater();
    rules.descends = [&](const DrainNode &, const DrainNode &to) { return !climbs || !into(to); };
    std::size_t used = 0;
    for (const FlatDrain &drain : flatDrains(chart, base, offLand(chart, base), rules))
    {
      used += static_cast<std::size_t>(
          std::count_if(drain.nodes.begin(), drain.nodes.end(), [&](const DrainNode &n)
                        { return n.next >= 0 && into(drain.nodes[static_cast<std::size_t>(n.next)]); }));
    }
    CHECK((used == 0) == climbs);
  }
}
