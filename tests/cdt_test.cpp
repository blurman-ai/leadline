#include <algorithm>
#include <array>
#include <set>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "point.h"
#include "predicates.h"
#include "test_harness.h"

#ifndef LEADLINE_FIXTURES_DIR
#define LEADLINE_FIXTURES_DIR "tests/fixtures"
#endif

using leadline::CdtInput;
using leadline::cdtInputFromChart;
using leadline::ConstrainedTriangulation;
using leadline::ConstraintSegment;
using leadline::delaunay;
using leadline::delaunayConstrained;
using leadline::inCircle;
using leadline::IncrementalDelaunay;
using leadline::orient2d;
using leadline::Point;
using leadline::readChart;
using leadline::SparseChart;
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

// Канонический набор треугольников: каждый как отсортированная тройка ИНДЕКСОВ ВЕРШИН по
// координате (а не по индексу), чтобы сравнение не зависело от порядка вставки/нумерации вершин.
std::set<std::tuple<long, long, long, long, long, long>> triCoordSet(const Triangulation &t)
{
  std::set<std::tuple<long, long, long, long, long, long>> out;
  for (const Triangle &tr : t.triangles)
  {
    std::array<std::pair<long, long>, 3> p = {{{t.vertices[tr.a].x, t.vertices[tr.a].y},
                                               {t.vertices[tr.b].x, t.vertices[tr.b].y},
                                               {t.vertices[tr.c].x, t.vertices[tr.c].y}}};
    std::sort(p.begin(), p.end());
    out.insert(std::make_tuple(p[0].first, p[0].second, p[1].first, p[1].second, p[2].first, p[2].second));
  }
  return out;
}

std::set<std::pair<long, long>> vertCoordSet(const Triangulation &t)
{
  std::set<std::pair<long, long>> out;
  for (const Point &v : t.vertices)
  {
    out.insert({v.x, v.y});
  }
  return out;
}

} // namespace

bool meshHasEdge(const Triangulation &t, int u, int v)
{
  for (const Triangle &tr : t.triangles)
  {
    const bool hu = (tr.a == u || tr.b == u || tr.c == u);
    const bool hv = (tr.a == v || tr.b == v || tr.c == v);
    if (hu && hv)
    {
      return true;
    }
  }
  return false;
}

// Каждое заданное ограничение присутствует ребром выходного TIN (инвариант constraint-preservation).
bool allConstraintsArePresent(const ConstrainedTriangulation &ct)
{
  for (const ConstraintSegment &c : ct.constrained)
  {
    if (!meshHasEdge(ct.mesh, c.u, c.v))
    {
      return false;
    }
  }
  return true;
}

LL_TEST(delaunay_too_few_points) { CHECK(delaunay({{0, 0}, {1, 1}}).triangles.empty()); }

// Ограничение, которое уже является ребром Делоне, помечается без изменения сетки.
LL_TEST(constrained_marks_existing_edge)
{
  const std::vector<Point> pts = {{0, 0}, {100, 0}, {50, 80}};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {{0, 1, false}});
  REQUIRE(ct.mesh.triangles.size() == 1); // один треугольник — все три ребра есть
  REQUIRE(ct.constrained.size() == 1);
  CHECK(allConstraintsArePresent(ct));
}

// Ограничение (0,1), пересекающее исходную диагональ (2,3): требует вставки (Anglada).
// Для этой конфигурации Делоне выбирает короткую вертикаль (2,3) — длинную (0,1) надо вставить.
LL_TEST(constrained_inserts_crossing_edge)
{
  const std::vector<Point> pts = {{0, 0}, {100, 0}, {50, 5}, {50, -5}};
  const Triangulation plain = delaunay(pts);
  REQUIRE(meshHasEdge(plain, 2, 3)); // исходная диагональ — короткая вертикаль (2,3)
  REQUIRE(!meshHasEdge(plain, 0, 1)); // (0,1) отсутствует -> его вставка реально нужна
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {{0, 1, false}});
  REQUIRE(ct.mesh.vertices.size() == 4); // оригиналы не тронуты
  REQUIRE(ct.constrained.size() == 1);
  CHECK(allConstraintsArePresent(ct)); // (0,1) теперь ребро
  CHECK(ct.mesh.triangles.size() == 2);
  for (const Triangle &tr : ct.mesh.triangles)
  {
    CHECK(ccw(ct.mesh, tr));
  }
}

// Ограничение (0,1) проходит через существующую вершину 2 -> дробится на (0,2)+(2,1).
LL_TEST(constrained_splits_at_collinear_vertex)
{
  const std::vector<Point> pts = {{0, 0}, {100, 100}, {50, 50}, {100, 0}, {0, 100}};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {{0, 1, false}});
  REQUIRE(ct.constrained.size() == 2); // дроблено на коллинеарной вершине
  CHECK(allConstraintsArePresent(ct));
  for (const ConstraintSegment &c : ct.constrained)
  {
    CHECK((c.u == 2 || c.v == 2)); // обе половинки опираются на вершину 2
  }
}

