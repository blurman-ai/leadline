// Мера ПРАВИЛЬНОСТИ DDT (084) на СИНТЕТИКЕ — два взгляда, т.к. одной точности мало:
//  (1) RMSE против плотной truth — попадание в глубину. НО часто недоступно (на реальной карте
//      плотного DTM нет) и не главное.
//  (2) МОРФОЛОГИЧЕСКАЯ АДЕКВАТНОСТЬ — насколько диагонали идут ВДОЛЬ НАСТОЯЩЕГО рельефа (истинный
//      градиент дна → «вдоль изобаты»), по регионам. Это «адекватность рельефу, который держит в
//      голове картограф»: русло течёт, склон гладкий — БЕЗ плотной истины проверяемо структурой.
// DDT меняет диагонали → меняет обе меры. Свип факторов (minGain, alignWeight) — «что на что влияет».
// Метрики на ИСТИННОМ градиенте (truth-side), независимы от структур-тензора, что оптимизирует DDT.
// ТОЛЬКО логика. Тут будут расти факторы пайплайна.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <utility>
#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/ddt.h"
#include "seabed.h"
#include "stage4.h"
#include "tin_field.h"
#include "truth_field.h"
#include "validate/error_metrics.h"

using namespace leadline;

namespace
{

constexpr double kAnalyticScale = 1000.0; // units/meter Quantizer'а buildStage4Mesh

struct Quad4
{
  double v[4]; // по регионам: channel, bank, slope, wall
};

// RMSE наив(P1) против truth по регионам — пересобирает dcel/af под текущий TIN.
Quad4 rmseNaive(const TinField &tin, const TruthField &truth, const Quantizer &q, const SeabedParams &sp)
{
  const Dcel dcel = buildDcel(tin.ct);
  const AnisoField af = buildAnisoField(tin, dcel, AnisoParams{});
  const ValidationInput vi{tin, dcel, af, truth, q, sp};
  Quad4 r{};
  for (const RegionReport &rep : regionReports(vi))
  {
    r.v[static_cast<int>(rep.region)] = rep.naive.rmse;
  }
  return r;
}

// Истинный градиент дна в мировой точке (центр. разности по плотной truth) → magnitude и
// «вдоль-изобаты» ось в double-angle (perp градиента). mag=0 на плоском (направление неопределимо).
void trueAxis(const TruthField &t, double wx, double wy, double &c2, double &s2, double &mag)
{
  const double sxw = t.worldX(1) - t.worldX(0), syw = t.worldY(1) - t.worldY(0);
  int i = static_cast<int>(std::lround((wx - t.worldX(0)) / sxw));
  int j = static_cast<int>(std::lround((wy - t.worldY(0)) / syw));
  i = std::max(1, std::min(t.nx() - 2, i));
  j = std::max(1, std::min(t.ny() - 2, j));
  const double gx = (t.at(i + 1, j) - t.at(i - 1, j)) / (2.0 * sxw);
  const double gy = (t.at(i, j + 1) - t.at(i, j - 1)) / (2.0 * syw);
  mag = std::hypot(gx, gy);
  if (mag == 0.0)
  {
    c2 = 1.0;
    s2 = 0.0;
    return;
  }
  // ось вдоль-изобаты = perp градиента; double-angle perp = −(cos2θ_grad), −(sin2θ_grad)
  const double c2g = (gx * gx - gy * gy) / (mag * mag), s2g = 2.0 * gx * gy / (mag * mag);
  c2 = -c2g;
  s2 = -s2g;
}

// |grad|-взвешенное среднее выравнивания диагоналей с ИСТИННОЙ осью вдоль-изобаты, по регионам.
// 1 = диагональ вдоль рельефа, 0 = поперёк. Вес = крутизна (на плоском направление неважно).
Quad4 adequacy(const TinField &tin, const TruthField &truth, const Quantizer &q, const SeabedParams &sp)
{
  const Dcel dcel = buildDcel(tin.ct);
  const std::vector<Point> &V = tin.ct.mesh.vertices;
  double num[4] = {0, 0, 0, 0}, den[4] = {0, 0, 0, 0};
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    if (e.twin < he || e.twin < 0 || e.constrained || e.wall)
    {
      continue;
    }
    const int a = e.origin, b = halfEdgeDest(dcel, he);
    const double mx = q.toWorldX((V[static_cast<std::size_t>(a)].x + V[static_cast<std::size_t>(b)].x) / 2);
    const double my = q.toWorldY((V[static_cast<std::size_t>(a)].y + V[static_cast<std::size_t>(b)].y) / 2);
    double fc2, fs2, mag;
    trueAxis(truth, mx, my, fc2, fs2, mag);
    if (mag == 0.0)
    {
      continue;
    }
    const double dx = static_cast<double>(V[static_cast<std::size_t>(b)].x - V[static_cast<std::size_t>(a)].x);
    const double dy = static_cast<double>(V[static_cast<std::size_t>(b)].y - V[static_cast<std::size_t>(a)].y);
    const double l2 = dx * dx + dy * dy;
    if (l2 == 0.0)
    {
      continue;
    }
    const double align = 0.5 * (1.0 + ((dx * dx - dy * dy) / l2) * fc2 + (2.0 * dx * dy / l2) * fs2);
    const int r = static_cast<int>(regionOf(sp, mx, my));
    num[r] += mag * align;
    den[r] += mag;
  }
  Quad4 out{};
  for (int r = 0; r < 4; ++r)
  {
    out.v[r] = den[r] > 0.0 ? num[r] / den[r] : 0.0;
  }
  return out;
}

