#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "geomorph/flat_correct.h"
#include "point.h"
#include "predicates.h"
#include "quantizer.h"
#include "seabed.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// Минимальная сцена «один плоский треугольник + не-плоский сосед через свободное ребро».
// Четыре вершины: A,B,C на уровне 10 (плоская грань A,B,C), D на уровне 20. Делоне делит ромб
// диагональю A-B на (A,B,C)=плоская и (A,B,D)=не-плоская. Ware-flip A-B→C-D убирает плоскую.
struct OneFlatScene
{
  TinField tin;
};

OneFlatScene makeOneFlat()
{
  std::vector<Point> pts = {{0, 0}, {2000, 0}, {1000, 2000}, {1000, -1000}};
  std::vector<double> depth = {10.0, 10.0, 10.0, 20.0};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {});
  return OneFlatScene{buildTinField(ct, depth)};
}

// Сцена «плоский карман»: плоская грань, ВСЕ соседи которой тоже плоские/через границу — flip
// невозможен (нет смены уровня). Большой плоский квадрат из 4 вершин одного уровня.
TinField makeFlatPocket()
{
  std::vector<Point> pts = {{0, 0}, {2000, 0}, {2000, 2000}, {0, 2000}};
  std::vector<double> depth = {10.0, 10.0, 10.0, 10.0};
  const ConstrainedTriangulation ct = delaunayConstrained(pts, {});
  return buildTinField(ct, depth);
}

// Аналитическая сцена (как gate / probe): реальный пайплайн из аналитического дна.
TinField makeAnalytic()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  SparseChart chart = buildSparseChart(truth, quant, opts);
  chart.walls.push_back(buildWall(SeabedParams{}, quant));
  CdtInput in = cdtInputFromChart(chart);
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  return buildTinField(ct, in.depth);
}

bool sameMesh(const Triangulation &a, const Triangulation &b)
{
  if (a.triangles.size() != b.triangles.size())
  {
    return false;
  }
  for (std::size_t i = 0; i < a.triangles.size(); ++i)
  {
    if (a.triangles[i].a != b.triangles[i].a || a.triangles[i].b != b.triangles[i].b ||
        a.triangles[i].c != b.triangles[i].c)
    {
      return false;
    }
  }
  return true;
}

} // namespace

// Detection: ровно одна плоская грань в сцене с одной плоской гранью; и она исправляется.
LL_TEST(flat_detect_and_correct_one)
{
  const OneFlatScene sc = makeOneFlat();
  REQUIRE(flatFaceCount(sc.tin) == 1); // ровно (A,B,C)

  const FlatCorrectResult r = correctFlatFaces(sc.tin);
  CHECK(r.flatBefore == 1);
  CHECK(r.flips == 1);
  CHECK(r.flatAfter == 0); // террасы не осталось
}

// Скептик (ручной случай): после flip ОБЕ новые грани содержат уровень 20 (вершину D) — ни одна
// не плоская; все грани CCW (точный orient2d > 0). Перепад глубин > 0 на каждой грани.
LL_TEST(flat_correct_new_faces_nondegenerate)
{
  const OneFlatScene sc = makeOneFlat();
  const FlatCorrectResult r = correctFlatFaces(sc.tin);
  const std::vector<Point> &v = r.tin.ct.mesh.vertices;
  for (int f = 0; f < static_cast<int>(r.tin.ct.mesh.triangles.size()); ++f)
  {
    const Triangle &t = r.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    CHECK(orient2d(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                   v[static_cast<std::size_t>(t.c)]) > 0); // невырожденная, CCW
    CHECK(!isFlatFace(r.tin, f));                          // смена уровня
  }
}

// Скептик: closed pocket — flip не помогает, грань остаётся, метод НЕ выдумывает результата.
LL_TEST(flat_pocket_left_alone)
{
  const TinField tin = makeFlatPocket();
  const int before = flatFaceCount(tin);
  REQUIRE(before == 2); // два плоских треугольника квадрата
  const FlatCorrectResult r = correctFlatFaces(tin);
  CHECK(r.flips == 0);
  CHECK(r.flatAfter == before); // честный остаток (нет смены уровня — §040)
}

