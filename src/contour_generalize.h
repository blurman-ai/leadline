#pragma once

#include <cstdint>
#include <vector>

#include "contour_extract.h"

namespace leadline
{

// Contour generalization to map scale: stitch unordered marching-squares segments into
// polylines, simplify with Douglas-Peucker (1973) using epsilonGrid tolerance (grid units), return
// segments. CRITICAL (clean-room, originals-exact): DP keeps SUBSET of original vertices —
// no displacement, no new points; integer vertices remain integer. Perpendicular computed exactly in
// __int128 (cross^2 vs eps^2*len^2), no floating-point predicate.
// epsilonGrid <= 0 → contour unchanged (backward compatibility).
// breakLines/protectMargin: contour vertices within protectMargin (grid units) of any
// break-line segment are NOT simplified (remain DP anchors). Otherwise contour along wall/coastline
// collapses to long edge and CDT builds sliver at constraint (JOURNEY §59). protectMargin <= 0
// or empty breakLines → protection disabled.
// References: Douglas & Peucker 1973; IHO S-4 / S-57 isobath generalization (GLOSSARY).
Contour generalizeContour(const Contour &contour, std::int64_t epsilonGrid, const std::vector<Segment> &breakLines = {},
                          std::int64_t protectMargin = 0);

} // namespace leadline
