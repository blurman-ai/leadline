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
// smoothCorners: after DP, round vertices forming corners sharper than 120° (deflection > 60°) by
// pointwise Chaikin corner-cutting (cut points snapped to integer grid; predicates stay exact). Points
// are added ONLY at sharp corners. For the SYNTHETIC test chart, to resemble a real chart's smooth
// isobaths (086 / DECISIONS 2026-06-27) — these are constructed points, do NOT use on real ENC contours.
// References: Douglas & Peucker 1973; Chaikin 1974; IHO S-4 / S-57 isobath generalization (GLOSSARY).
Contour generalizeContour(const Contour &contour, std::int64_t epsilonGrid, const std::vector<Segment> &breakLines = {},
                          std::int64_t protectMargin = 0, bool smoothCorners = false);

// Stitch unordered marching-squares segments into ordered polylines (open arcs + closed rings; a
// closed ring comes back with front() == back()). Exact integer endpoint matching, deterministic in
// segment order. Shared by generalization and the contour graph (task 092) — one stitcher, no twin.
[[nodiscard]] std::vector<std::vector<Point>> stitchSegments(const std::vector<Segment> &segs);

} // namespace leadline