// Legality: constrained-рёбра (контуры/стены) не флипаются; набор constrained-рёбер не изменён.
LL_TEST(flat_constrained_edges_immutable)
{
  const TinField tin = makeAnalytic();
  const FlatCorrectResult r = correctFlatFaces(tin);
  // Список constrained-сегментов CDT не трогается коррекцией (мы меняем только triangles).
  REQUIRE(r.tin.ct.constrained.size() == tin.ct.constrained.size());
  for (std::size_t i = 0; i < tin.ct.constrained.size(); ++i)
  {
    CHECK(r.tin.ct.constrained[i].u == tin.ct.constrained[i].u);
    CHECK(r.tin.ct.constrained[i].v == tin.ct.constrained[i].v);
    CHECK(r.tin.ct.constrained[i].wall == tin.ct.constrained[i].wall);
  }
}

// Скептик: ни один constrained/wall edge не исчез из TIN как РЕБРО грани (immutable топологически).
// Собираем множество constrained-рёбер и проверяем, что каждое присутствует среди рёбер граней
// до и после — flip их не порвал.
LL_TEST(flat_constrained_edges_still_present)
{
  const TinField tin = makeAnalytic();
  const FlatCorrectResult r = correctFlatFaces(tin);

  auto edgeSet = [](const Triangulation &m)
  {
    std::vector<std::array<int, 2>> es;
    for (const Triangle &t : m.triangles)
    {
      const std::array<std::array<int, 2>, 3> e = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
      for (auto pr : e)
      {
        es.push_back({std::min(pr[0], pr[1]), std::max(pr[0], pr[1])});
      }
    }
    return es;
  };
  const std::vector<std::array<int, 2>> after = edgeSet(r.tin.ct.mesh);

  int missing = 0;
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    const std::array<int, 2> key = {std::min(c.u, c.v), std::max(c.u, c.v)};
    bool found = false;
    for (const auto &e : after)
    {
      if (e == key)
      {
        found = true;
        break;
      }
    }
    missing += found ? 0 : 1;
  }
  CHECK(missing == 0); // каждое constrained-ребро всё ещё ребро некоторой грани
}

// Originals immutable: вершины (xy) и depth не изменились — нулевое отклонение.
LL_TEST(flat_originals_zero_deviation)
{
  const TinField tin = makeAnalytic();
  const FlatCorrectResult r = correctFlatFaces(tin);
  REQUIRE(r.tin.ct.mesh.vertices.size() == tin.ct.mesh.vertices.size());
  for (std::size_t i = 0; i < tin.ct.mesh.vertices.size(); ++i)
  {
    CHECK(r.tin.ct.mesh.vertices[i].x == tin.ct.mesh.vertices[i].x);
    CHECK(r.tin.ct.mesh.vertices[i].y == tin.ct.mesh.vertices[i].y);
  }
  REQUIRE(r.tin.depth.size() == tin.depth.size());
  for (std::size_t i = 0; i < tin.depth.size(); ++i)
  {
    CHECK(r.tin.depth[i] == tin.depth[i]); // depth по индексам неизменен
  }
}

// Коррекция реально уменьшает число плоских граней на аналитике (эффект виден).
LL_TEST(flat_reduces_on_analytic)
{
  const TinField tin = makeAnalytic();
  const FlatCorrectResult r = correctFlatFaces(tin);
  CHECK(r.flips > 0);
  CHECK(r.flatAfter < r.flatBefore);
}

// Детерминизм: два прогона → байт-идентичный TIN.
LL_TEST(flat_deterministic)
{
  const TinField tin = makeAnalytic();
  const FlatCorrectResult a = correctFlatFaces(tin);
  const FlatCorrectResult b = correctFlatFaces(tin);
  CHECK(a.flips == b.flips);
  CHECK(sameMesh(a.tin.ct.mesh, b.tin.ct.mesh));
}
