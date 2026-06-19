#pragma once

#include "point.h"

namespace leadline
{

// Точный знак ориентации тройки (a, b, c):
//   > 0  -- c слева от направленного ab (против часовой, CCW);
//   < 0  -- c справа (по часовой, CW);
//   = 0  -- a, b, c коллинеарны.
// Вычисляется в целых __int128 -> знак математически точен (без double/epsilon).
[[nodiscard]] int orient2d(const Point &a, const Point &b, const Point &c);

// Точный знак положения d относительно окружности через a, b, c (a, b, c заданы CCW):
//   > 0  -- d внутри окружности;
//   < 0  -- d снаружи;
//   = 0  -- d на окружности.
// Точно при |координаты| <= kGridMax (см. grid.h, DECISIONS.md).
[[nodiscard]] int inCircle(const Point &a, const Point &b, const Point &c, const Point &d);

} // namespace leadline
