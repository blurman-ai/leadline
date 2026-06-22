#include <cmath>
#include <cstddef>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "dcel.h"
#include "geomorph/flow_accum.h"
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

// Сетка 11×11 на [0,1000]² с произвольной depth(i,j). Без constraint-ов ⇒ чистая Делоне.
Mesh gridMesh(double (*depth)(int, int))
{
  CdtInput in;
  for (int j = 0; j <= 10; ++j)
  {
    for (int i = 0; i <= 10; ++i)
    {
      in.nodes.push_back({i * 100, j * 100});
      in.depth.push_back(depth(i, j));
      in.wallNode.push_back(false);
    }
  }
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  return Mesh{buildTinField(ct, in.depth), buildDcel(ct)};
}

double planeDepth(int, int j) { return 5.0 + 0.02 * (j * 100); } // растёт по +y

double bowlDepth(int i, int j) // чаша: центр (500,500) глубже всего ⇒ депрессия, сток к центру
{
  const double dx = i * 100 - 500;
  const double dy = j * 100 - 500;
  return 100.0 - 0.0001 * (dx * dx + dy * dy);
}

double totalArea(const TinField &tin)
{
  double s = 0.0;
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    const Point &a = v[static_cast<std::size_t>(t.a)];
    const Point &b = v[static_cast<std::size_t>(t.b)];
    const Point &c = v[static_cast<std::size_t>(t.c)];
    s += 0.5 * std::fabs(static_cast<double>(b.x - a.x) * static_cast<double>(c.y - a.y) -
                         static_cast<double>(b.y - a.y) * static_cast<double>(c.x - a.x));
  }
  return s;
}

} // namespace

// Conservation: на ацикличном склоне сумма A по «устьям» (грань без downstream) = суммарной площади граней —
// вклад массы не теряется и не дублируется.
LL_TEST(flow_accum_conserves_area_on_slope)
{
  const Mesh mesh = gridMesh(planeDepth);
  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  double outletSum = 0.0;
  for (int f = 0; f < static_cast<int>(fa.area.size()); ++f)
  {
    if (!downstreamEdge(mesh.tin, mesh.dcel, f)) // устье: сток дальше не уходит
    {
      outletSum += fa.area[static_cast<std::size_t>(f)];
    }
  }
  const double total = totalArea(mesh.tin);
  std::fprintf(stderr, "  conservation: Σ устья=%.1f Σ Δ=%.1f\n", outletSum, total);
  CHECK(std::fabs(outletSum - total) < 1e-6 * total);
}

// Топопорядок: у грани НИЖЕ по течению накопление ≥ накопления контрибьютора (площадь только растёт вниз).
LL_TEST(flow_accum_monotone_downstream)
{
  const Mesh mesh = gridMesh(planeDepth);
  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  int checked = 0;
  for (int f = 0; f < static_cast<int>(fa.area.size()); ++f)
  {
    const std::optional<int> e = downstreamEdge(mesh.tin, mesh.dcel, f);
    if (!e || fa.sink[static_cast<std::size_t>(f)])
    {
      continue;
    }
    const int g = neighborFace(mesh.dcel, *e);
    CHECK(fa.area[static_cast<std::size_t>(g)] >= fa.area[static_cast<std::size_t>(f)]);
    ++checked;
  }
  CHECK(checked > 0);
}

// Детерминизм: два прогона → байт-идентичные A/sca/slope/sink.
LL_TEST(flow_accum_is_deterministic)
{
  const Mesh mesh = gridMesh(planeDepth);
  const FlowAccum a = flowAccumulate(mesh.tin, mesh.dcel);
  const FlowAccum b = flowAccumulate(mesh.tin, mesh.dcel);
  REQUIRE(a.area.size() == b.area.size());
  for (std::size_t i = 0; i < a.area.size(); ++i)
  {
    CHECK(a.area[i] == b.area[i]);
    CHECK(a.sca[i] == b.sca[i]);
    CHECK(a.sink[i] == b.sink[i]);
  }
}

// Депрессия: чаша (центр глубже) — flowAccumulate ЗАВЕРШАЕТСЯ (не виснет), сток КОНЦЕНТРИРУЕТСЯ к центру
// (макс. накопление ≫ среднего), накопление конечно (без NaN).
LL_TEST(flow_accum_concentrates_in_depression)
{
  const Mesh mesh = gridMesh(bowlDepth);
  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  double mx = 0.0;
  double sum = 0.0;
  for (const double a : fa.area)
  {
    CHECK(std::isfinite(a));
    mx = a > mx ? a : mx;
    sum += a;
  }
  const double mean = sum / static_cast<double>(fa.area.size());
  std::fprintf(stderr, "  депрессия: макс A=%.0f средн=%.0f\n", mx, mean);
  CHECK(mx > 5.0 * mean); // сток собрался в депрессии, а не размазан
}
