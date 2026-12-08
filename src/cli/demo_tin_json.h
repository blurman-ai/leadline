#pragma once

#include <array>
#include <fstream>
#include <vector>

#include "cdt.h"
#include "point.h"
#include "quantizer.h"

namespace leadline::cli
{

[[nodiscard]] std::array<double, 6> bboxOf(const std::vector<leadline::Point> &v, const std::vector<double> &depth,
                                           const leadline::Quantizer &q);
void emitTinJson(std::ofstream &o, const char *key, const leadline::ConstrainedTriangulation &ct,
                 const std::vector<double> &depth, const leadline::Quantizer &q);

} // namespace leadline::cli
