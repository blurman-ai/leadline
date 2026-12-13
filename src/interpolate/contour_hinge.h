#pragma once

#include <vector>

#include "cdt_input.h"
#include "quantizer.h"
#include "tin_field.h"

namespace leadline
{

// #195 contour-hinge study. Stage 4 hinges every constrained vertex: zero curvature at contours,
// coastlines and walls alike. This module decides, from the chart alone, which vertices keep the hinge.

// True for every original node that is an endpoint of a constraint — the Stage-4 zero-curvature mask.
[[nodiscard]] std::vector<bool> constrainedVertexMask(const CdtInput &in, int origN);

struct ContourHingeParams
{
  bool kinkRelease = false; // release a contour vertex that has a near-C1 P1 contour edge
  double kinkRatio = 0.5;   // near-C1: |g_shallow - g_deep| <= kinkRatio * max(|g_shallow|, |g_deep|)
};

// Zero-curvature mask over all nodes of `in`. Coastlines and walls are always hinged; under
// `params.kinkRelease` a contour vertex is released when some incident contour edge has a face on each
// side across which the P1 gradient is near-C1. Contour edges without a shallow and a deep face stay.
[[nodiscard]] std::vector<bool> contourHingeMask(const CdtInput &in, const TinField &baseTin, const Quantizer &q,
                                                 const ContourHingeParams &params);

// Constrained vertices at which `hinge` drops the Stage-4 zero-curvature condition.
[[nodiscard]] int countReleasedHinges(const std::vector<bool> &hinge, const CdtInput &in, int origN);

} // namespace leadline
