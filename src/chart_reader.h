#pragma once

#include <string>

#include "chart.h"

namespace leadline
{

// Read integer-coordinate chart from the text serialization format.
[[nodiscard]] SparseChart readChart(const std::string &path);

} // namespace leadline
