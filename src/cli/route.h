#pragma once

// #242: Stage-5b product CLI `leadline route`. Runs the three appraisal modes (#173) on one chart,
// plans a face-dual route in each, and writes deterministic appraisal exports for
// tools/plot_routing.py. ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL ONLY.

#include <string>

#include "chart.h"
#include "densify.h"
#include "routing/passability_types.h"
#include "routing/route_types.h"

namespace leadline::cli
{

struct RouteOptions
{
  double fromX = 0.0;
  double fromY = 0.0;
  double toX = 0.0;
  double toY = 0.0;
  routing::PassabilityParams passability;
  routing::RouteParams planner;
  SurfaceParams surface;
};

// Parses the options after `route <chart> <outdir>` (argv[4..]). Flags may come in any order; returns
// false on an unknown flag, a malformed or non-finite number, a missing --from/--to, a negative
// draft/UKC, or --low-conf outside (0, 1].
[[nodiscard]] bool parseRouteArgs(int argc, char **argv, RouteOptions &options);

// Writes <outDir>/route_summary.json and <outDir>/faces_<mode>.csv for raw, naive and advisory.
// Returns 0 on success, non-zero when an output cannot be written.
int runRoute(const SparseChart &chart, const std::string &outDir, const RouteOptions &options);

} // namespace leadline::cli
