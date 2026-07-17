#include <cmath>

#include "point.h"
#include "quantizer.h"
#include "test_harness.h"

using leadline::Point;
using leadline::Quantizer;

// Per-axis quantization (135): x and y carry independent scales. On an anisotropic grid a confusion of
// the two axes must be observable — that is the property every 135 site depends on, so it is pinned here
// at the primitive before any site relies on it.
LL_TEST(quantizer_per_axis_roundtrip_is_asymmetric)
{
  const Quantizer q(200.0, 100.0, 0.0, 0.0); // 200 grid-units/m in x, 100 in y

  CHECK(q.scaleX() == 200.0);
  CHECK(q.scaleY() == 100.0);

  // A metre in x lands twice as many grid units as a metre in y.
  const Point g = q.toGrid(1.0, 1.0);
  CHECK(g.x == 200);
  CHECK(g.y == 100);

  // Round-trip world -> grid -> world is lossless per axis.
  CHECK(std::fabs(q.toWorldX(g.x) - 1.0) < 1e-9);
  CHECK(std::fabs(q.toWorldY(g.y) - 1.0) < 1e-9);

  // The axes are genuinely distinct: the same grid count is a different world length on each axis.
  CHECK(q.toWorldX(100) == 0.5); // 100 grid / 200 per m
  CHECK(q.toWorldY(100) == 1.0); // 100 grid / 100 per m
}

// The isotropic convenience constructor is exactly the diagonal case.
LL_TEST(quantizer_isotropic_ctor_sets_both_axes)
{
  const Quantizer q(1000.0, 3.0, 7.0);
  CHECK(q.scaleX() == 1000.0);
  CHECK(q.scaleY() == 1000.0);
  const Point g = q.toGrid(3.0, 7.0);
  CHECK(g.x == 0 && g.y == 0); // origin maps to grid zero
}
