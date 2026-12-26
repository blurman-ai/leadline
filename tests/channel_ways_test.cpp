#include <algorithm>
#include <cstdint>
#include <vector>

#include "chart_reader.h"
#include "densify.h"
#include "geomorph/channel_middle.h"
#include "geomorph/channel_net.h"
#include "geomorph/channel_ways.h"
#include "geomorph/charted_faces.h"
#include "geomorph/charted_lines.h"
#include "geomorph/isobath_channels.h"
#include "stage4.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

constexpr double kLevel = 10.0;

std::vector<Point> dense(const std::vector<Point> &corners)
{
  std::vector<Point> out{corners.front()};
  for (std::size_t i = 1; i < corners.size(); ++i)
  {
    const Point a = corners[i - 1];
    const Point b = corners[i];
    const auto n = static_cast<std::int64_t>(dist(a, b) / 100.0);
    for (std::int64_t k = 1; k <= n; ++k)
    {
      out.push_back({a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n});
    }
  }
  return out;
}

// A channel between two banks, open at both ends.
IsobathPair between(const std::vector<Point> &bank, const std::vector<Point> &other)
{
  IsobathPair out;
  out.level = kLevel;
  out.channel = 0;
  out.nearOpen = out.farOpen = true;
  out.ring = dense(bank);
  out.farEnd = out.ring.size();
  const std::vector<Point> back = dense(other);
  out.ring.insert(out.ring.end(), back.begin(), back.end());
  return out;
}

// The water runs around the west end of an island: past it in the north and in the south, and west of it is a basin
// with its end at `west` that lies between two parts of the shore.
IsobathPair aroundAnIsland(std::int64_t west)
{
  return between({{6000, 3000}, {west, 3000}, {west, 0}, {6000, 0}},
                 {{6000, 1000}, {3500, 1000}, {3500, 2000}, {6000, 2000}});
}

double shallowInTheNorth(Point a, Point b) { return a.x + b.x > 6800 && a.y + b.y > 3400 ? 20.0 : 100.0; }

// 4000 long and 400 wide, with an arm 300 wide in the south.
IsobathPair withArm(std::int64_t length)
{
  return between({{4000, 400}, {0, 400}}, {{0, 0}, {1900, 0}, {1900, -length}, {2200, -length}, {2200, 0}, {4000, 0}});
}

double shallowInTheEast(Point a, Point b) { return a.x + b.x > 4400 ? 12.0 : 40.0; }

double flat(Point /*a*/, Point /*b*/) { return kLevel; }

bool reaches(const ChannelMiddle &line, Point p, double within)
{
  return dist(line.at.front(), p) < within || dist(line.at.back(), p) < within;
}

bool isMiddle(const std::vector<ChannelWay> &ways, const IsobathPair &pair)
{
  return ways.size() == 1 && ways.front().middle.at == channelMiddle(pair).at && ways.front().frontOpen &&
         ways.front().backOpen;
}

} // namespace

LL_TEST(channel_line_goes_on_into_the_basin_beside_an_island)
{
  const std::vector<ChannelWay> ways = channelWays(aroundAnIsland(-2500), shallowInTheNorth);
  CHECK(ways.size() == 2U);
  CHECK(reaches(ways.front().middle, {6000, 500}, 200.0));
  CHECK(std::any_of(ways.front().middle.at.begin(), ways.front().middle.at.end(), [](Point p) { return p.x < 0; }));
  CHECK(reaches(ways.back().middle, {6000, 2500}, 200.0));
  CHECK(std::none_of(ways.back().middle.at.begin(), ways.back().middle.at.end(), [](Point p) { return p.x < 1500; }));
}

LL_TEST(channel_line_goes_on_into_an_arm_with_one_bank)
{
  const std::vector<ChannelWay> ways = channelWays(withArm(1500), shallowInTheEast);
  CHECK(ways.size() == 2U);
  CHECK(reaches(ways.front().middle, {0, 200}, 100.0));
  CHECK(reaches(ways.front().middle, {2050, -1500}, 200.0));
  CHECK(reaches(ways.back().middle, {4000, 200}, 100.0));
  CHECK(reaches(ways.back().middle, {2050, 200}, 200.0));
}

