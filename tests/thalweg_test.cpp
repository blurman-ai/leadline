#include <cmath>
#include <cstddef>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "geomorph/thalweg.h"
#include "predicates.h"
#include "seabed.h"
#include "seabed_fixture.h"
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

// Существует ли полуребро DCEL из u в w (соседние вершины пути обязаны быть связаны ребром TIN).
bool edgeExists(const Dcel &d, int u, int w)
{
  for (std::size_t h = 0; h < d.halfEdges.size(); ++h)
  {
    if (d.halfEdges[h].origin == u && halfEdgeDest(d, static_cast<int>(h)) == w)
    {
      return true;
    }
  }
  return false;
}

// Кривая аналитического дна 201×201 в мире — единый источник для тестов сети, построенный один раз
// и разделяемый всеми read-only тестами (097, путь 2). 201 load-bearing: thalweg_pruned_channel_on_axis
// требует разрешения оси канала для minOffset < 5 — на 101 ломается.
const Stage4Mesh &seabedMesh() { return lltest::sharedAnalyticScene(GridSpec{201, 201, 0.0, 0.0, 5.0, 5.0}).mesh; }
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

// 028-improve: прунинг по знаку plan-кривизны (Hooshyar 2016, curvature-критерий) убирает спурийные
// линии — после прунинга остаётся ≥1 канал, и его вершина ложится на ось русла x=520+120·sin(0.0055·y).
LL_TEST(thalweg_pruned_channel_on_axis)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  int channels = 0;
  double minOffset = 1e9;
  for (const SurfacePath &p : net)
  {
    if (!p.isChannel)
    {
      continue;
    }
    ++channels;
    for (const int v : p.vertices)
    {
      const double wx = mesh.quant.toWorldX(V[static_cast<std::size_t>(v)].x);
      const double wy = mesh.quant.toWorldY(V[static_cast<std::size_t>(v)].y);
      const double off = std::fabs(wx - (520.0 + 120.0 * std::sin(0.0055 * wy)));
      minOffset = off < minOffset ? off : minOffset;
    }
  }
  std::fprintf(stderr, "  pruned: каналов=%d минимальный поперечный отступ к оси=%.2fм\n", channels, minOffset);
  CHECK(channels >= 1);    // канал извлечён
  CHECK(net.size() < 22U); // прунинг реально срезал спурийные (raw=22 на этом дне)
  CHECK(minOffset < 5.0); // вершина канала лежит на дне русла (проверено: ~0.08м)
}

// Determinism: два прогона дают байт-идентичный экспорт (порядок путей, тип, вершины).
LL_TEST(thalweg_pruned_deterministic)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> a = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SurfacePath> b = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  CHECK(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].isChannel == b[i].isChannel);
    CHECK(a[i].vertices == b[i].vertices);
  }
}

// Containment: трасса идёт ПО рёбрам TIN — каждая вершина пути валидна, каждая соседняя пара связана
// ребром DCEL (на этой стадии новых узлов нет; оригиналы не сдвинуты — индексы в исходный массив).
LL_TEST(thalweg_paths_on_real_edges)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const int nv = static_cast<int>(mesh.tin.ct.mesh.vertices.size());
  int checked = 0;
  for (const SurfacePath &p : net)
  {
    for (std::size_t k = 0; k + 1 < p.vertices.size(); ++k)
    {
      CHECK(p.vertices[k] >= 0 && p.vertices[k] < nv);
      CHECK(edgeExists(mesh.dcel, p.vertices[k], p.vertices[k + 1]));
      ++checked;
    }
  }
  std::fprintf(stderr, "  containment: проверено сегментов=%d\n", checked);
  CHECK(checked > 0);
}

namespace
{
// Суммарный излом (turning angle, радианы) полилинии точек — мера дисперсности трассы (D8-зубцы).
double totalTurning(const std::vector<Point> &pts)
{
  double s = 0.0;
  for (std::size_t k = 1; k + 1 < pts.size(); ++k)
  {
    const double ax = static_cast<double>(pts[k].x - pts[k - 1].x);
    const double ay = static_cast<double>(pts[k].y - pts[k - 1].y);
    const double bx = static_cast<double>(pts[k + 1].x - pts[k].x);
    const double by = static_cast<double>(pts[k + 1].y - pts[k].y);
    const double na = std::hypot(ax, ay), nb = std::hypot(bx, by);
    if (na < 1e-9 || nb < 1e-9)
    {
      continue;
    }
    const double c = std::max(-1.0, std::min(1.0, (ax * bx + ay * by) / (na * nb)));
    s += std::acos(c);
  }
  return s;
}
double rawTurning(const std::vector<int> &vids, const std::vector<Point> &V)
{
  std::vector<Point> pts;
  for (const int v : vids)
  {
    pts.push_back(V[static_cast<std::size_t>(v)]);
  }
  return totalTurning(pts);
}
} // namespace

