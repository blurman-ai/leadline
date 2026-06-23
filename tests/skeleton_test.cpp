#include <cstddef>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "geomorph/skeleton.h"
#include "point.h"
#include "test_harness.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

// Коридор: нижняя изобата y=0 (b0,b1,b2), верхняя y=1000 (t0,t1,t2). Хорды соединяют низ↔верх —
// медиальная ось обязана идти ровно по y=500 (середина).
TinField makeCorridor()
{
  const std::vector<Point> pts = {{0, 0}, {1000, 0}, {2000, 0}, {0, 1000}, {1000, 1000}, {2000, 1000}};
  const std::vector<double> depth = {10, 10, 10, 20, 20, 20};
  const std::vector<ConstraintSegment> cons = {{0, 1, false}, {1, 2, false}, {3, 4, false}, {4, 5, false}};
  return buildTinField(delaunayConstrained(pts, cons), depth);
}

} // namespace

// Ось внутри коридора и ровно по центру: для прямого коридора это эквивалентно y==500 (exact).
LL_TEST(skeleton_corridor_centerline)
{
  const TinField tin = makeCorridor();
  const Dcel dcel = buildDcel(tin.ct);
  const std::vector<AxisSegment> axis = contourSkeleton(tin, dcel);
  REQUIRE(!axis.empty());
  for (const AxisSegment &s : axis)
  {
    CHECK(s.a.y == 500);
    CHECK(s.b.y == 500);
  }
}

// Прунинг по связным компонентам: оба отрезка коридора имеют общий конец (1000,500) -> ОДНА компонента
// суммарной длины 1000 grid-units. Режется/остаётся ЦЕЛИКОМ (атомарность ветви), порог не рвёт её пополам.
LL_TEST(skeleton_prune_components)
{
  const TinField tin = makeCorridor();
  const Dcel dcel = buildDcel(tin.ct);
  const std::vector<AxisSegment> axis = contourSkeleton(tin, dcel);
  REQUIRE(axis.size() == 2);
  CHECK(pruneSkeletonComponents(axis, 0.0).size() == 2);   // ничего не режем
  CHECK(pruneSkeletonComponents(axis, 800.0).size() == 2); // компонента (1000) >= порога -> цела
  CHECK(pruneSkeletonComponents(axis, 5000.0).empty()); // компонента короче порога -> срезана целиком
}

// Сшивка + Douglas-Peucker: коллинеарная ось коридора (3 точки на y=500) сшивается в ОДНУ полилинию и
// прореживается до 2 концов — вершина на промежуточном пересечении хорды убрана («не на каждом пересечении»).
LL_TEST(skeleton_polyline_simplify)
{
  const TinField tin = makeCorridor();
  const Dcel dcel = buildDcel(tin.ct);
  const std::vector<std::vector<Point>> polys = skeletonPolylines(contourSkeleton(tin, dcel), 10.0);
  REQUIRE(polys.size() == 1);
  CHECK(polys[0].size() == 2);
  CHECK(polys[0].front().y == 500);
  CHECK(polys[0].back().y == 500);
}

LL_TEST(skeleton_deterministic)
{
  const TinField tin = makeCorridor();
  const Dcel dcel = buildDcel(tin.ct);
  const std::vector<AxisSegment> a = contourSkeleton(tin, dcel);
  const std::vector<AxisSegment> b = contourSkeleton(tin, dcel);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].a == b[i].a);
    CHECK(a[i].b == b[i].b);
    CHECK(a[i].face == b[i].face);
  }
}

// Чистые соундинги без constraint'ов → нет контур-вершин → нет хорд → пустая ось (соундинги не несут скелет).
LL_TEST(skeleton_no_contours_empty)
{
  const std::vector<Point> pts = {{0, 0}, {1000, 0}, {500, 800}, {1500, 600}};
  const std::vector<double> depth = {12, 13, 11, 14};
  const TinField tin = buildTinField(delaunayConstrained(pts, {}), depth);
  const Dcel dcel = buildDcel(tin.ct);
  CHECK(contourSkeleton(tin, dcel).empty());
}
