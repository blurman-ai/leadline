#pragma once

// Stage-5a TIN face-dual route planner (#173).
//
// ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL — NEVER AUTHORITATIVE NAVIGATION DEPTH
//
// Minimum-cost path over the dual graph of water TIN faces (He et al. 2024, Ocean Eng. 312:119172;
// Mannarini et al. 2016 VISIR-I, GMD 9:1597-1625, adapted to a TIN as documented in DECISIONS).
// Across a shared TIN edge only: a wall/coastline constrained edge is strictly impassable, and a
// NoGo or land face is never a node.

#include "routing/passability.h"
#include "routing/route_types.h"

namespace leadline::routing
{

// Deterministic Dijkstra with tie-breaking by face index. Start/goal are located by exact
// locateFace on the field's DCEL. NoGo faces are blocked, Caution is allowed and penalised in
// Advisory mode. Returns found = false when start or goal is blocked or no passable path exists.
[[nodiscard]] RouteResult planRoute(const PassabilityField &field, const RouteParams &params,
                                    const RouteRequest &request);

} // namespace leadline::routing
