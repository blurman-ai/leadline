#include <cmath>
#include <cstddef>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "dcel.h"
#include "geomorph/flow_accum.h"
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

double bowlDepth(int i, int j) // чаша: центр (500,500) глубже всего ⇒ замкнутая депрессия (breach-pit)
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

// Грань-устье priority-flood = имеет ребро-границу домена (стена/край оболочки): туда сток уходит за пределы.
bool isOutlet(const Dcel &dcel, int f)
{
  for (int k = 0; k < 3; ++k)
  {
    if (neighborFace(dcel, 3 * f + k) < 0)
    {
      return true;
    }
  }
  return false;
}

} // namespace

// Conservation: priority-flood гарантирует, что каждая грань дренирует к границе ⇒ сумма A по граням-устьям
// = суммарной площади всех граней (масса не теряется и не дублируется).
LL_TEST(flow_accum_conserves_area_to_boundary)
{
  const Mesh mesh = gridMesh(planeDepth);
  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  double outletSum = 0.0;
  for (int f = 0; f < static_cast<int>(fa.area.size()); ++f)
  {
    if (isOutlet(mesh.dcel, f))
    {
      outletSum += fa.area[static_cast<std::size_t>(f)];
    }
  }
  const double total = totalArea(mesh.tin);
  std::fprintf(stderr, "  conservation: Σ устья=%.1f Σ Δ=%.1f\n", outletSum, total);
  CHECK(std::fabs(outletSum - total) < 1e-6 * total);
}

// Ацикличность/полнота: priority-flood дренирует КАЖДУЮ грань — на монотонном склоне breach-pit нет
// (sink=0). Накопление конечно (без NaN), не превышает суммарной площади.
LL_TEST(flow_accum_no_pits_on_slope)
{
  const Mesh mesh = gridMesh(planeDepth);
  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  const double total = totalArea(mesh.tin);
  int sinks = 0;
  for (int f = 0; f < static_cast<int>(fa.area.size()); ++f)
  {
    sinks += fa.sink[static_cast<std::size_t>(f)] ? 1 : 0;
    CHECK(std::isfinite(fa.area[static_cast<std::size_t>(f)]));
    CHECK(fa.area[static_cast<std::size_t>(f)] <= total * (1.0 + 1e-9));
  }
  CHECK(sinks == 0); // на чистом склоне замкнутых депрессий нет
}

// Депрессия: чаша (центр глубже) — priority-flood BREACH'ит её к границе (всё дренирует, reached везде),
// дно чаши помечено sink (breach-pit interior), сток КОНЦЕНТРИРУЕТСЯ (макс A ≫ среднего).
LL_TEST(flow_accum_breaches_depression)
{
  const Mesh mesh = gridMesh(bowlDepth);
  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  double mx = 0.0;
  double sum = 0.0;
  int sinks = 0;
  for (std::size_t i = 0; i < fa.area.size(); ++i)
  {
    CHECK(std::isfinite(fa.area[i]));
    mx = fa.area[i] > mx ? fa.area[i] : mx;
    sum += fa.area[i];
    sinks += fa.sink[i] ? 1 : 0;
  }
  const double mean = sum / static_cast<double>(fa.area.size());
  std::fprintf(stderr, "  чаша: макс A=%.0f средн=%.0f sink(breach-pit)=%d\n", mx, mean, sinks);
  CHECK(mx > 5.0 * mean); // сток собрался по breach-каналу чаши
  CHECK(sinks >= 1);      // дно чаши помечено как замкнутая депрессия
}

// Детерминизм: два прогона → байт-идентичные A/sca/sink (ready-набор и PQ-ties по face-index).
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