LL_TEST(channel_line_passes_a_cove_however_deep)
{
  CHECK(isMiddle(channelWays(withArm(200), shallowInTheEast), withArm(200)));
  CHECK(isMiddle(channelWays(aroundAnIsland(2000), shallowInTheNorth), aroundAnIsland(2000)));
}

LL_TEST(channel_line_keeps_to_the_channel_where_the_chart_tells_no_depth)
{
  CHECK(isMiddle(channelWays(withArm(1500), flat), withArm(1500)));
}

LL_TEST(channel_line_stays_between_open_ends_however_long_the_arm)
{
  CHECK(isMiddle(channelWays(withArm(3000), flat), withArm(3000)));
}

LL_TEST(channel_that_ends_is_the_branch_of_an_arm_where_the_water_goes_on)
{
  // The arm is shorter than what is left of the channel in the west.
  IsobathPair pair = withArm(1000);
  pair.farOpen = false;
  CHECK(channelWays(pair, flat).size() == 1U);
  for (std::size_t i = pair.farEnd; i + 1 < pair.ring.size(); ++i)
  {
    if (pair.ring[i].y == -1000 && pair.ring[i + 1].y == -1000)
    {
      pair.openSteps.push_back(i);
    }
  }
  const std::vector<ChannelWay> ways = channelWays(pair, flat);
  CHECK(ways.size() == 2U);
  CHECK(reaches(ways.front().middle, {2050, -1000}, 200.0));
  CHECK(ways.front().frontOpen && ways.front().backOpen);
  CHECK(ways.back().frontOpen != ways.back().backOpen);
}

LL_TEST(channel_that_ends_before_a_longer_arm_is_the_branch)
{
  IsobathPair pair = withArm(3000);
  pair.farOpen = false;
  const std::vector<ChannelWay> ways = channelWays(pair, flat);
  CHECK(ways.size() == 2U);
  CHECK(reaches(ways.front().middle, {2050, -3000}, 200.0));
}

LL_TEST(channel_line_does_not_turn_into_a_corner_at_its_end)
{
  // The arm leaves 300 before the closed end of the channel in the east, which is 400 wide.
  IsobathPair pair =
      between({{2500, 400}, {0, 400}}, {{0, 0}, {1900, 0}, {1900, -600}, {2200, -600}, {2200, 0}, {2500, 0}});
  pair.nearOpen = false;
  CHECK(channelWays(pair, flat).size() == 1U);
  CHECK(channelWays(pair, [](Point a, Point b) { return a.y + b.y <= 0 ? 40.0 : 20.0; }).size() == 2U);
}

LL_TEST(channel_lines_join_at_the_mouth_of_a_deep_arm)
{
  const IsobathPair pair = aroundAnIsland(-2500);
  SparseChart chart;
  std::vector<Segment> bank;
  for (std::size_t i = 0; i + 1 < pair.ring.size(); ++i)
  {
    if (i + 1 != pair.farEnd)
    {
      bank.push_back({pair.ring[i], pair.ring[i + 1]});
    }
  }
  chart.contours.push_back({kLevel, bank});
  for (std::int64_t x = -2000; x <= 5500; x += 500)
  {
    chart.soundings.push_back({{x, 500}, 100.0});
    chart.soundings.push_back({{x, 2500}, x > 3000 ? 20.0 : 100.0});
  }
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const ChartedLines charted(chart, mesh.tin, mesh.tin);
  const ChannelNet net(charted, ChartedFaces(mesh.tin, chart), {pair});
  CHECK(net.lines().size() == 2U);
  const std::vector<Point> &main = net.lines().front().line;
  CHECK(std::any_of(main.begin(), main.end(), [](Point p) { return p.x < 0; }));
  CHECK(net.lines().back().joins == 0);
  CHECK(std::find(main.begin(), main.end(), net.lines().back().line.back()) != main.end());
}
