#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "chart_reader.h"
#include "compartment_checks.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

using Line = std::vector<Point>;
using Curve = std::function<double(double)>;

constexpr std::int64_t kLength = 4000;

double straight(double) { return 0.0; }

double winding(double x) { return 250.0 * std::sin(x / 500.0); }

// The line y = curve(x) + offset from x0 to x1 with vertices every `link`.
Line along(const Curve &curve, double offset, std::int64_t x0 = 0, std::int64_t x1 = kLength, std::int64_t link = 40)
{
  Line out;
  for (std::int64_t x = x0; x < x1 + link; x += link)
  {
    const std::int64_t at = std::min(x, x1);
    out.push_back({at, std::lround(curve(static_cast<double>(at)) + offset)});
  }
  return out;
}

void addIsobath(SparseChart &chart, double level, const Line &line)
{
  chart.contours.push_back({level, lineSegments(line)});
}

void addSounding(SparseChart &chart, Point at, double depth) { chart.soundings.push_back({at, depth}); }

void addSoundings(SparseChart &chart, const Curve &curve, double offset, double depth, std::int64_t step = 400)
{
  for (std::int64_t x = step / 2; x < kLength; x += step)
  {
    addSounding(chart, {x, std::lround(curve(static_cast<double>(x)) + offset)}, depth);
  }
}

// A coast from left to right with land up to y = landY.
void addCoast(SparseChart &chart, const Line &coast, std::int64_t landY, WallType type = WallType::Coastline)
{
  chart.walls.push_back({coast, type, type == WallType::Quay ? 3.0 : 0.0});
  Line ring = coast;
  ring.push_back({coast.back().x, landY});
  ring.push_back({coast.front().x, landY});
  ring.push_back(coast.front());
  chart.land.push_back(LandArea{lineSegments(ring)});
}

// Two 2 m isobaths 120 m apart with soundings of 6 m between them and 1 m outside.
SparseChart pairChart(const Curve &curve, std::int64_t link = 40)
{
  SparseChart chart;
  addIsobath(chart, 2.0, along(curve, 60.0, 0, kLength, link));
  addIsobath(chart, 2.0, along(curve, -60.0, 0, kLength, link));
  addSoundings(chart, curve, 0.0, 6.0);
  addSoundings(chart, curve, 400.0, 1.0);
  addSoundings(chart, curve, -400.0, 1.0);
  return chart;
}

std::vector<const IsobathPair *> channelsOf(const std::vector<IsobathPair> &pairs)
{
  std::vector<const IsobathPair *> out;
  for (std::size_t i = 0; i < pairs.size(); ++i)
  {
    if (pairs[i].channel == static_cast<int>(i))
    {
      out.push_back(&pairs[i]);
    }
  }
  return out;
}

bool near(double a, double b, double tolerance) { return std::fabs(a - b) <= tolerance; }

// Exactly one channel, about as long as asked.
bool oneChannel(const std::vector<IsobathPair> &pairs, double lengthM)
{
  const std::vector<const IsobathPair *> channels = channelsOf(pairs);
  return channels.size() == 1 && near(channels[0]->lengthM, lengthM, 0.08 * lengthM);
}

std::string exported(const SparseChart &chart)
{
  std::ostringstream out;
  writeIsobathPairs(out, findIsobathPairs(chart));
  return out.str();
}

void moveEverything(SparseChart &chart, const std::function<Point(Point)> &to)
{
  const auto moveAll = [&](std::vector<Segment> &segs)
  { std::for_each(segs.begin(), segs.end(), [&](Segment &s) { s = {to(s.a), to(s.b)}; }); };
  std::for_each(chart.contours.begin(), chart.contours.end(), [&](Contour &c) { moveAll(c.segments); });
  std::for_each(chart.land.begin(), chart.land.end(), [&](LandArea &l) { moveAll(l.boundary); });
  std::for_each(chart.soundings.begin(), chart.soundings.end(), [&](Sounding &s) { s.pos = to(s.pos); });
  for (Wall &wall : chart.walls)
  {
    std::transform(wall.line.begin(), wall.line.end(), wall.line.begin(), to);
  }
}

Point turned(Point p, double degrees)
{
  const double t = degrees * 3.14159265358979323846 / 180.0;
  const double x = static_cast<double>(p.x), y = static_cast<double>(p.y);
  return {std::lround(x * std::cos(t) - y * std::sin(t)), std::lround(x * std::sin(t) + y * std::cos(t))};
}

