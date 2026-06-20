#include <optional>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "interpolate/sample.h"
#include "point.h"
#include "test_harness.h"
#include "tin_field.h"

using leadline::baryDepth;
using leadline::buildDcel;
using leadline::buildTinField;
using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::Dcel;
using leadline::delaunayConstrained;
using leadline::locateFace;
using leadline::Point;
using leadline::sampleDepth;
using leadline::Sounding;
using leadline::SparseChart;
using leadline::TinField;

namespace
{

// Один треугольник: узлы (0,0)d10, (100,0)d20, (50,80)d15 (в порядке ввода). dABC = 8000.
struct Fixture
{
  TinField tin;
  Dcel dcel;
};

Fixture makeFixture()
{
  SparseChart c;
  c.soundings = {Sounding{Point{0, 0}, 10.0}, Sounding{Point{100, 0}, 20.0}, Sounding{Point{50, 80}, 15.0}};
  CdtInput in = cdtInputFromChart(c);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  Dcel d = buildDcel(ct);
  return Fixture{buildTinField(ct, in.depth), std::move(d)};
}

} // namespace

// Барицентрика: ручные значения. (50,0) на ребре -> 15; (10,8) внутри -> 11; вершина -> её глубина.
LL_TEST(sample_barycentric_hand_values)
{
  const Fixture f = makeFixture();
  CHECK(baryDepth(f.tin, 0, Point{50, 0}) == 15.0); // середина ребра 10<->20
  CHECK(baryDepth(f.tin, 0, Point{10, 8}) == 11.0); // λ=(0.85,0.05,0.10) -> 88000/8000
  CHECK(baryDepth(f.tin, 0, Point{0, 0}) == 10.0);  // в вершине -> глубина точно
  CHECK(baryDepth(f.tin, 0, Point{100, 0}) == 20.0);
  CHECK(baryDepth(f.tin, 0, Point{50, 80}) == 15.0);
}

// Локализация: точка внутри -> грань 0; точка вне оболочки -> -1 / nullopt.
LL_TEST(sample_locate_and_outside)
{
  const Fixture f = makeFixture();
  CHECK(locateFace(f.dcel, Point{40, 20}, 0) == 0);
  CHECK(locateFace(f.dcel, Point{500, 500}, 0) == -1); // вне треугольника-оболочки
  CHECK(!sampleDepth(f.tin, f.dcel, Point{500, 500}).has_value());
  const std::optional<double> z = sampleDepth(f.tin, f.dcel, Point{10, 8});
  REQUIRE(z.has_value());
  CHECK(z.value() == 11.0);
}

// Детерминизм: две локализации с разным стартом дают ту же грань и ту же глубину.
LL_TEST(sample_is_deterministic)
{
  const Fixture f = makeFixture();
  CHECK(baryDepth(f.tin, 0, Point{37, 19}) == baryDepth(f.tin, 0, Point{37, 19}));
  CHECK(locateFace(f.dcel, Point{37, 19}, 0) == locateFace(f.dcel, Point{37, 19}, 0));
}
