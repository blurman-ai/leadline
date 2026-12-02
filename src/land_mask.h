#pragma once

#include <vector>

#include "chart.h"
#include "tin_field.h"

namespace leadline
{

// Even-odd ray-cast over the boundary segments of one LandArea; inside ANY area → land.
// The segment list may hold an exterior ring plus interior holes: even-odd excludes the holes.
[[nodiscard]] bool pointInLand(const std::vector<LandArea> &land, Point q);
[[nodiscard]] bool pointInLand(const std::vector<LandArea> &land, double x, double y);

// Face mask for underwater isobath extraction: true = face overlaps charted LNDARE land and must
// not carry an L > 0 contour. A face is masked when its centroid, any vertex, or any edge midpoint
// lies on land (conservative: a face straddling the coastline is cut too, so isobaths terminate at
// the land boundary instead of spiking inside a land polygon). size == triangles.size().
[[nodiscard]] std::vector<bool> landFaceMask(const TinField &tin, const SparseChart &chart);

} // namespace leadline
