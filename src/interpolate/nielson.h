#pragma once

#include <array>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// (B) 1D cubic Hermite on edge — "insert point in edge by spline": value at parameter
// t∈[0,1] from endpoints (zi,zj) and tangents (mi,mj = d/dt at endpoints, typically g·(Vj−Vi)). Building block for (A).
[[nodiscard]] double edgeHermiteZ(double zi, double mi, double zj, double mj, double t);

// (A) Nielson side-vertex C1 interpolant: radial Hermite vertex→opposite side +
// Boolean sum of three operators. Works on ANY triangle (where Coons-quad inapplicable), C1.
// Source (clean-room): Nielson (1979) J.Approx.Theory 25(4):318–336 (construction); blend weights —
// PLOS One (2020) DOI:10.1371/journal.pone.0231617, ω_i=b_i(1−b_j)(1−b_k)/Σ. vgrad — grid units.
[[nodiscard]] double nielsonAt(const TinField &tin, const std::vector<std::array<double, 2>> &vgrad, int face, Point q);

} // namespace leadline
