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
  CHECK(orient2d(a, b, Point{0, 1}) > 0);  // слева  -> CCW
  CHECK(orient2d(a, b, Point{0, -1}) < 0); // справа -> CW
  CHECK(orient2d(a, b, Point{2, 0}) == 0); // коллинеарны
}

// Ключевой тест exactness: точные предикаты дают верный знак там, где double теряет его.
//
// Конструкция: abx*acy = 2^54 (степень двойки, в double точна), aby*acx = 2^54 - 1 =
// (2^27-1)(2^27+1). Истинный orient2d = +1 (CCW). Но 2^54 - 1 не представимо в double
// (нужно 54 бита мантиссы) и округляется к 2^54 -> наивный double-детерминант = 0,
// то есть теряет знак. Точный __int128 даёт +1.
LL_TEST(orient2d_exact_where_double_loses_sign)
{
  const std::int64_t h = std::int64_t(1) << 27;
  const Point a{0, 0};
  const Point b{h, h - 1};
  const Point c{h + 1, h};

  REQUIRE(orient2d(a, b, c) == 1); // точный знак

  // Наивная double-версия той же формулы:
  const double abx = static_cast<double>(b.x - a.x);
  const double aby = static_cast<double>(b.y - a.y);
  const double acx = static_cast<double>(c.x - a.x);
  const double acy = static_cast<double>(c.y - a.y);
  const double naive = abx * acy - aby * acx;
  CHECK(naive == 0.0); // double теряет знак (должно быть +1)
}

LL_TEST(orient2d_collinear_large_is_exact_zero)
{
  // Большие коллинеарные точки на прямой с нетривиальным наклоном (3, 5).
  const std::int64_t k = std::int64_t(1) << 28;
  CHECK(orient2d(Point{0, 0}, Point{3 * k, 5 * k}, Point{6 * k, 10 * k}) == 0);
}

LL_TEST(incircle_cocircular_is_zero)
{
  // Четыре точки на окружности радиуса 1 вокруг начала; a, b, c заданы CCW.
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
  CHECK(inCircle(a, b, c, Point{0, 0}) > 0); // центр -> внутри
  CHECK(inCircle(a, b, c, Point{5, 5}) < 0); // далеко -> снаружи
}

// Exactness в большом масштабе: при k ~ 2^29 величины k^2 ~ 2^58 уже непредставимы в
// double, но точный __int128 различает «на окружности» / «внутри» / «снаружи» по 1 единице.
LL_TEST(incircle_large_scale_is_exact)
{
  const std::int64_t k = std::int64_t(1) << 29; // = kGridMax
  const Point a{k, 0};
  const Point b{0, k};
  const Point c{-k, 0};
  REQUIRE(orient2d(a, b, c) > 0);
  CHECK(inCircle(a, b, c, Point{0, -k}) == 0);      // ровно на окружности
  CHECK(inCircle(a, b, c, Point{0, -(k - 1)}) > 0); // на 1 ближе -> внутри
  CHECK(inCircle(a, b, c, Point{0, -(k + 1)}) < 0); // на 1 дальше -> снаружи
}
