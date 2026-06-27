#pragma once

#include <vector>

#include "tin_field.h"

namespace leadline
{

// Geomorphometry of face: P1-plane gradient + slope + compass aspect. Depth is positive
// downward, so aspect is the direction of DESCENT (downhill = toward greater depth).
struct FaceSlope
{
  double dzdx;   // ∂z/∂x
  double dzdy;   // ∂z/∂y
  double slope;  // atan(|grad z|), radians
  double aspect; // compass [0,360): N(+y)=0, E(+x)=90; -1 if face is flat (no direction)
};

// P1-plane gradient of face: grad z from three corner depths; 2A (denominator) — exact signed
// area (int64, orient2d≠0 for CDT faces guarantees no division-by-zero), field is double.
[[nodiscard]] FaceSlope faceSlope(const TinField &tin, int face);

// Same for all faces (one O(F) pass).
[[nodiscard]] std::vector<FaceSlope> faceSlopes(const TinField &tin);

} // namespace leadline
