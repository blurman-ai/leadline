#include <cmath>
#include <cstddef>
#include <set>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "dcel.h"
#include "geomorph/flow_direction.h"
#include "test_harness.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

struct Mesh
{
  TinField tin;
  Dcel dcel;
};

// Плоский наклонный меш руками: сетка точек на [0,1000]², depth = 5 + 0.02·y (растёт по +y). Constraint-ов
// нет ⇒ чистая Делоне, граница = выпуклая оболочка (без контуров, без «crossing constraints»).
Mesh planeMesh()
{
  CdtInput in;
  for (int j = 0; j <= 10; ++j)
  {
    for (int i = 0; i <= 10; ++i)
    {
      in.nodes.push_back({i * 100, j * 100});
      in.depth.push_back(5.0 + 0.02 * (j * 100));
      in.wallNode.push_back(false);
    }
  }
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return Mesh{buildTinField(ct, in.depth), buildDcel(ct)};
}

} // namespace

// Инвариант 1 (consistency): на наклонной плоскости (глубина растёт по +y) антиградиент каждой грани
// коллинеарен истинному скату — строго вниз по +y, без x-компоненты.
LL_TEST(flow_direction_tilted_plane_points_downslope)
{
  const Mesh mesh = planeMesh();
  int checked = 0;
  for (const FaceFlow &f : faceFlowDirections(mesh.tin))
  {
    if (f.isFlat)
    {
      continue;
    }
    CHECK(std::fabs(f.dirX) < 1e-6); // нет поперечной составляющей
    CHECK(f.dirY > 0.999); // вниз по склону = в сторону большей глубины (+y)
    ++checked;
  }
  CHECK(checked > 0);
}

// Инвариант 2 (переход согласован): цепочка downstreamEdge → neighborFace на монотонном склоне доходит до
// границы за конечное число шагов БЕЗ циклов (на не-pit гранях).
LL_TEST(flow_direction_chain_descends_to_boundary)
{
  const Mesh mesh = planeMesh();
  const int nf = static_cast<int>(mesh.tin.ct.mesh.triangles.size());
  for (const int start : {0, nf / 3, nf / 2})
  {
    std::set<int> seen;
    int f = start;
    bool ok = true;
    while (true)
    {
      if (!seen.insert(f).second)
      {
        ok = false; // вернулись в посещённую грань = цикл
        break;
      }
      const std::optional<int> e = downstreamEdge(mesh.tin, mesh.dcel, f);
      if (!e)
      {
        break; // граница/барьер/pit
      }
      f = neighborFace(mesh.dcel, *e);
      if (f < 0)
      {
        break;
      }
    }
    CHECK(ok);
    CHECK(static_cast<int>(seen.size()) <= nf);
  }
}

// Инвариант 3 (точность предиката): два ТОНКИХ треугольника (высота 5 над базой 1000), общее ребро (1,3) у
// глубокой вершины 3. CDT режет такие по аспекту — собираем меш руками. Сток грани 0 идёт к вершине 3 и
// должен выйти через ВНУТРЕННЕЕ ребро (1,3) к грани 1. Сторона выхода решается ТОЧНЫМ orient2d, не float.
LL_TEST(flow_direction_exit_edge_exact_on_thin_triangle)
{
  ConstrainedTriangulation ct;
  ct.mesh.vertices = {{0, 0}, {1000, 0}, {2000, 0}, {1000, 5}}; // 3 — почти на линии y=0 (тонкие грани)
  ct.mesh.triangles = {Triangle{0, 1, 3}, Triangle{1, 2, 3}}; // общее вертикальное ребро (1,3) при x=1000
  const Dcel dcel = buildDcel(ct);
  const TinField tin = buildTinField(ct, {0.0, 10.0, 20.0, 10.0}); // глубина растёт по +x ⇒ сток грани 0 → +x
  const std::optional<int> e = downstreamEdge(tin, dcel, 0);
  REQUIRE(e.has_value());             // не барьер: выход во внутреннее ребро
  CHECK(neighborFace(dcel, *e) == 1); // сток грани 0 уходит в смежную грань 1
  const int o = dcel.halfEdges[static_cast<std::size_t>(*e)].origin;
  const int d = halfEdgeDest(dcel, *e);
  CHECK(o == 3 || d == 3); // выход через ребро, инцидентное глубокой вершине 3
}

// Инвариант 4 (детерминизм): один вход → байт-идентичный набор FaceFlow.
LL_TEST(flow_direction_is_deterministic)
{
  const Mesh mesh = planeMesh();
  const std::vector<FaceFlow> a = faceFlowDirections(mesh.tin);
  const std::vector<FaceFlow> b = faceFlowDirections(mesh.tin);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].dirX == b[i].dirX);
    CHECK(a[i].dirY == b[i].dirY);
    CHECK(a[i].slope == b[i].slope);
    CHECK(a[i].isFlat == b[i].isFlat);
  }
}
