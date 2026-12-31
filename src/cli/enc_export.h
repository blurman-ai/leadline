#pragma once

#include <string>
#include <vector>

#include "chart.h"
#include "cli/export_cmd.h"
#include "contour_tin.h"

namespace leadline::cli
{
int exportEnc(const SparseChart &chart, const std::vector<IsoLevel> &levels, const std::string &prefix,
              ExportFormat format);
} // namespace leadline::cli
