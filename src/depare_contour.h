#pragma once

#include <vector>

#include "chart.h"
#include "contour_extract.h"

namespace leadline
{

// Reconstruct isobaths from depth areas (DEPARE) when explicit DEPCNT is absent/sparse.
// Edge SHARED by exactly two areas with ranges [a,b] and [b,c] — isobath at level
// b = min(DRVAL2) = max(DRVAL1) (IHO S-57 UOC ed.4.1.0 §5.4.3; S-58 ed.6.1.0 Check 1771).
// One-sided edges (shore/frame) and edges with non-matching ranges (S-58 Check 44)
// produce NO isobaths. Edge matching is exact integer (endpoints on grid), no tolerance.
std::vector<Contour> contoursFromDepare(const std::vector<DeparePolygon> &depare);

} // namespace leadline
