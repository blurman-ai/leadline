#pragma once

#include <string>
#include <vector>

#include "chart.h"
#include "contour_tin.h"

namespace leadline::cli
{
int exportS101(const SparseChart &chart, const std::vector<IsoLevel> &levels, const std::string &prefix);
} // namespace leadline::cli
