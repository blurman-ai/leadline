#pragma once

#include <vector>

#include "cdt_input.h"

namespace leadline
{

// #195 contour-hinge study. Stage 4 hinges every constrained vertex: zero curvature at contours,
// coastlines and walls alike. This module owns that mask; per-vertex evidence builds on it.

// True for every original node that is an endpoint of a constraint — the Stage-4 zero-curvature mask.
[[nodiscard]] std::vector<bool> constrainedVertexMask(const CdtInput &in, int origN);

} // namespace leadline
