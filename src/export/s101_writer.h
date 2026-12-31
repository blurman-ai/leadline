#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "export/enc_contours.h"

namespace leadline::s101
{
// A standalone advisory, unsigned base dataset. The filename is embedded in DSID.
std::string encode(const std::vector<EncContour> &contours, std::string_view filename);
} // namespace leadline::s101
