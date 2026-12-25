// #173: Stage-5a passability appraisal and TIN face-dual route planner.

#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "chart.h"
#include "chart_reader.h"
#include "contour_types.h"
#include "densify.h"
#include "geomorph/confidence.h"
#include "interpolate/sample.h"
#include "routing/passability.h"
#include "routing/route.h"
#include "sounding.h"
#include "test_harness.h"

using leadline::Point;
using leadline::Segment;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::routing::AppraisalMode;
using leadline::routing::appraiseChart;
using leadline::routing::classifyPassability;
using leadline::routing::PassabilityField;
using leadline::routing::PassabilityParams;
using leadline::routing::PassabilityStatus;
using leadline::routing::planRoute;
using leadline::routing::RouteParams;
using leadline::routing::RouteRequest;
using leadline::routing::RouteResult;

namespace
{

// 11 x 11 soundings on a 1 km square, one metre per grid unit (world == grid).
SparseChart squareChart(double depth)
{
  SparseChart chart;
  for (int y = 0; y <= 1000; y += 100)
    for (int x = 0; x <= 1000; x += 100)
      chart.soundings.push_back(Sounding{Point{x, y}, depth});
  return chart;
}

std::vector<Segment> squareBoundary()
{
  return {Segment{{0, 0}, {1000, 0}}, Segment{{1000, 0}, {1000, 1000}}, Segment{{1000, 1000}, {0, 1000}},
          Segment{{0, 1000}, {0, 0}}};
}

// 1 km square with a 200 m wide channel at 15 m between 8 m banks: a route along y = 500 exists.
SparseChart channelChart()
{
  SparseChart chart;
  for (int y = 0; y <= 1000; y += 100)
    for (int x = 0; x <= 1000; x += 100)
      chart.soundings.push_back(Sounding{Point{x, y}, std::abs(y - 500) <= 100 ? 15.0 : 8.0});
  return chart;
}

int faceAt(const PassabilityField &field, double x, double y)
{
  return leadline::locateFace(field.dcel, field.quant.toGrid(x, y), 0);
}

bool sameRoute(const RouteResult &a, const RouteResult &b)
{
  if (a.found != b.found || a.faces != b.faces || a.totalCost != b.totalCost)
    return false;
  return a.pointsM == b.pointsM && a.clearanceM == b.clearanceM && a.confidence == b.confidence;
}

} // namespace

LL_TEST(routing_monotonic_in_draft_and_ukc)
{
  PassabilityParams p;
  int previous = static_cast<int>(PassabilityStatus::Go);
  for (const double draft : {1.0, 5.0, 10.0, 12.5, 14.0, 15.0, 20.0})
  {
    p.draftM = draft;
    const int status = static_cast<int>(classifyPassability(15.0, 0.9, p));
    CHECK(status <= previous);
    previous = status;
  }
  p.draftM = 12.5;
  previous = static_cast<int>(PassabilityStatus::Go);
  for (const double ukc : {0.0, 0.5, 1.5, 2.5, 5.0})
  {
    p.ukcMarginM = ukc;
    const int status = static_cast<int>(classifyPassability(15.0, 0.9, p));
    CHECK(status <= previous);
    previous = status;
  }
}

LL_TEST(routing_low_confidence_is_caution_never_go)
{
  const PassabilityParams p;
  CHECK(classifyPassability(15.0, 0.4, p) == PassabilityStatus::Caution);
  CHECK(classifyPassability(15.0, 0.6, p) == PassabilityStatus::Go);
  CHECK(classifyPassability(10.0, 1.0, p) == PassabilityStatus::NoGo);
}

