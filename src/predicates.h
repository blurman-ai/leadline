#pragma once

#include "point.h"

namespace leadline
{

// Exact sign of orientation of triple (a, b, c):
//   > 0  -- c is left of directed ab (counter-clockwise, CCW);
//   < 0  -- c is right (clockwise, CW);
//   = 0  -- a, b, c are collinear.
// Computed in __int128 integers -> sign is mathematically exact (no double/epsilon).
[[nodiscard]] int orient2d(const Point &a, const Point &b, const Point &c);

// Exact sign of position d relative to circle through a, b, c (a, b, c given CCW):
//   > 0  -- d inside circle;
//   < 0  -- d outside;
//   = 0  -- d on circle.
// Exact when |coords| <= kGridMax (see grid.h, DECISIONS.md).
[[nodiscard]] int inCircle(const Point &a, const Point &b, const Point &c, const Point &d);

} // namespace leadline
