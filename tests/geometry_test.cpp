#include <cstdint>

#include "grid.h"
#include "point.h"
#include "quantizer.h"
#include "test_harness.h"

using leadline::Point;
using leadline::Quantizer;

LL_TEST(point_equality)
{
  CHECK((Point{1, 2} == Point{1, 2}));
  CHECK((Point{1, 2} != Point{2, 1}));
}

LL_TEST(quantizer_grid_roundtrip_is_exact)
{
  // Точка, уже лежащая на сетке, проходит grid -> world -> grid без потерь.
  const Quantizer q(1000.0, -5.0, 7.5);
  const std::int64_t samples[] = {0, 1, -1, 1234567, -89012, leadline::kGridMax - 1};
  for (std::int64_t gx : samples)
  {
    for (std::int64_t gy : samples)
    {
      const Point back = q.toGrid(q.toWorldX(gx), q.toWorldY(gy));
      CHECK(back.x == gx);
      CHECK(back.y == gy);
    }
  }
}

LL_TEST(quantizer_rounds_to_nearest_grid_node)
{
  const Quantizer q(100.0, 0.0, 0.0); // 1 единица сетки = 0.01 мира
  // 0.014 -> 1.4 -> округление к 1; 0.016 -> 1.6 -> к 2.
  CHECK(q.toGrid(0.014, 0.0).x == 1);
  CHECK(q.toGrid(0.016, 0.0).x == 2);
}