// Два пересекающихся ограничения -> явный отказ (не молчаливое снапанье; v1 один чарт).
LL_TEST(constrained_rejects_crossing_constraints)
{
  const std::vector<Point> pts = {{0, 0}, {100, 0}, {50, 5}, {50, -5}};
  bool threw = false;
  try
  {
    delaunayConstrained(pts, {{0, 1, false}, {2, 3, false}}); // (0,1) и (2,3) геометрически пересекаются
  }
  catch (const std::exception &)
  {
    threw = true;
  }
  CHECK(threw);
}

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

// Детерминизм (цель проекта): один вход+ограничения -> идентичный TIN (без RNG/hash-order).
LL_TEST(constrained_is_deterministic)
{
  const std::vector<Point> pts = {{0, 0}, {100, 0}, {50, 5}, {50, -5}};
  const std::vector<ConstraintSegment> cons = {{0, 1, true}}; // требует вставки (пересекает (2,3))
  const ConstrainedTriangulation a = delaunayConstrained(pts, cons);
  const ConstrainedTriangulation b = delaunayConstrained(pts, cons);
  REQUIRE(a.mesh.triangles.size() == b.mesh.triangles.size());
  for (std::size_t i = 0; i < a.mesh.triangles.size(); ++i)
  {
    CHECK(a.mesh.triangles[i].a == b.mesh.triangles[i].a);
    CHECK(a.mesh.triangles[i].b == b.mesh.triangles[i].b);
    CHECK(a.mesh.triangles[i].c == b.mesh.triangles[i].c);
  }
}

// 078: вставить K точек инкрементально == построить с нуля с теми же seed+K точками.
// Сравнение по КООРДИНАТНЫМ множествам (вершины и треугольники), порядок не важен.
LL_TEST(incremental_set_identical_to_scratch_general)
{
  const std::vector<Point> seed = {{0, 0}, {1000, 0}, {1000, 1000}, {0, 1000}, {500, 500}};
  const std::vector<Point> extra = {{250, 300}, {700, 200}, {300, 750}, {620, 640}, {480, 180}};

  IncrementalDelaunay inc(seed);
  for (const Point &p : extra)
  {
    inc.insertVertex(p);
  }
  const Triangulation got = inc.snapshot();

  std::vector<Point> all = seed;
  all.insert(all.end(), extra.begin(), extra.end());
  const Triangulation scratch = delaunay(all);

  CHECK(vertCoordSet(got) == vertCoordSet(scratch));
  CHECK(triCoordSet(got) == triCoordSet(scratch));
  CHECK(got.triangles.size() == scratch.triangles.size());
}

// Снимок инкрементальной сетки удовлетворяет сильному инварианту Делоне (пустые окружности).
LL_TEST(incremental_snapshot_is_delaunay)
{
  const std::vector<Point> seed = {{0, 0}, {900, 0}, {900, 900}, {0, 900}};
  IncrementalDelaunay inc(seed);
  for (const Point &p : {Point{100, 200}, Point{640, 110}, Point{500, 700}, Point{200, 640}, Point{450, 450}})
  {
    inc.insertVertex(p);
  }
  CHECK(isDelaunay(inc.snapshot()));
}

// Детерминизм: две независимые инкрементальные прогонки -> идентичные множества (байт-в-байт логика).
LL_TEST(incremental_is_deterministic)
{
  const std::vector<Point> seed = {{0, 0}, {1000, 0}, {1000, 1000}, {0, 1000}};
  const std::vector<Point> extra = {{300, 200}, {700, 650}, {450, 480}, {220, 770}};
  auto run = [&]()
  {
    IncrementalDelaunay inc(seed);
    for (const Point &p : extra)
    {
      inc.insertVertex(p);
    }
    return triCoordSet(inc.snapshot());
  };
  CHECK(run() == run());
}

// 078, реальные данные: set-identical на узлах настоящего ENC-чарта (субсет US5NY1CM).
// Узлы делятся 70/30; 30% вставляются инкрементально в сетку, построенную по 70%. Итог обязан
// совпасть по координатным множествам вершин и треугольников с полной перестройкой по всем узлам.
LL_TEST(incremental_set_identical_on_real_enc_subset)
{
  const SparseChart chart = readChart(LEADLINE_FIXTURES_DIR "/real/enc_us5ny1cm_sub.chart");
  const CdtInput in = cdtInputFromChart(chart);
  REQUIRE(in.nodes.size() > 50);
  const std::size_t cut = in.nodes.size() * 7 / 10;

  IncrementalDelaunay inc(std::vector<Point>(in.nodes.begin(), in.nodes.begin() + static_cast<long>(cut)));
  for (std::size_t i = cut; i < in.nodes.size(); ++i)
  {
    inc.insertVertex(in.nodes[i]);
  }
  const Triangulation got = inc.snapshot();
  const Triangulation scratch = delaunay(in.nodes);

  CHECK(vertCoordSet(got) == vertCoordSet(scratch));
  CHECK(triCoordSet(got) == triCoordSet(scratch));
  CHECK(got.triangles.size() == scratch.triangles.size());
}
