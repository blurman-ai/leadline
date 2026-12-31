#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "export/enc_contours.h"

namespace leadline::s57
{
std::string encode(const std::vector<EncContour> &contours, std::string_view filename);
} // namespace leadline::s57