// Coast, then a quay, then a 2 m isobath on the north side; a 2 m isobath along the south side.
SparseChart changingBankChart()
{
  SparseChart chart;
  addCoast(chart, along(straight, 60.0, 0, 1400), 2000);
  addCoast(chart, along(straight, 60.0, 1400, 2600), 2000, WallType::Quay);
  addIsobath(chart, 2.0, along(straight, 60.0, 2600, kLength));
  addIsobath(chart, 2.0, along(straight, -60.0));
  addSoundings(chart, straight, 0.0, 7.0);
  addSoundings(chart, straight, -400.0, 1.0);
  return chart;
}

} // namespace

LL_TEST(isobath_pair_straight_and_winding_is_one_channel)
{
  CHECK(oneChannel(findIsobathPairs(pairChart(straight)), 4000.0));
  const std::vector<IsobathPair> pairs = findIsobathPairs(pairChart(winding));
  CHECK(channelsOf(pairs).size() == 1);
  CHECK(pairs[0].interior == PairInterior::Deeper);
  CHECK(pairs[0].deeperSoundings == 10 && pairs[0].shallowerSoundings == 0);
  CHECK(pairs[0].nearOpen && pairs[0].farOpen);
  CHECK(
      near(pairs[0].meanWidthM, 108.0, 12.0)); // 120 m measured across the x axis, less where the pair runs at a slant
}

LL_TEST(isobath_pair_ring_has_chart_vertices_only)
{
  const SparseChart chart = pairChart(winding);
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  for (const Point p : pairs.at(0).ring)
  {
    CHECK(std::any_of(chart.contours.begin(), chart.contours.end(),
                      [&](const Contour &c)
                      {
                        return std::any_of(c.segments.begin(), c.segments.end(),
                                           [&](const Segment &s) { return s.a == p || s.b == p; });
                      }));
  }
  CHECK(ringIsSimple(pairs[0].ring));
}

LL_TEST(isobath_pair_sections_cover_the_length)
{
  const std::vector<IsobathPair> pairs = findIsobathPairs(pairChart(winding));
  double at = 0.0;
  for (const PairSection &s : pairs.at(0).sections)
  {
    CHECK(near(s.fromM, at, 1e-9));
    CHECK(s.side == PairInterior::Deeper);
    at = s.toM;
  }
  CHECK(near(at, pairs[0].lengthM, 1e-6));
  // Soundings lie 400 m apart in 120 m of width: some of the length is observed, some follows from its neighbours.
  const auto observed = [](const PairSection &s) { return s.observed; };
  CHECK(std::any_of(pairs[0].sections.begin(), pairs[0].sections.end(), observed));
  CHECK(!std::all_of(pairs[0].sections.begin(), pairs[0].sections.end(), observed));
}

LL_TEST(isobath_pair_does_not_depend_on_position_or_digitizing)
{
  const SparseChart chart = pairChart(winding);
  const IsobathPair base = findIsobathPairs(chart).at(0);
  for (const double degrees : {30.0, 90.0, 217.0})
  {
    SparseChart moved = chart;
    moveEverything(moved, [&](Point p) { return turned(p, degrees); });
    CHECK(oneChannel(findIsobathPairs(moved), base.lengthM));
  }
  SparseChart mirrored = chart;
  moveEverything(mirrored, [](Point p) { return Point{-p.x, p.y}; });
  CHECK(oneChannel(findIsobathPairs(mirrored), base.lengthM));
  CHECK(oneChannel(findIsobathPairs(pairChart(winding, 7)), base.lengthM));
  CHECK(oneChannel(findIsobathPairs(pairChart(winding, 100)), base.lengthM));
}

LL_TEST(isobath_pair_does_not_depend_on_file_order)
{
  SparseChart chart = changingBankChart();
  const std::string first = exported(chart);
  CHECK(first == exported(chart));
  std::reverse(chart.contours.begin(), chart.contours.end());
  std::reverse(chart.soundings.begin(), chart.soundings.end());
  for (Contour &c : chart.contours)
  {
    std::reverse(c.segments.begin(), c.segments.end());
    std::for_each(c.segments.begin(), c.segments.end(), [](Segment &s) { std::swap(s.a, s.b); });
  }
  CHECK(first == exported(chart));
}

LL_TEST(isobath_pair_joined_at_the_head_or_open)
{
  SparseChart chart;
  Line both = along(straight, 60.0);
  std::reverse(both.begin(), both.end());
  const Line south = along(straight, -60.0);
  both.push_back({-50, 0});
  both.insert(both.end(), south.begin(), south.end());
  addIsobath(chart, 2.0, both);
  addSoundings(chart, straight, 0.0, 6.0);
  const std::vector<IsobathPair> closed = findIsobathPairs(chart);
  CHECK(oneChannel(closed, 4000.0));
  CHECK(closed.at(0).nearOpen != closed.at(0).farOpen);

  // The two banks simply end at the head: nothing may be drawn across, although their ends are the nearest to each
  // other.
  const std::vector<IsobathPair> open = findIsobathPairs(pairChart(straight));
  CHECK(open.at(0).nearOpen && open.at(0).farOpen && open.at(0).breaks.empty());
}

