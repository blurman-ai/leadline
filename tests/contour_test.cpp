#include <vector>

#include "contour_extract.h"
#include "quantizer.h"
#include "test_harness.h"
#include "truth_field.h"

using leadline::extractContours;
using leadline::extractLevel;
using leadline::GridSpec;
using leadline::Quantizer;
using leadline::Segment;
using leadline::TruthField;

namespace
{

// Поле-рампа: z(i,j) = worldX. Изобата уровня L — вертикаль x = L.
TruthField rampField()
{
  TruthField f(GridSpec{11, 11, 0.0, 0.0, 1.0, 1.0});
  for (int j = 0; j < f.ny(); ++j)
  {
    for (int i = 0; i < f.nx(); ++i)
    {
      f.set(i, j, f.worldX(i));
    }
  }
  return f;
}

} // namespace

LL_TEST(contour_ramp_level_is_a_vertical_line)
{
  const TruthField f = rampField();
  const Quantizer q(1.0, 0.0, 0.0); // grid = round(world)
  const std::vector<Segment> segs = extractLevel(f, 5.0, q);
  REQUIRE(!segs.empty());
  for (const Segment &s : segs)
  {
    CHECK(s.a.x == 5); // все вершины на линии x = 5
    CHECK(s.b.x == 5);
  }
}

LL_TEST(contour_level_outside_range_is_empty)
{
  const TruthField f = rampField();
  const Quantizer q(1.0, 0.0, 0.0);
  CHECK(extractLevel(f, 100.0, q).empty()); // выше максимума
  CHECK(extractLevel(f, -1.0, q).empty());  // ниже минимума
}

LL_TEST(contour_extracts_requested_levels)
{
  const TruthField f = rampField();
  const Quantizer q(1.0, 0.0, 0.0);
  const auto contours = extractContours(f, {3.0, 7.0}, q);
  REQUIRE(contours.size() == 2);
  CHECK(contours[0].level == 3.0);
  CHECK(contours[1].level == 7.0);
  CHECK(!contours[0].segments.empty());
  CHECK(!contours[1].segments.empty());
}
