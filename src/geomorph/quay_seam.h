#pragma once

#include <vector>

#include "geomorph/quay_depths.h"

namespace leadline
{

// Separate the wet fans of a quay without changing any planar triangle. The
// extra nodes are appended, or placed at `firstNew` ahead of the free nodes.
[[nodiscard]] TinField splitQuaySeam(const TinField &tin, const QuayDepths &depths, const std::vector<bool> &land,
                                     int firstNew);

} // namespace leadline