// 028b: face-based слоуплайн (Orlandini-Moretti 2014) глаже edge-following — суммарный излом трассы по
// ВСЕЙ сети строго меньше, чем у дисперсной vertex-сети на аналитическом канале+банке.
LL_TEST(thalweg_smooth_less_turning)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SmoothPath> sm = smoothNetwork(mesh.tin, mesh.dcel, net);
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  double rawSum = 0.0, smoothSum = 0.0;
  for (const SurfacePath &p : net)
  {
    rawSum += rawTurning(p.vertices, V);
  }
  for (const SmoothPath &p : sm)
  {
    smoothSum += totalTurning(p.pts);
  }
  std::fprintf(stderr, "  гладкость: raw turning=%.2f рад, smooth=%.2f рад (−%.0f%%)\n", rawSum, smoothSum,
               100.0 * (rawSum - smoothSum) / rawSum);
  CHECK(sm.size() == net.size());
  CHECK(smoothSum < rawSum);        // недисперсная трасса спрямляет зубцы
  CHECK(smoothSum < 0.85 * rawSum); // и заметно — не на крохи
}

// Containment: КАЖДАЯ новая точка трассы (внутренняя, face≥0) строго внутри своей грани по ТОЧНОМУ orient2d
// — для CCW-грани orient2d(ребро, точка) ≥ 0 на всех трёх рёбрах. Концы — оригинал-вершины (face может
// относиться к смежной грани, проверяем только внутренние с валидной гранью).
LL_TEST(thalweg_smooth_containment_orient2d)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SmoothPath> sm = smoothNetwork(mesh.tin, mesh.dcel, net);
  const Dcel &d = mesh.dcel;
  int checked = 0;
  for (const SmoothPath &p : sm)
  {
    REQUIRE(p.pts.size() == p.face.size());
    for (std::size_t k = 1; k + 1 < p.pts.size(); ++k) // внутренние точки
    {
      const int f = p.face[k];
      if (f < 0)
      {
        continue;
      }
      for (int e = 0; e < 3; ++e)
      {
        const int he = 3 * f + e;
        const Point &a = d.vertices[static_cast<std::size_t>(d.halfEdges[static_cast<std::size_t>(he)].origin)];
        const Point &b = d.vertices[static_cast<std::size_t>(halfEdgeDest(d, he))];
        CHECK(orient2d(a, b, p.pts[k]) >= 0); // не снаружи грани (на ребре = 0 ок)
      }
      ++checked;
    }
  }
  std::fprintf(stderr, "  containment: проверено новых точек=%d\n", checked);
  CHECK(checked > 0);
}

// Оригиналы immutable: первая и последняя точка каждой гладкой трассы РАВНЫ исходным концам vertex-пути
// (нулевое смещение координаты).
LL_TEST(thalweg_smooth_endpoints_immutable)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SmoothPath> sm = smoothNetwork(mesh.tin, mesh.dcel, net);
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  for (std::size_t i = 0; i < net.size(); ++i)
  {
    REQUIRE(!sm[i].pts.empty());
    CHECK(sm[i].pts.front() == V[static_cast<std::size_t>(net[i].vertices.front())]);
    CHECK(sm[i].pts.back() == V[static_cast<std::size_t>(net[i].vertices.back())]);
  }
}

// Determinism: два прогона smoothNetwork → байт-идентичные точки и грани.
LL_TEST(thalweg_smooth_deterministic)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SmoothPath> a = smoothNetwork(mesh.tin, mesh.dcel, net);
  const std::vector<SmoothPath> b = smoothNetwork(mesh.tin, mesh.dcel, net);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].pts == b[i].pts);
    CHECK(a[i].face == b[i].face);
  }
}

// vertexAccum: per-vertex накопление = макс по инцидентным граням (af.incident[v] → грань = he/3).
LL_TEST(thalweg_vertex_accum_max_incident_face)
{
  FlowAccum fa;
  fa.area = {10.0, 20.0, 30.0}; // площади/накопление трёх граней
  AnisoField af;
  af.incident.resize(3);
  af.incident[0] = {0, 1}; // грани 0,0 → max 10
  af.incident[1] = {3, 6}; // грани 1,2 → max 30
  af.incident[2] = {4};    // грань 1 → 20
  const std::vector<double> va = vertexAccum(fa, af);
  REQUIRE(va.size() == 3);
  CHECK(va[0] == 10.0);
  CHECK(va[1] == 30.0);
  CHECK(va[2] == 20.0);
}

// pruneBySignificance (Moretti-Orlandini): канал держим по drainage-area, гребень по dispersal-area;
// линию ниже порога режем. Значимость = медиана по ВНУТРЕННИМ вершинам (концы исключены).
LL_TEST(thalweg_prune_by_significance)
{
  const std::vector<double> drain = {1.0, 200.0, 1.0, 1.0}; // внутр. вершина 1 канала: высок drainage
  const std::vector<double> disp = {1.0, 8.0, 1.0, 1.0}; // внутр. вершина 1 гребня: низок dispersal
  std::vector<SurfacePath> net;
  net.push_back(SurfacePath{{0, 1, 2}, true});  // канал: sig=drain[1]=200 ≥ 50 → держим
  net.push_back(SurfacePath{{0, 1, 2}, false}); // гребень: sig=disp[1]=8 < 50 → режем
  const std::vector<SurfacePath> out = pruneBySignificance(net, drain, disp, 50.0);
  REQUIRE(out.size() == 1);
  CHECK(out[0].isChannel == true); // остался только значимый канал
}
