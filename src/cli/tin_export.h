#pragma once

#include <string>
#include <vector>

#include "cdt.h"
#include "chart.h"

namespace leadline::cli
{

void writeTin(const std::string &path, const leadline::Triangulation &tin, const std::vector<double> &depth,
              const std::vector<leadline::ConstraintSegment> &constrained, const leadline::SparseChart &chart);

} // namespace leadline::cli
