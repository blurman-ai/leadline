#pragma once

#include <array>
#include <optional>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Weighted local quadratic fit z ≈ a + b·sx + c·sy + d·sx² + e·sx·sy + f·sy² in
// scaled local coordinates s = (p − q)/h. weights aligned with nodes. Returns
// 6 coefficients [a,b,c,d,e,f] or nullopt on <6 nodes / poor conditioning (caller -> P1).
// Common engine: MLS interpolation takes a (value at q); signed curvature — d,e,f.
[[nodiscard]] std::optional<std::array<double, 6>> fitLocalQuad(const TinField &tin, const std::vector<int> &nodes,
                                                                const std::vector<double> &weights, Point q, double h);

} // namespace leadline
