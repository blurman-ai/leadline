#include <cstdint>

#include "point.h"
#include "predicates.h"
#include "test_harness.h"

using leadline::inCircle;
using leadline::orient2d;
using leadline::Point;

LL_TEST(orient2d_basic_signs)
{
  const Point a{0, 0};
  const Point b{1, 0};
  CHECK(orient2d(a, b, Point{0, 1}) > 0);  // left -> CCW
  CHECK(orient2d(a, b, Point{0, -1}) < 0); // right -> CW
  CHECK(orient2d(a, b, Point{2, 0}) == 0); // collinear
}

// Key exactness test: exact predicates give correct sign where double loses it.
//
// Construction: abx*acy = 2^54 (power of 2, exact in double), aby*acx = 2^54 - 1 =
// (2^27-1)(2^27+1). True orient2d = +1 (CCW). But 2^54 - 1 not representable in double
// (needs 54 mantissa bits) and rounds to 2^54 -> naive double determinant = 0,
// i.e., loses sign. Exact __int128 gives +1.
LL_TEST(orient2d_exact_where_double_loses_sign)
{
  const std::int64_t h = std::int64_t(1) << 27;
  const Point a{0, 0};
  const Point b{h, h - 1};
  const Point c{h + 1, h};

  REQUIRE(orient2d(a, b, c) == 1); // exact sign

  // Naive double version of same formula:
  const double abx = static_cast<double>(b.x - a.x);
  const double aby = static_cast<double>(b.y - a.y);
  const double acx = static_cast<double>(c.x - a.x);
  const double acy = static_cast<double>(c.y - a.y);
  const double naive = abx * acy - aby * acx;
  CHECK(naive == 0.0); // double loses sign (should be +1)
}

LL_TEST(orient2d_collinear_large_is_exact_zero)
{
  // Large collinear points on line with non-trivial slope (3, 5).
  const std::int64_t k = std::int64_t(1) << 28;
  CHECK(orient2d(Point{0, 0}, Point{3 * k, 5 * k}, Point{6 * k, 10 * k}) == 0);
}

LL_TEST(incircle_cocircular_is_zero)
{
  // Four points on circle radius 1 around origin; a, b, c given CCW.
  const Point a{1, 0};
  const Point b{0, 1};
  const Point c{-1, 0};
  REQUIRE(orient2d(a, b, c) > 0);
  CHECK(inCircle(a, b, c, Point{0, -1}) == 0);
}

LL_TEST(incircle_inside_and_outside)
{
  const Point a{1, 0};
  const Point b{0, 1};
  const Point c{-1, 0};
  CHECK(inCircle(a, b, c, Point{0, 0}) > 0); // center -> inside
  CHECK(inCircle(a, b, c, Point{5, 5}) < 0); // far -> outside
}

// Exactness at large scale: at k ~ 2^29 values k^2 ~ 2^58 already not representable in
// double, but exact __int128 distinguishes "on circle" / "inside" / "outside" by 1 unit.
LL_TEST(incircle_large_scale_is_exact)
{
  const std::int64_t k = std::int64_t(1) << 29; // = kGridMax
  const Point a{k, 0};
  const Point b{0, k};
  const Point c{-k, 0};
  REQUIRE(orient2d(a, b, c) > 0);
  CHECK(inCircle(a, b, c, Point{0, -k}) == 0);      // exactly on circle
  CHECK(inCircle(a, b, c, Point{0, -(k - 1)}) > 0); // 1 closer -> inside
  CHECK(inCircle(a, b, c, Point{0, -(k + 1)}) < 0); // 1 farther -> outside
}

// Super-triangle coordinates can exceed the input grid box. The wide exact fallback must keep
// the sign exact where the 128-bit fast path is outside its proven range.
LL_TEST(incircle_exact_beyond_fast128_range)
{
  constexpr std::int64_t r = std::int64_t{1} << 31;
  const Point a{-r, 0};
  const Point b{r, 0};
  const Point c{0, r};
  CHECK(inCircle(a, b, c, Point{0, 1}) > 0);
  CHECK(inCircle(a, b, c, Point{0, 2 * r}) < 0);
  CHECK(inCircle(a, b, c, Point{0, -r}) == 0);
}