// align диагонали (a,b) с истинной осью вдоль-изобаты в её середине; mag = |grad| (вес/важность).
double alignEdge(const TinField &tin, const TruthField &truth, const Quantizer &q, int a, int b, double &mag)
{
  const std::vector<Point> &V = tin.ct.mesh.vertices;
  const double mx = q.toWorldX((V[static_cast<std::size_t>(a)].x + V[static_cast<std::size_t>(b)].x) / 2);
  const double my = q.toWorldY((V[static_cast<std::size_t>(a)].y + V[static_cast<std::size_t>(b)].y) / 2);
  double c2, s2;
  trueAxis(truth, mx, my, c2, s2, mag);
  const double dx = static_cast<double>(V[static_cast<std::size_t>(b)].x - V[static_cast<std::size_t>(a)].x);
  const double dy = static_cast<double>(V[static_cast<std::size_t>(b)].y - V[static_cast<std::size_t>(a)].y);
  const double l2 = dx * dx + dy * dy;
  if (l2 == 0.0)
  {
    mag = 0.0;
    return 0.0;
  }
  return 0.5 * (1.0 + ((dx * dx - dy * dy) / l2) * c2 + (2.0 * dx * dy / l2) * s2);
}

int apexLocal(const Dcel &d, int he)
{
  const int n1 = d.halfEdges[static_cast<std::size_t>(he)].next;
  const int n2 = d.halfEdges[static_cast<std::size_t>(n1)].next;
  return d.halfEdges[static_cast<std::size_t>(n2)].origin;
}

// ОХОТА ЗА РЕГРЕССИЯМИ (принцип «ноль видимых неадекватностей»): по каждому флипу сравнить
// адекватность СТАРОЙ диагонали (a,b) и НОВОЙ (apex,apex2) против ИСТИННОГО рельефа. Ищем места, где
// DDT сделал ХУЖЕ (align упал) — это кандидаты на видимый артефакт. Печатает счёт регрессий и худшее
// место (мир. координаты — пойти посмотреть глазом). worstAcross = самая «поперёк рельефа» НОВАЯ
// диагональ в крутой зоне (max (1−align)·|grad|).
void worstCase(const char *lbl, const TinField &before, const TinField &after, const TruthField &truth,
               const Quantizer &q)
{
  const Dcel d = buildDcel(before.ct);
  const std::vector<Point> &V = before.ct.mesh.vertices;
  std::set<std::pair<int, int>> afterE;
  for (const Triangle &t : after.ct.mesh.triangles)
  {
    for (auto pr : {std::pair<int, int>{t.a, t.b}, {t.b, t.c}, {t.c, t.a}})
    {
      afterE.insert({std::min(pr.first, pr.second), std::max(pr.first, pr.second)});
    }
  }
  int flips = 0, regress = 0;
  double worstDrop = 0.0, dx_ = 0.0, dy_ = 0.0, worstAcross = 0.0, ax_ = 0.0, ay_ = 0.0;
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    const HalfEdge &e = d.halfEdges[static_cast<std::size_t>(he)];
    if (e.twin < he || e.twin < 0 || e.constrained || e.wall)
    {
      continue;
    }
    const int a = e.origin, b = halfEdgeDest(d, he);
    if (afterE.count({std::min(a, b), std::max(a, b)}))
    {
      continue; // ребро уцелело — не флипалось
    }
    const int c = apexLocal(d, he), s = apexLocal(d, e.twin);
    double magOld = 0.0, magNew = 0.0;
    const double aOld = alignEdge(before, truth, q, a, b, magOld);
    const double aNew = alignEdge(before, truth, q, c, s, magNew);
    if (magNew == 0.0)
    {
      continue;
    }
    ++flips;
    const double drop = (aOld - aNew) * magNew; // упала ли адекватность (взвеш. крутизной)
    if (aNew < aOld)
    {
      ++regress;
      if (drop > worstDrop)
      {
        worstDrop = drop;
        dx_ = q.toWorldX((V[static_cast<std::size_t>(c)].x + V[static_cast<std::size_t>(s)].x) / 2);
        dy_ = q.toWorldY((V[static_cast<std::size_t>(c)].y + V[static_cast<std::size_t>(s)].y) / 2);
      }
    }
    const double across = (1.0 - aNew) * magNew;
    if (across > worstAcross)
    {
      worstAcross = across;
      ax_ = q.toWorldX((V[static_cast<std::size_t>(c)].x + V[static_cast<std::size_t>(s)].x) / 2);
      ay_ = q.toWorldY((V[static_cast<std::size_t>(c)].y + V[static_cast<std::size_t>(s)].y) / 2);
    }
  }
  std::printf("  [%s] флипов=%d  РЕГРЕССИЙ(адекватность упала)=%d  худшая@(%.0f,%.0f) drop·|g|=%.4f | "
              "самая-поперёк новая@(%.0f,%.0f) (1−a)·|g|=%.4f\n",
              lbl, flips, regress, dx_, dy_, worstDrop, ax_, ay_, worstAcross);
}

} // namespace

