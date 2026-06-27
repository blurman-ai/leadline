#pragma once

#include <array>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Bilinearly-blended Coons patch on a triangular face (transfinite, INTERPOLATING the boundary).
// Different from the radial Nielson side-vertex: each side boundary is a cubic Hermite by
// its endpoints and tangents (vgrad·edge), and the three sides are sewn together by the Boolean sum of Coons
// P = P_a ⊕ P_b ⊕ P_c (projector-sum), with barycentric blend functions. On affine data
// reduces to a plane (linearly-exact == P1). Source (clean-room): Coons (1967) MAC-TR-41 (Boolean
// sum / transfinite); Farin (2002) Curves and Surfaces for CAGD, 5th ed. (bilinearly-blended Coons);
// triangular blend adaptation — PLOS One (2020) DOI:10.1371/journal.pone.0231617. vgrad — grid units.
[[nodiscard]] double coonsAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q);

} // namespace leadline
