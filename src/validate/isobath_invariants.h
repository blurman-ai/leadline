#pragma once

#include <vector>

#include "chart.h"
#include "contour_tin.h"
#include "tin_field.h"

namespace leadline
{

// Measured state of the two hard isobath invariants (#151). Both must be zero:
// - danglingInteriorEnds: degree-1 isobath endpoints in open water. A degree-1 end is allowed
//   only on a TIN boundary edge, a WALL edge, or the LNDARE land-mask boundary.
// - isobathOnLand: underwater (L > 0) segments whose midpoint or endpoint lies inside an
//   LNDARE land polygon.
struct IsobathInvariantStats
{
  long levels = 0;
  long segments = 0;
  long endpoints = 0;
  long danglingInteriorEnds = 0;
  long isobathOnLand = 0;
};

// Check the extracted isobaths against the TIN topology and the chart's LNDARE land. The land
// mask is recomputed from (tin, chart); pass a precomputed one through landMask when the caller
// already has it (empty = compute).
[[nodiscard]] IsobathInvariantStats checkIsobathInvariants(const TinField &tin, const SparseChart &chart,
                                                           const std::vector<IsoLevel> &isos,
                                                           const std::vector<bool> &landMask = {});

} // namespace leadline
