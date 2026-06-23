#include <algorithm>
#include <cmath>
#include <cstddef>
#include <set>
#include <vector>

#include "chart.h"
#include "contour_generalize.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "truth_field.h"

using leadline::buildSparseChart;
using leadline::ChartBuildOptions;
using leadline::Contour;
using leadline::generalizeContour;
using leadline::GridSpec;
using leadline::Point;
using leadline::Quantizer;
using leadline::sampleSeabed;
using leadline::SeabedParams;
using leadline::Segment;
using leadline::SparseChart;
using leadline::TruthField;

namespace
{

// Полилиния из точек -> контур из последовательных отрезков (как сшитая дуга marching-squares).
Contour polyline(const std::vector<Point> &pts)
{
  Contour c;
  c.level = 12.0;
  for (std::size_t k = 0; k + 1 < pts.size(); ++k)
  {
    c.segments.push_back(Segment{pts[k], pts[k + 1]});
  }
  return c;
}

std::set<std::pair<std::int64_t, std::int64_t>> vertexSet(const Contour &c)
{
  std::set<std::pair<std::int64_t, std::int64_t>> v;
  for (const Segment &s : c.segments)
  {
    v.insert({s.a.x, s.a.y});
    v.insert({s.b.x, s.b.y});
  }
  return v;
}

} // namespace

// Инвариант 1: оставшиеся вершины ∈ исходному множеству (originals-exact, 0 новых точек).
LL_TEST(generalize_keeps_only_original_vertices)
{
  const Contour src = polyline({{0, 0}, {10, 2}, {20, -3}, {30, 1}, {40, 50}, {50, 0}});
  const std::set<std::pair<std::int64_t, std::int64_t>> orig = vertexSet(src);
  const Contour gen = generalizeContour(src, 5);
  for (const auto &v : vertexSet(gen))
  {
    CHECK(orig.count(v) == 1); // ни одной новой точки
  }
}

// Инвариант 2: на прямом контуре Douglas-Peucker оставляет только два конца.
LL_TEST(generalize_straight_line_keeps_two_endpoints)
{
  std::vector<Point> pts;
  for (std::int64_t x = 0; x <= 10; ++x)
  {
    pts.push_back({x, 0});
  }
  const Contour gen = generalizeContour(polyline(pts), 1);
  REQUIRE(gen.segments.size() == 1);
  CHECK((gen.segments[0].a == Point{0, 0}));
  CHECK((gen.segments[0].b == Point{10, 0}));
}

// Инвариант 4: число вершин монотонно не растёт с ростом ε.
LL_TEST(generalize_vertex_count_monotonic_in_epsilon)
{
  std::vector<Point> pts; // зигзаг с убывающей амплитудой
  for (std::int64_t k = 0; k <= 40; ++k)
  {
    const std::int64_t amp = 100 - 2 * k;
    pts.push_back({k * 10, (k % 2 == 0) ? amp : -amp});
  }
  const Contour src = polyline(pts);
  std::size_t prev = vertexSet(src).size();
  for (std::int64_t eps : {1, 20, 60, 200, 1000})
  {
    const std::size_t n = vertexSet(generalizeContour(src, eps)).size();
    CHECK(n <= prev);
    prev = n;
  }
}

// eps<=0 -> контур без изменений (обратная совместимость).
LL_TEST(generalize_zero_epsilon_is_identity)
{
  const Contour src = polyline({{0, 0}, {10, 7}, {20, -4}, {30, 0}});
  const Contour gen = generalizeContour(src, 0);
  CHECK(gen.segments.size() == src.segments.size());
}

// Инвариант 3: генерализация выводит синтетику из «грид-равномерного» режима в коридор реальной
// карты. На гладком аналитическом дне медиана НЕ ложится в [10,20] (DP на гладкой дуге даёт разрыв
// 5→30+ м, см. задача 086 / JOURNEY §58): достижимое и осмысленное — медиана в коридоре реальных
// карт [15,80] м (между NOAA ~5–16 и EMODnet ~62) И появившийся разброс p75/p25 ≥ 2 (густо на
// изгибах, редко на прямых), которого у сырого равномерного входа нет.
LL_TEST(generalize_synthetic_median_edge_in_real_corridor)
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.targetScaleDenom = 5000.0; // 0.3 мм × 5k = 1.5 м (масштаб гавани)
  const SparseChart chart = buildSparseChart(truth, quant, opts);

  std::vector<double> len;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      const double d = std::hypot(static_cast<double>(s.b.x - s.a.x), static_cast<double>(s.b.y - s.a.y)) / chart.scale;
      if (d > 0.0)
      {
        len.push_back(d);
      }
    }
  }
  REQUIRE(len.size() >= 4);
  std::sort(len.begin(), len.end());
  const double med = len[len.size() / 2];
  const double p25 = len[len.size() / 4];
  const double p75 = len[(3 * len.size()) / 4];
  CHECK(med >= 15.0); // де-уплотнение от 5 м грид-шага
  CHECK(med <= 80.0); // в коридоре реальных карт
  CHECK(p75 >= 2.0 * p25); // появился реальный разброс (густо на изгибах, редко на прямых)
}
