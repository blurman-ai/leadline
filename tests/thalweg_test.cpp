#include <cstdio>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "geomorph/thalweg.h"
#include "seabed.h"
#include "stage4.h"
#include "test_harness.h"
#include "tin_field.h"
#include "truth_field.h"

using namespace leadline;

namespace
{
// Веер из 6 треугольников вокруг центра v0; cz — глубина центра, rz — глубина кольца.
TinField fan6(double cz, double rz)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {500, 866}, {-500, 866}, {-1000, 0}, {-500, -866}, {500, -866}};
  t.triangles = {{0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 5}, {0, 5, 6}, {0, 6, 1}};
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, {cz, rz, rz, rz, rz, rz, rz});
}
// Веер из 4 треугольников; кольцо чередует глубины a,b,a,b.
TinField fan4(double cz, double a, double b)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {0, 1000}, {-1000, 0}, {0, -1000}};
  t.triangles = {{0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 1}};
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, {cz, a, b, a, b});
}
CriticalKind kindOf(const TinField &tin) { return classifyCritical(tin, buildDcel(tin.ct))[0].kind; }
} // namespace

// Известные конфигурации: центр глубже кольца → Pit (дно русла); мельче → Peak (гребень); чередование → Saddle.
LL_TEST(thalweg_critical_pit_peak_saddle)
{
  CHECK(kindOf(fan6(10.0, 5.0)) == CriticalKind::Pit); // центр глубже → локальный минимум elevation
  CHECK(kindOf(fan6(5.0, 10.0)) == CriticalKind::Peak); // центр мельче → локальный максимум elevation
  CHECK(kindOf(fan4(7.0, 5.0, 10.0)) == CriticalKind::Saddle); // 4 смены знака
  CHECK(kindOf(fan6(7.0, 7.0)) == CriticalKind::Pit); // плоское: tie-break по индексу → детерминированный экстремум
}

// Прогон на РЕАЛЬНОМ аналитическом дне: есть и питы (канал), и пики (банка), детерминизм.
LL_TEST(thalweg_critical_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<CriticalPoint> cp = classifyCritical(mesh.tin, mesh.dcel);
  int pits = 0, peaks = 0, saddles = 0;
  for (const CriticalPoint &c : cp)
  {
    pits += c.kind == CriticalKind::Pit ? 1 : 0;
    peaks += c.kind == CriticalKind::Peak ? 1 : 0;
    saddles += c.kind == CriticalKind::Saddle ? 1 : 0;
  }
  std::fprintf(stderr, "  критические на дне: вершин=%zu pits=%d peaks=%d saddles=%d\n", cp.size(), pits, peaks,
               saddles);
  CHECK(pits > 0);                                                  // канал/ямы дают питы
  CHECK(peaks > 0);                                                 // банка/гребень дают пики
  CHECK(classifyCritical(mesh.tin, mesh.dcel).size() == cp.size()); // детерминизм
}

// Трассировка сети на дне: каналы строго углубляются (steepest descent), гребни мелеют; детерминизм.
LL_TEST(thalweg_network_descends_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<SurfacePath> net = traceNetwork(mesh.tin, mesh.dcel);
  int channels = 0, ridges = 0, multi = 0;
  for (const SurfacePath &p : net)
  {
    (p.isChannel ? channels : ridges)++;
    if (p.vertices.size() < 2)
    {
      continue;
    }
    ++multi;
    const double z0 = mesh.tin.depth[static_cast<std::size_t>(p.vertices.front())];
    const double z1 = mesh.tin.depth[static_cast<std::size_t>(p.vertices.back())];
    if (p.isChannel)
    {
      CHECK(z1 >= z0); // канал ведёт вниз (глубже)
    }
    else
    {
      CHECK(z1 <= z0); // гребень ведёт вверх (мельче)
    }
  }
  std::fprintf(stderr, "  сеть на дне: каналов=%d гребней=%d (многозвенных=%d)\n", channels, ridges, multi);
  CHECK(channels > 0);
  CHECK(ridges > 0);
  CHECK(multi > 0);
  CHECK(traceNetwork(mesh.tin, mesh.dcel).size() == net.size()); // детерминизм
}
