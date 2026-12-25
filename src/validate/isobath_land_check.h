#pragma once

#include <vector>

#include "contour_tin.h"

namespace leadline
{

struct LandArea;

// How many segments of the levels below 0 m run over charted land. Asks the land polygons alone, no face and no mask,
// so a fault of the slicing cannot hide itself. Where a segment meets the boundary of the land is decided by exact
// signs on the coordinates as written; a part counts if it is inside by more than the rounding of these coordinates.
[[nodiscard]] long isobathSegmentsOnLand(const std::vector<LandArea> &land, const std::vector<IsoLevel> &isos);

} // namespace leadline
