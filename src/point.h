#pragma once

#include <cmath>
#include <cstdint>

namespace leadline
{

// Point on integer grid (2D). Passive data carrier: public fields, no trailing underscore.
// Depth z of TIN vertex stored separately; predicates work on x, y.
struct Point
{
  std::int64_t x = 0;
  std::int64_t y = 0;
};

inline bool operator==(const Point &a, const Point &b) { return a.x == b.x && a.y == b.y; }

inline bool operator!=(const Point &a, const Point &b) { return !(a == b); }

// Euclidean distance between two grid points. Advisory geometry only (weights, edge
// lengths) — never a predicate; sign/incircle tests use exact integer orient2d/incircle.
inline double dist(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return std::sqrt(dx * dx + dy * dy);
}

} // namespace leadline
