#pragma once

#include <vector>

#include "tin_field.h"

namespace leadline
{

// Build TinField; depth must be aligned with vertices (assert size).
TinField buildTinField(ConstrainedTriangulation ct, std::vector<double> depth);

} // namespace leadline
