#pragma once

// #309: when the tide opens a route between two points.
//
// ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL — NEVER AUTHORITATIVE NAVIGATION DEPTH
//
// The water level adds the same height to the clearance of every face, so one search answers for every level: the route
// whose shallowest face is deepest (maximum-capacity path, Pollack 1960, Operations Research 8(5):733-736). A route
// exists at a level exactly when that route has clearance there.

#include <cstdint>
#include <vector>

#include "routing/passability.h"
#include "routing/route_types.h"
#include "routing/tide_curve.h"

namespace leadline::routing
{

// Which faces a route may use.
enum class RouteAcceptance : std::uint8_t
{
  GoOnly = 0,     // confidence at or above the cutoff
  GoOrCaution = 1 // any confidence
};

enum class RouteReach : std::uint8_t
{
  Connected = 0,
  EndpointNotOnWater = 1, // start or goal is on land, outside the chart or, for GoOnly, on low confidence
  Separated = 2           // land, walls or, for GoOnly, low confidence part them at any water level
};

struct DeepestRoute
{
  RouteReach reach = RouteReach::Separated;
  double levelNeededM = 0.0; // water level above chart datum at which it has zero clearance beyond the UKC margin
  std::vector<int> faces;    // start -> goal; empty unless Connected
  int shallowestFace = -1;   // where the tide decides
};

// One stretch of time in which the water stands at or above the level needed.
struct TideWindow
{
  std::int64_t openUtcS = 0;
  std::int64_t closeUtcS = 0;
  std::int64_t peakUtcS = 0;
  double peakHeightM = 0.0;
  double clearanceAtPeakM = 0.0; // least clearance on the deepest route then; zero where the window opens and closes
  bool cutAtStart = false;       // already open where the curve starts
  bool cutAtEnd = false;         // still open where the curve ends
};

[[nodiscard]] DeepestRoute deepestRoute(const PassabilityField &field, const RouteRequest &request,
                                        RouteAcceptance acceptance);

[[nodiscard]] std::vector<TideWindow> tideWindows(const TideCurve &curve, double levelNeededM);

} // namespace leadline::routing
