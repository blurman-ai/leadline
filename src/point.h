#pragma once

#include <cstdint>

namespace leadline
{

// Точка на целочисленной сетке (2D). Passive data carrier: поля public, без trailing
// underscore. Глубина z вершины TIN хранится отдельно; предикаты работают по x, y.
struct Point
{
  std::int64_t x = 0;
  std::int64_t y = 0;
};

inline bool operator==(const Point &a, const Point &b) { return a.x == b.x && a.y == b.y; }

inline bool operator!=(const Point &a, const Point &b) { return !(a == b); }

} // namespace leadline
