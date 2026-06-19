#include <vector>

#include "cdt.h"
#include "point.h"
#include "predicates.h"
#include "test_harness.h"

using leadline::delaunay;
using leadline::inCircle;
using leadline::orient2d;
using leadline::Point;
using leadline::Triangle;
using leadline::Triangulation;

namespace
{

bool ccw(const Triangulation &t, const Triangle &tr)
{
  return orient2d(t.vertices[tr.a], t.vertices[tr.b], t.vertices[tr.c]) > 0;
}

// Сильный инвариант Делоне: ни одна вершина не строго внутри окружности любого треугольника.
bool isDelaunay(const Triangulation &t)
{
  for (const Triangle &tr : t.triangles)
  {
    for (int p = 0; p < static_cast<int>(t.vertices.size()); ++p)
    {
      if (p == tr.a || p == tr.b || p == tr.c)
      {
        continue;
      }
      if (inCircle(t.vertices[tr.a], t.vertices[tr.b], t.vertices[tr.c], t.vertices[p]) > 0)
      {
        return false; // строго внутри -> не Делоне
      }
    }
  }
  return true;
}

std::vector<Point> grid4x4()
{
  std::vector<Point> pts;
  for (int j = 0; j < 4; ++j)
  {
    for (int i = 0; i < 4; ++i)
    {
      pts.push_back(Point{i * 100, j * 100});
    }
  }
  return pts;
}

} // namespace

LL_TEST(delaunay_too_few_points) { CHECK(delaunay({{0, 0}, {1, 1}}).triangles.empty()); }

LL_TEST(delaunay_general_position_is_valid)
{
  const std::vector<Point> pts = {{0, 0}, {100, 5}, {50, 90}, {30, 40}, {80, 60}, {10, 70}, {60, 20}, {20, 15}};
  const Triangulation t = delaunay(pts);
  REQUIRE(!t.triangles.empty());
  REQUIRE(t.vertices.size() == pts.size()); // super-вершины удалены
  for (const Triangle &tr : t.triangles)
  {
    CHECK(ccw(t, tr));
  }
  CHECK(isDelaunay(t));
}

// Регулярная сетка — кокруговой стресс (много точек на общих окружностях).
LL_TEST(delaunay_regular_grid_is_robust)
{
  const Triangulation t = delaunay(grid4x4());
  REQUIRE(t.vertices.size() == 16); // ни одна точка не потеряна
  REQUIRE(!t.triangles.empty());
  for (const Triangle &tr : t.triangles)
  {
    CHECK(ccw(t, tr));
  }
  CHECK(isDelaunay(t));
}
