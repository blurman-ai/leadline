#pragma once

#include <string>

#include "chart.h"

namespace leadline
{

// Write integer-coordinate chart in the exact round-trip text format.
void writeChart(const SparseChart &chart, const std::string &path);

} // namespace leadline
