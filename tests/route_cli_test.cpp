// #242: product CLI `leadline route` on a deterministic synthetic channel chart. The three modes
// must separate exactly as in the Stage-5 appraisal: the conservative DEPARE band blocks RawChart,
// while the advisory surface routes through the 15 m channel, and a re-run is byte-identical.

#include <fstream>
#include <sstream>
#include <string>

#include "chart.h"
#include "chart_reader.h"
#include "chart_writer.h"
#include "cli/route.h"
#include "contour_types.h"
#include "sounding.h"
#include "test_harness.h"
#include "test_scratch.h"

using leadline::DeparePolygon;
using leadline::Point;
using leadline::Segment;
using leadline::Sounding;
using leadline::SparseChart;

namespace
{

// 1 km square, 100 m sounding grid, a 200 m wide 15 m channel at y = 500 between 8 m banks,
// covered by a 10-20 m DEPARE so the raw-chart appraisal reads the shallow 10 m bound.
SparseChart channelChart()
{
  SparseChart chart;
  for (int y = 0; y <= 1000; y += 100)
    for (int x = 0; x <= 1000; x += 100)
      chart.soundings.push_back(Sounding{Point{x, y}, std::abs(y - 500) <= 100 ? 15.0 : 8.0});
  const std::vector<Segment> boundary = {Segment{{0, 0}, {1000, 0}}, Segment{{1000, 0}, {1000, 1000}},
                                         Segment{{1000, 1000}, {0, 1000}}, Segment{{0, 1000}, {0, 0}}};
  chart.depare = {DeparePolygon{10.0, 20.0, boundary}};
  return chart;
}

std::string slurp(const std::string &path)
{
  std::ifstream in(path);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

leadline::cli::RouteOptions channelRouteOptions()
{
  leadline::cli::RouteOptions options;
  options.fromX = 100.0;
  options.fromY = 500.0;
  options.toX = 900.0;
  options.toY = 500.0;
  return options;
}

} // namespace

LL_TEST(route_cli_three_modes_deterministic_exports)
{
  const std::string chartPath = lltest::scratchPath("route_cli_channel.chart");
  leadline::writeChart(channelChart(), chartPath);
  const SparseChart chart = leadline::readChart(chartPath);

  const std::string dirA = lltest::scratchDir("route_cli_a");
  const std::string dirB = lltest::scratchDir("route_cli_b");
  const leadline::cli::RouteOptions options = channelRouteOptions();
  REQUIRE(leadline::cli::runRoute(chart, dirA, options) == 0);
  REQUIRE(leadline::cli::runRoute(chart, dirB, options) == 0);

  const std::string summary = slurp(dirA + "/route_summary.json");
  CHECK(summary.find("ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL") != std::string::npos);
  CHECK(summary.find("\"raw\":{\"found\":false") != std::string::npos);
  CHECK(summary.find("\"advisory\":{\"found\":true") != std::string::npos);
  CHECK(summary.find("\"waypoints\":[]") != std::string::npos); // the blocked raw mode
  CHECK(summary.find("\"chart_bbox\"") != std::string::npos);
  CHECK(summary.find("\"channel_axes\"") != std::string::npos);

  for (const char *mode : {"raw", "naive", "advisory"})
  {
    const std::string name = std::string("/faces_") + mode + ".csv";
    const std::string csv = slurp(dirA + name);
    CHECK(!csv.empty());
    CHECK(csv.rfind("face,x0,y0,x1,y1,x2,y2,effective_depth_m,clearance_m,confidence,status\n", 0) == 0);
    CHECK(csv == slurp(dirB + name)); // byte-identical re-run
  }
  CHECK(summary == slurp(dirB + "/route_summary.json"));
}
