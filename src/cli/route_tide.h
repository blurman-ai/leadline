#pragma once

// #309: tide part of `leadline route`: the curve given by --tide and the windows written from it.

#include <array>
#include <string>

#include "cli/route.h"
#include "routing/passability.h"
#include "routing/tide_curve.h"

namespace leadline::cli
{

[[nodiscard]] const char *modeName(routing::AppraisalMode mode);

// Fixed-precision JSON/CSV number. Negative zero is normalised so a re-run is byte-identical.
[[nodiscard]] std::string num(double v, int precision = 6);

// Reads options.tidePath. Throws std::invalid_argument when it cannot be read or when its datum is not
// options.chartDatum: heights above another datum would shift every clearance.
[[nodiscard]] routing::TideCurve loadTide(const RouteOptions &options);

// Writes the windows of all three modes, apart for "Go only" and "Go or Caution", and prints them as a table.
[[nodiscard]] bool writeTideWindows(const std::string &path, const routing::TideCurve &tide,
                                    const RouteOptions &options,
                                    const std::array<routing::PassabilityField, 3> &fields);

} // namespace leadline::cli