// The confidence map of #257 may only take Go away: the field the cut was set on (#173) still has to pass, and what is
// not green on the map is not Go.
LL_TEST(routing_confidence_map_never_makes_a_face_go)
{
  int sureOnMapOnly = 0;
  int almostOnMap = 0; // over the cut of #173 on both, not green
  // Isobaths 0.5 m apart in depth and 400 m in the plane. At 800 m the middle of a strip is green on the map, but the
  // field of #173 finds it too far from the lines; at 30 m the survey spacing ends green before that field does.
  for (const double top : {800.0, 30.0})
  {
    SparseChart chart;
    for (int i = 0; i < 4; ++i)
    {
      leadline::Contour line{top + 0.5 * i, {}};
      for (int x = 0; x < 3000; x += 50)
        line.segments.push_back(Segment{{x, 400 * i}, {x + 50, 400 * i}});
      chart.contours.push_back(line);
    }
    PassabilityParams p;
    p.draftM = p.ukcMarginM = 0.0;
    const PassabilityField field = appraiseChart(chart, AppraisalMode::Advisory, p);
    const leadline::SurfaceBuild built = leadline::buildSurface(chart, leadline::surface::kDefaultSurfaceMethod, {});
    const leadline::DistanceConfidence before(chart, built.input, built.originalNodeCount);
    const leadline::ConfidenceField map(chart);
    for (std::size_t f = 0; f < field.faces.size(); ++f)
    {
      const leadline::Point c = leadline::faceCentroid(field.tin, static_cast<int>(f));
      const std::array<double, 2> g{static_cast<double>(c.x), static_cast<double>(c.y)};
      const double z = leadline::baryDepth(field.tin, static_cast<int>(f), c);
      const bool old = before.atGrid(field.tin, static_cast<int>(f), g, z) >= p.lowConfCutoff;
      const double onMap = map.atGrid(field.tin, static_cast<int>(f), g, z);
      const bool green = onMap >= leadline::kSureConfidence;
      CHECK(field.faces[f].status != PassabilityStatus::Go || (old && green));
      sureOnMapOnly += green && !old ? 1 : 0;
      almostOnMap += old && !green && onMap >= p.lowConfCutoff ? 1 : 0;
    }
  }
  CHECK(sureOnMapOnly > 0);
  CHECK(almostOnMap > 0);
}

LL_TEST(routing_wall_is_impassable_between_deep_faces)
{
  SparseChart chart = squareChart(20.0);
  leadline::Wall wall;
  wall.line = {{400, 400}, {600, 400}, {600, 600}, {400, 600}, {400, 400}};
  chart.walls = {wall};
  const PassabilityField field = appraiseChart(chart, AppraisalMode::Advisory);
  const int start = faceAt(field, 100.0, 500.0);
  const int inside = faceAt(field, 500.0, 500.0);
  REQUIRE(start >= 0);
  REQUIRE(inside >= 0);
  CHECK(field.faces[static_cast<std::size_t>(start)].status != PassabilityStatus::NoGo);
  CHECK(field.faces[static_cast<std::size_t>(inside)].status != PassabilityStatus::NoGo);
  const RouteRequest request{100.0, 500.0, 500.0, 500.0};
  CHECK(!planRoute(field, RouteParams{}, request).found);
}

LL_TEST(routing_three_modes_separate_on_depare_band)
{
  SparseChart chart = channelChart();
  chart.depare = {leadline::DeparePolygon{10.0, 20.0, squareBoundary()}};
  PassabilityParams p;
  p.draftM = 12.5;
  p.ukcMarginM = 0.5;
  const RouteRequest request{100.0, 500.0, 900.0, 500.0};

  const PassabilityField raw = appraiseChart(chart, AppraisalMode::RawChart, p);
  const int rawStart = faceAt(raw, 100.0, 500.0);
  REQUIRE(rawStart >= 0);
  CHECK(raw.faces[static_cast<std::size_t>(rawStart)].status == PassabilityStatus::NoGo);
  CHECK(!planRoute(raw, RouteParams{}, request).found);

  const PassabilityField advisory = appraiseChart(chart, AppraisalMode::Advisory, p);
  const RouteResult route = planRoute(advisory, RouteParams{}, request);
  CHECK(route.found);
  CHECK(!route.faces.empty());
  for (std::size_t i = 0; i < route.faces.size(); ++i)
  {
    CHECK(std::isfinite(route.pointsM[i][0]) && std::isfinite(route.pointsM[i][1]));
    CHECK(std::isfinite(route.clearanceM[i]));
    CHECK(std::isfinite(route.confidence[i]) && route.confidence[i] > 0.0 && route.confidence[i] <= 1.0);
  }
}

LL_TEST(routing_deterministic)
{
  SparseChart chart = channelChart();
  chart.depare = {leadline::DeparePolygon{10.0, 20.0, squareBoundary()}};
  PassabilityParams p;
  p.ukcMarginM = 0.5;
  const PassabilityField field = appraiseChart(chart, AppraisalMode::Advisory, p);
  const RouteRequest request{100.0, 500.0, 900.0, 500.0};
  const RouteResult first = planRoute(field, RouteParams{}, request);
  const RouteResult second = planRoute(field, RouteParams{}, request);
  REQUIRE(first.found);
  CHECK(sameRoute(first, second));
}
