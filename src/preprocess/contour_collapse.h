#pragma once

#include <cstdint>

#include "cdt_input.h"

namespace leadline
{

// Collapse statistics: how many degenerate contour edges merged and max displacement of original
// (grid-units, Chebyshev metric). maxDisplacement ALWAYS <= 1 by construction
// (v2-relax, DECISIONS 2026-06-22).
struct CollapseStats
{
  int mergedPairs = 0;
  std::int64_t maxDisplacement = 0;
};

// Pre-CDT pass: merge ADJACENT VERTICES of ONE contour (equal depth, connected by NON-wall
// constrained-edge), separated by <= 1 cell on each axis (Chebyshev <= 1). Such pair forms
// "input needle"—sub-pixel degenerate edge that no Steiner insert fixes (072/075/077).
// Merge removes needle AT SOURCE.
//
// Each node merges at most once per pass -> displacement of any original <= 1 cell (chains don't drift,
// contour doesn't collapse to point). Pair target = node with smaller index (stays in place, second
// moves <= 1). Determinism: order by (min node index). Depth/wall-flags transferred; degenerate
// (zero-length) edges dropped.
//
// Returns new CdtInput (nodes/depths/constraints renumbered) and statistics.
struct CollapseResult
{
  CdtInput input;
  CollapseStats stats;
};

[[nodiscard]] CollapseResult collapseContourNeedles(const CdtInput &in);

} // namespace leadline