LL_TEST(isobath_pair_runs_over_a_short_break_in_a_bank)
{
  SparseChart chart = pairChart(straight);
  Line west = along(straight, -60.0, 0, 1960);
  Line east = along(straight, -60.0, 2000, kLength);
  west.back().y -= 8; // both ends curl away from the channel, as in AU5HIN01
  east.front().y -= 8;
  chart.contours[1].segments = lineSegments(west);
  addIsobath(chart, 2.0, east);
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(oneChannel(pairs, 4000.0));
  CHECK(pairs.at(0).breaks.size() == 1);
}

LL_TEST(isobath_pair_levels_going_down_are_one_channel)
{
  SparseChart chart = pairChart(winding);
  addIsobath(chart, 5.0, along(winding, 25.0));
  addIsobath(chart, 5.0, along(winding, -25.0));
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(channelsOf(pairs).size() == 1);
  CHECK(std::count_if(pairs.begin(), pairs.end(), [](const IsobathPair &p) { return p.channel == 0; }) == 2);
}

LL_TEST(isobath_pair_ridge_is_not_a_channel)
{
  SparseChart chart = pairChart(straight);
  for (Sounding &s : chart.soundings)
  {
    s.depth = s.depth > 2.0 ? 1.0 : 6.0;
  }
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(channelsOf(pairs).empty());
  CHECK(pairs.size() == 1 && pairs[0].interior == PairInterior::Shallower);
}

LL_TEST(isobath_pair_without_depths_is_unknown)
{
  SparseChart chart = pairChart(straight);
  chart.soundings.clear();
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(channelsOf(pairs).empty());
  CHECK(pairs.size() == 1 && pairs[0].interior == PairInterior::Unknown);
}

LL_TEST(isobath_pair_with_a_bar_says_where)
{
  SparseChart chart = pairChart(straight);
  addSounding(chart, {2000, 10}, 1.5); // a bar that the chart draws no isobath around
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(channelsOf(pairs).size() == 1);
  CHECK(pairs.at(0).interior == PairInterior::Both);
  const auto deeper = [](const PairSection &s) { return s.side == PairInterior::Deeper; };
  CHECK(deeper(pairs[0].sections.front()) && deeper(pairs[0].sections.back()));
  CHECK(!std::all_of(pairs[0].sections.begin(), pairs[0].sections.end(), deeper));
}

LL_TEST(isobath_pair_side_pool_and_shoal_do_not_name_the_channel)
{
  SparseChart chart = pairChart(straight);
  Line bank = along(straight, 60.0, 0, 1960);
  const Line rest = along(straight, 60.0, 2040, kLength);
  bank.insert(bank.end(), {{1960, 160}, {1850, 200}, {1850, 330}, {2150, 330}, {2150, 200}, {2040, 160}});
  bank.insert(bank.end(), rest.begin(), rest.end());
  chart.contours[0].segments = lineSegments(bank);
  addSounding(chart, {2000, 270}, 1.0); // in the pool
  addIsobath(chart, 2.0, {{3000, 0}, {3015, 15}, {3030, 0}, {3015, -15}, {3000, 0}});
  addSounding(chart, {3015, 1}, 1.0); // on a charted shoal
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(channelsOf(pairs).size() == 1);
  CHECK(pairs.at(0).interior == PairInterior::Deeper);
  CHECK(pairs.at(0).shallowerSoundings == 0);
  CHECK(pairs.size() == 2 && pairs[0].onward == std::vector<int>{1} && pairs[1].channel == 0);
}

LL_TEST(isobath_pair_fork_has_three_arms)
{
  // A second channel leaves northwards at x = 2000.
  SparseChart chart = pairChart(straight);
  Line west = along(straight, 60.0, 0, 1940);
  Line east = along(straight, 60.0, 2060, kLength);
  for (std::int64_t y = 100; y <= 2000; y += 40)
  {
    west.push_back({1940, y});
    east.insert(east.begin(), {2060, y});
  }
  chart.contours[0].segments = lineSegments(west);
  addIsobath(chart, 2.0, east);
  addSounding(chart, {2000, 700}, 6.0);
  addSounding(chart, {2000, 1500}, 6.0);
  CHECK(channelsOf(findIsobathPairs(chart)).size() == 3);
}

LL_TEST(isobath_pair_slope_between_levels_is_not_a_channel)
{
  SparseChart chart;
  addIsobath(chart, 2.0, along(winding, 60.0));
  addIsobath(chart, 5.0, along(winding, -60.0));
  addSoundings(chart, winding, 0.0, 3.5);
  addSoundings(chart, winding, 400.0, 1.0);
  addSoundings(chart, winding, -400.0, 9.0);
  CHECK(findIsobathPairs(chart).empty());
}

