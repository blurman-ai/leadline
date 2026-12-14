#pragma once

#include <string>

#include "chart.h"

namespace leadline
{

// Text serialization of chart. Coordinates integer (exact); double with precision 17 (round-trip).
void writeChart(const SparseChart &chart, const std::string &path);
SparseChart readChart(const std::string &path);

} // namespace leadline