int main()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const SeabedParams sp{};
  const TruthField truth = sampleSeabed(sp, spec);
  const Stage4Mesh m = buildStage4Mesh(truth);
  const Quad4 br = rmseNaive(m.tin, truth, m.quant, sp);
  const Quad4 ba = adequacy(m.tin, truth, m.quant, sp);

  std::printf("BASELINE  naive RMSE(m): channel=%.4f bank=%.4f slope=%.4f wall=%.4f\n", br.v[0], br.v[1], br.v[2],
              br.v[3]);
  std::printf("  морфо-адекватность[0..1]: channel=%.3f bank=%.3f slope=%.3f (1=вдоль рельефа)\n\n", ba.v[0], ba.v[1],
              ba.v[2]);
  std::printf("Δ RMSE (− = точнее) | Δ адекватность (+ = вдоль рельефа), по {channel,bank,slope}:\n");
  std::printf("%-18s | %22s | %22s | flips\n", "config", "Δ RMSE c/b/s", "Δ adeq c/b/s");

  struct Cfg
  {
    double mg, aw;
  };
  const Cfg cfgs[] = {{0.01, 0.0}, {0.005, 0.0}, {0.0, 0.0}, {0.01, 0.02}, {0.01, 0.05}, {0.005, 0.05}, {0.0, 0.1}};
  for (const Cfg &c : cfgs)
  {
    const DdtResult r = ddtSwap(m.tin, kAnalyticScale, c.mg, c.aw);
    const Quad4 ar = rmseNaive(r.tin, truth, m.quant, sp);
    const Quad4 aa = adequacy(r.tin, truth, m.quant, sp);
    char lbl[32];
    std::snprintf(lbl, sizeof(lbl), "mg=%.3g aw=%.3g", c.mg, c.aw);
    std::printf("%-18s | %+6.4f %+6.4f %+6.4f | %+6.3f %+6.3f %+6.3f | %d\n", lbl, ar.v[0] - br.v[0], ar.v[1] - br.v[1],
                ar.v[2] - br.v[2], aa.v[0] - ba.v[0], aa.v[1] - ba.v[1], aa.v[2] - ba.v[2], r.flips);
  }

  std::printf("\nОХОТА ЗА РЕГРЕССИЯМИ (принцип «ноль видимых неадекватностей» — не средние, а худшее место):\n");
  for (const Cfg &c : {Cfg{0.01, 0.0}, Cfg{0.0, 0.0}, Cfg{0.01, 0.05}, Cfg{0.0, 0.1}})
  {
    char lbl[32];
    std::snprintf(lbl, sizeof(lbl), "mg=%.3g aw=%.3g", c.mg, c.aw);
    const DdtResult r = ddtSwap(m.tin, kAnalyticScale, c.mg, c.aw);
    worstCase(lbl, m.tin, r.tin, truth, m.quant);
  }
  return 0;
}
