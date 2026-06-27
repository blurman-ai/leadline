#pragma once

#include <algorithm>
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

// Squared Euclidean distance between two grid points (no sqrt — for length comparisons).
inline double dist2(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return dx * dx + dy * dy;
}

// Euclidean distance between two grid points. Advisory geometry only (weights, edge
// lengths) — never a predicate; sign/incircle tests use exact integer orient2d/incircle.
inline double dist(const Point &a, const Point &b) { return std::sqrt(dist2(a, b)); }

// Interior angle at vertex a (between edges a→b and a→c), degrees. atan2(|cross|, dot)
// form — robust for obtuse / near-degenerate corners. Advisory geometry, not a predicate.
inline double angleAtDeg(const Point &a, const Point &b, const Point &c)
{
  const double ux = static_cast<double>(b.x - a.x);
  const double uy = static_cast<double>(b.y - a.y);
  const double vx = static_cast<double>(c.x - a.x);
  const double vy = static_cast<double>(c.y - a.y);
  return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * (180.0 / 3.14159265358979323846);
}

// Smallest interior angle of triangle (a,b,c), degrees — sliver measure.
inline double minTriAngleDeg(const Point &a, const Point &b, const Point &c)
{
  return std::min({angleAtDeg(a, b, c), angleAtDeg(b, c, a), angleAtDeg(c, a, b)});
}

} // namespace leadline
