// #309: water level and tidal window of the route appraisal. Every curve here is synthetic.

#include <array>
#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "chart.h"
#include "cli/route.h"
#include "cli/route_tide.h"
#include "contour_types.h"
#include "routing/passability.h"
#include "routing/route.h"
#include "routing/tide_curve.h"
#include "routing/tide_window.h"
#include "sounding.h"
#include "test_harness.h"
#include "test_scratch.h"

using namespace leadline;
using namespace leadline::routing;

namespace
{

// 1 km square, a 200 m wide 13 m channel at y = 500 between 8 m banks, all in one 10-20 m depth area.
SparseChart channelChart()
{
  SparseChart chart;
  for (int y = 0; y <= 1000; y += 100)
    for (int x = 0; x <= 1000; x += 100)
      chart.soundings.push_back(Sounding{Point{x, y}, std::abs(y - 500) <= 100 ? 13.0 : 8.0});
  chart.depare = {DeparePolygon{10.0,
                                20.0,
                                {Segment{{0, 0}, {1000, 0}}, Segment{{1000, 0}, {1000, 1000}},
                                 Segment{{1000, 1000}, {0, 1000}}, Segment{{0, 1000}, {0, 0}}}}};
  return chart;
}

constexpr RouteRequest kAlongChannel{100.0, 500.0, 900.0, 500.0};
constexpr std::array<AppraisalMode, 3> kModes = {AppraisalMode::RawChart, AppraisalMode::Naive,
                                                 AppraisalMode::Advisory};

PassabilityParams vessel(double level)
{
  PassabilityParams p; // 12.5 m draught and 1 m margin: 13.5 m of water needed
  p.waterLevelM = level;
  return p;
}

// Low water 0 m at 00:00 and 12:00, high water 3 m at 06:00, straight in between: 0.5 m an hour.
std::string triangleCurve()
{
  std::string text = "KIND synthetic\nSTATION triangle\nSOURCE hand-made for this test\nDATUM MLLW\n";
  for (int h = 0; h <= 24; ++h)
  {
    const int phase = h % 12;
    char row[64];
    std::snprintf(row, sizeof(row), "2027-01-%02dT%02d:00Z %.1f\n", 1 + h / 24, h % 24,
                  0.5 * (phase <= 6 ? phase : 12 - phase));
    text += row;
  }
  return text;
}

TideCurve curveOf(const std::string &text)
{
  std::istringstream in(text);
  return readTideCurve(in);
}

bool refused(const std::string &text, const std::string &reason)
{
  try
  {
    (void)curveOf(text);
  }
  catch (const std::invalid_argument &e)
  {
    return std::string(e.what()).find(reason) != std::string::npos;
  }
  return false;
}

std::string slurp(const std::string &path)
{
  std::ifstream in(path);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

} // namespace

LL_TEST(tide_zero_level_is_the_rule_without_a_level)
{
  const SparseChart chart = channelChart();
  for (const AppraisalMode mode : kModes)
  {
    const PassabilityParams p = vessel(0.0);
    const PassabilityField field = appraiseChart(chart, mode, p);
    for (const FacePassability &f : field.faces)
    {
      if (!f.water)
        continue;
      const double before = f.effectiveDepthM - p.draftM - p.ukcMarginM; // the rule of #173
      CHECK(f.clearanceM == before);
      const PassabilityStatus status = before < 0.0                     ? PassabilityStatus::NoGo
                                       : f.confidence < p.lowConfCutoff ? PassabilityStatus::Caution
                                                                        : PassabilityStatus::Go;
      CHECK(f.status == status);
    }
  }
}

LL_TEST(tide_higher_level_never_closes_a_face)
{
  const SparseChart chart = channelChart();
  for (const AppraisalMode mode : kModes)
  {
    PassabilityField low = appraiseChart(chart, mode, vessel(-1.0));
    std::size_t opened = 0;
    for (const double level : {0.0, 0.5, 1.0, 3.5, 6.0})
    {
      PassabilityField high = appraiseChart(chart, mode, vessel(level));
      REQUIRE(high.faces.size() == low.faces.size());
      for (std::size_t f = 0; f < high.faces.size(); ++f)
      {
        CHECK(high.faces[f].status >= low.faces[f].status);
        CHECK(high.faces[f].effectiveDepthM == low.faces[f].effectiveDepthM); // the seabed does not move
        CHECK(high.faces[f].confidence == low.faces[f].confidence);
        opened += high.faces[f].status > low.faces[f].status ? 1 : 0;
      }
      low = std::move(high);
    }
    CHECK(opened > 0);
  }
}

LL_TEST(tide_window_matches_the_hand_computed_one)
{
  // Level 1.75 m on a slope of 0.5 m/h: 3 h 30 min after low water, and as long before the next.
  const std::vector<TideWindow> w = tideWindows(curveOf(triangleCurve()), 1.75);
  REQUIRE(w.size() == 2);
  CHECK(formatUtc(w[0].openUtcS) == "2027-01-01T03:30Z");
  CHECK(formatUtc(w[0].peakUtcS) == "2027-01-01T06:00Z");
  CHECK(formatUtc(w[0].closeUtcS) == "2027-01-01T08:30Z");
  CHECK(w[0].peakHeightM == 3.0);
  CHECK(w[0].clearanceAtPeakM == 1.25);
  CHECK(!w[0].cutAtStart && !w[0].cutAtEnd);
  CHECK(formatUtc(w[1].openUtcS) == "2027-01-01T15:30Z");
  CHECK(formatUtc(w[1].closeUtcS) == "2027-01-01T20:30Z");

  CHECK(tideWindows(curveOf(triangleCurve()), 3.01).empty());
  const std::vector<TideWindow> touch = tideWindows(curveOf(triangleCurve()), 3.0);
  REQUIRE(touch.size() == 2);
  CHECK(touch[0].openUtcS == touch[0].closeUtcS);
  const std::vector<TideWindow> always = tideWindows(curveOf(triangleCurve()), -0.5);
  REQUIRE(always.size() == 1);
  CHECK(always[0].cutAtStart && always[0].cutAtEnd);
}

LL_TEST(tide_level_needed_is_where_the_planner_starts_to_find_a_route)
{
  const SparseChart chart = channelChart();
  const std::array<double, 3> needed = {3.5, 0.5, 0.5}; // 13.5 m against the band of 10 m and the bed of 13 m
  for (std::size_t m = 0; m < kModes.size(); ++m)
  {
    const PassabilityField datum = appraiseChart(chart, kModes[m], vessel(0.0));
    const DeepestRoute route = deepestRoute(datum, kAlongChannel, RouteAcceptance::GoOrCaution);
    REQUIRE(route.reach == RouteReach::Connected);
    CHECK(std::abs(route.levelNeededM - needed[m]) < 1e-9);
    REQUIRE(route.shallowestFace >= 0);
    CHECK(std::abs(datum.faces[static_cast<std::size_t>(route.shallowestFace)].clearanceM + needed[m]) < 1e-9);
    const double at = route.levelNeededM;
    CHECK(!planRoute(appraiseChart(chart, kModes[m], vessel(at - 0.01)), RouteParams{}, kAlongChannel).found);
    CHECK(planRoute(appraiseChart(chart, kModes[m], vessel(at + 0.01)), RouteParams{}, kAlongChannel).found);
    // The answer does not depend on the level the field was appraised at.
    const PassabilityField raised = appraiseChart(chart, kModes[m], vessel(2.0));
    CHECK(deepestRoute(raised, kAlongChannel, RouteAcceptance::GoOrCaution).levelNeededM == at);
  }
}

LL_TEST(tide_go_only_does_not_use_low_confidence)
{
  PassabilityField field = appraiseChart(channelChart(), AppraisalMode::Advisory, vessel(0.0));
  const DeepestRoute any = deepestRoute(field, kAlongChannel, RouteAcceptance::GoOrCaution);
  REQUIRE(any.faces.size() > 2);
  for (FacePassability &f : field.faces)
    f.confidence = 1.0;
  CHECK(deepestRoute(field, kAlongChannel, RouteAcceptance::GoOnly).levelNeededM == any.levelNeededM);
  for (FacePassability &f : field.faces)
    f.confidence = 0.1;
  CHECK(deepestRoute(field, kAlongChannel, RouteAcceptance::GoOnly).reach == RouteReach::EndpointNotOnWater);
  field.faces[static_cast<std::size_t>(any.faces.front())].confidence = 1.0;
  field.faces[static_cast<std::size_t>(any.faces.back())].confidence = 1.0;
  CHECK(deepestRoute(field, kAlongChannel, RouteAcceptance::GoOnly).reach == RouteReach::Separated);
  CHECK(deepestRoute(field, {100.0, 500.0, 5000.0, 500.0}, RouteAcceptance::GoOrCaution).reach ==
        RouteReach::EndpointNotOnWater);
}

LL_TEST(tide_wall_parts_the_water_at_any_level)
{
  SparseChart chart = channelChart();
  Wall wall;
  wall.line = {{400, 400}, {600, 400}, {600, 600}, {400, 600}, {400, 400}};
  chart.walls = {wall};
  const PassabilityField field = appraiseChart(chart, AppraisalMode::Advisory, vessel(20.0));
  CHECK(deepestRoute(field, {100.0, 500.0, 500.0, 500.0}, RouteAcceptance::GoOrCaution).reach == RouteReach::Separated);
}

LL_TEST(tide_curve_reader_refuses_with_the_reason)
{
  const std::string head = "KIND synthetic\nSTATION s\nSOURCE t\nDATUM MLLW\n";
  const std::string a = "2027-01-01T00:00Z 1.0\n";
  CHECK(curveOf(head + a + "2027-01-01T01:00Z 2.0\n").samples.size() == 2);
  CHECK(refused(head + a, "fewer than two"));
  CHECK(refused("KIND synthetic\nSTATION s\nSOURCE t\n" + a + "2027-01-01T01:00Z 2\n", "DATUM"));
  CHECK(refused("KIND guess\nSTATION s\nSOURCE t\nDATUM MLLW\n" + a, "'guess'"));
  CHECK(refused(head + a + a, "does not increase"));
  CHECK(refused(head + a + "2027-01-01T06:00Z 2.0\n", "more than an hour"));
  CHECK(refused(head + a + "2027-01-01T00:30Z\n", "no single height"));
  CHECK(refused(head + a + "2027-01-01T00:30Z nan\n", "no single height"));
  CHECK(refused(head + "2027-02-29T00:00Z 1.0\n", "no such date"));
  CHECK(refused(head + "2027-01-01 00:00 1.0\n", "is not YYYY"));
  CHECK(parseUtc("1970-01-02T00:01Z") == 86460);
  CHECK(formatUtc(parseUtc("2028-02-29T23:59Z")) == "2028-02-29T23:59Z");
  CHECK(formatUtc(parseUtc("1969-12-31T23:00Z")) == "1969-12-31T23:00Z");
}

LL_TEST(tide_cli_writes_windows_and_refuses_another_datum)
{
  const std::string curvePath = lltest::scratchPath("triangle.tide");
  std::ofstream(curvePath) << triangleCurve();
  cli::RouteOptions options;
  options.fromX = kAlongChannel.startX;
  options.fromY = kAlongChannel.startY;
  options.toX = kAlongChannel.goalX;
  options.toY = kAlongChannel.goalY;
  options.tidePath = curvePath;
  options.chartDatum = "LAT";
  bool refusedDatum = false;
  try
  {
    (void)cli::loadTide(options);
  }
  catch (const std::invalid_argument &e)
  {
    const std::string what = e.what();
    refusedDatum = what.find("MLLW") != std::string::npos && what.find("LAT") != std::string::npos;
  }
  CHECK(refusedDatum);

  options.chartDatum = "MLLW";
  const TideCurve tide = cli::loadTide(options);
  const std::string dir = lltest::scratchDir("route_tide");
  REQUIRE(cli::runRoute(channelChart(), dir, options, &tide) == 0);
  const std::string json = slurp(dir + "/tide_windows.json");
  CHECK(json.find("\"kind\":\"synthetic\"") != std::string::npos);
  CHECK(json.find("\"datum\":\"MLLW\"") != std::string::npos);
  CHECK(json.find("\"chart_datum\":\"MLLW\"") != std::string::npos);
  // The band needs 3.5 m and the tide gives 3; the bed needs 0.5 m, there from one hour after low water.
  CHECK(json.find("\"raw\":{\"go_only\":{\"reach\":\"connected\",\"level_needed_m\":3.500000,\"shallowest\":[") !=
        std::string::npos);
  CHECK(json.find(",10.000000,1.000000],\"windows\":[]}") != std::string::npos);
  CHECK(json.find("\"open\":\"2027-01-01T01:00Z\",\"close\":\"2027-01-01T11:00Z\"") != std::string::npos);
}
