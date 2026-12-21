#pragma once

// Result carriers of the Stage-5a face-dual route planner (#173).
//
// ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL — NEVER AUTHORITATIVE NAVIGATION DEPTH

#include <array>
#include <vector>

#include "routing/passability_types.h"

namespace leadline::routing
{

struct RouteParams
{
  // Advisory-mode penalty on low-confidence faces. Ignored in RawChart/Naive, which carry no
  // uncertainty measure and therefore use 0.
  double cautionPenalty = 2.0;
};

// Start and goal in world metres of the chart frame.
struct RouteRequest
{
  double startX = 0.0;
  double startY = 0.0;
  double goalX = 0.0;
  double goalY = 0.0;
};

// Minimum-cost route over TIN faces. `faces` is the ordered face sequence start -> goal; the
// parallel arrays carry each face's centroid (world m), clearance and confidence. An empty route
// with found = false means the start/goal is unreachable: NoGo, outside the TIN, or cut off by
// walls/land.
struct RouteResult
{
  bool found = false;
  std::vector<int> faces;
  std::vector<std::array<double, 2>> pointsM;
  std::vector<double> clearanceM;
  std::vector<double> confidence;
  double totalCost = 0.0;
  const char *caveat = kAdvisoryCaveat;
};

} // namespace leadline::routing