LL_TEST(isobath_pair_coast_above_a_deeper_isobath_is_not_a_channel)
{
  SparseChart chart;
  addCoast(chart, along(winding, 60.0), 2000);
  addIsobath(chart, 5.0, along(winding, -60.0));
  addSoundings(chart, winding, 0.0, 3.0);
  addSoundings(chart, winding, -400.0, 9.0);
  CHECK(channelsOf(findIsobathPairs(chart)).empty());
}

LL_TEST(isobath_pair_coast_and_isobath_are_walls_of_a_channel)
{
  SparseChart chart;
  addCoast(chart, along(winding, 60.0), 2000);
  addIsobath(chart, 2.0, along(winding, -60.0));
  addSoundings(chart, winding, 0.0, 6.0);
  addSoundings(chart, winding, -400.0, 1.0);
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(channelsOf(pairs).size() == 1);
  const auto &banks = pairs.at(0).banks;
  CHECK(std::max(banks[0].shore, banks[1].shore) > 0.99 && std::max(banks[0].ofLevel, banks[1].ofLevel) > 0.99);
}

LL_TEST(isobath_pair_stays_one_where_the_bank_changes)
{
  const std::vector<IsobathPair> pairs = findIsobathPairs(changingBankChart());
  CHECK(oneChannel(pairs, 4000.0));
}

// Coast, 0, 2 and 5 m on the north side, coast and 0 m on the south side.
LL_TEST(isobath_pair_walls_need_not_match)
{
  SparseChart chart;
  addCoast(chart, along(winding, 200.0), 2000);
  addCoast(chart, along(winding, -140.0), -2000);
  addIsobath(chart, 0.0, along(winding, 150.0));
  addIsobath(chart, 2.0, along(winding, 110.0));
  addIsobath(chart, 5.0, along(winding, 70.0));
  addIsobath(chart, 0.0, along(winding, -90.0));
  addSoundings(chart, winding, 0.0, 9.0);
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(channelsOf(pairs).size() == 1);
  CHECK(std::count_if(pairs.begin(), pairs.end(), [](const IsobathPair &p) { return p.channel == 0; }) >= 3);
}

LL_TEST(isobath_pair_depth_does_not_speak_past_a_loose_end)
{
  // A 2 m isobath that ends in the middle between two quays. Its south side is deep; nothing is charted north of it.
  SparseChart chart;
  addCoast(chart, along(straight, 100.0), 2000);
  addIsobath(chart, 2.0, along(straight, 0.0, 0, 3000));
  addSounding(chart, {3800, 0}, 6.0);
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(channelsOf(pairs).empty());
}

LL_TEST(isobath_pair_depth_behind_a_loose_end_names_no_channel)
{
  // The isobath stops half-way close to the north shore; the banks go on. The only depth lies beyond the end, on the
  // side that the isobath kept apart, so nothing says which side of the isobath is deep.
  SparseChart chart;
  addCoast(chart, along(straight, 60.0), 2000);
  addCoast(chart, along(straight, -60.0), -2000);
  addIsobath(chart, 2.0, along(straight, 50.0, 0, 2000));
  addSounding(chart, {3800, 55}, 6.0);
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(std::none_of(pairs.begin(), pairs.end(), [](const IsobathPair &p) { return p.level == 2.0 && goesDown(p); }));
}

LL_TEST(isobath_pair_depth_inside_a_closed_isobath_does_not_name_the_channel)
{
  // The only depth between the banks lies in a closed isobath of the same level: it speaks for that ring alone.
  SparseChart chart;
  addCoast(chart, along(straight, 60.0), 2000);
  addCoast(chart, along(straight, -60.0), -2000);
  addIsobath(chart, 2.0, along(straight, 60.0));
  addIsobath(chart, 2.0, along(straight, -60.0));
  addIsobath(chart, 2.0, {{1950, -20}, {2050, -20}, {2050, 20}, {1950, 20}, {1950, -20}});
  addSounding(chart, {2000, 0}, 6.0);
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(std::none_of(pairs.begin(), pairs.end(), [](const IsobathPair &p) { return p.level == 2.0 && goesDown(p); }));
}

LL_TEST(isobath_pair_basin_is_not_a_channel)
{
  SparseChart chart;
  addIsobath(chart, 2.0, along(straight, 600.0));
  addIsobath(chart, 2.0, along(straight, -600.0));
  addSoundings(chart, straight, 0.0, 6.0);
  const std::vector<IsobathPair> pairs = findIsobathPairs(chart);
  CHECK(pairs.size() == 1 && goesDown(pairs[0]));
  CHECK(channelsOf(pairs).empty());
}
