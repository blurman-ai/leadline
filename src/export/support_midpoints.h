#pragma once

#include <vector>

#include "debug/probe.h"

namespace leadline
{

class ConfidenceField;
struct ConfidenceLayer;
struct TinField;

// How far a straight line between two vertices may be from ConfidenceField::support, on its scale from 0 to 1.
constexpr double kSupportTolerance = 0.05;

// Points halfway along edges where the support is not the straight line between the values of the two ends (#315).
// Every vertex of a naive surface is a charted depth with support 1, so without them the ground between far soundings
// would be painted as sure as the soundings.
//
// The edges of the surface and of the parts it is cut into are halved until the line holds. An edge is halved for both
// of its faces, so the parts fit together. To rebuild them, cut a triangle at the edge whose midpoint comes first in
// the list, from the midpoint to the opposite vertex, and do the same with both halves. The surface itself stays as it
// is: a midpoint lies on it, and depths need none.
[[nodiscard]] std::vector<SupportMidpoint> supportMidpoints(const ConfidenceField &field, const TinField &tin,
                                                            const ConfidenceLayer &layer);

} // namespace leadline
