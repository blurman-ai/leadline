// Диагностика 084(D): ныряет ли TIN-поверхность в синтетический канал, и ПОЧЕМУ поперечные рёбра не
// разворачиваются вдоль русла. Всё на ИСТИННОЙ оси канала (аналитически известна, ground truth).
//  (1) ПРОФИЛЬ ВДОЛЬ ОСИ — истинное дно русла vs наив(P1) vs геоморф. surplus = истина − поверхность.
//  (2) ПОПЕРЕЧНЫЕ РЁБРА ДО/ПОСЛЕ ddtSwap — сколько пересекает ось и висит выше дна; меняет ли это своп.
//      (ВАЖНО: buildStage4Mesh НЕ применяет ddtSwap — мерим чистый Делоне и сами гоняем своп.)
//  (3) ПОЧЕМУ НЕ СВОПНУЛОСЬ — для каждого высокого поперечного ребра: выпуклый ли квад (можно ли флипнуть)
//      и куда легла бы АЛЬТЕРНАТИВНАЯ диагональ (r,s) — тоже мостит поверху? Тогда свопать нечего: у квада
//      нет донной вершины, обе диагонали висят над руслом → нужна вставка (083), не своп.
// ТОЛЬКО логика/замер; пайплайн не трогает. Парный к ddt_truth.cpp (адекватность диагоналей).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <utility>
#include <vector>

#include "dcel.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/ddt.h"
#include "interpolate/sample.h"
#include "predicates.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

constexpr double kScale = 1000.0; // units/meter buildStage4Mesh для аналитики (как ddt_truth)

double axisX(const SeabedParams &p, double y) { return p.channelX0 + p.channelAmp * std::sin(p.channelWave * y); }

// Третья (против ребра he) вершина грани.
int apexOf(const Dcel &d, int he)
{
  const int n2 = d.halfEdges[static_cast<std::size_t>(d.halfEdges[static_cast<std::size_t>(he)].next)].next;
  return d.halfEdges[static_cast<std::size_t>(n2)].origin;
}

struct Cross
{
  double t, px, py, deficit; // доля вдоль, точка пересечения оси, истина−P1_ребра (>0 = выше дна)
  bool crosses;
};

// Пересекает ли отрезок вершин (a,b) ось канала; если да — точка и «насколько выше дна».
Cross crossAxis(const TinField &tin, const Quantizer &q, const SeabedParams &sp, int a, int b)
{
  const std::vector<Point> &V = tin.ct.mesh.vertices;
  const double ax = q.toWorldX(V[static_cast<std::size_t>(a)].x), ay = q.toWorldY(V[static_cast<std::size_t>(a)].y);
  const double bx = q.toWorldX(V[static_cast<std::size_t>(b)].x), by = q.toWorldY(V[static_cast<std::size_t>(b)].y);
  const double sa = ax - axisX(sp, ay), sb = bx - axisX(sp, by);
  if ((sa > 0) == (sb > 0))
  {
    return Cross{0, 0, 0, 0, false};
  }
  const double t = sa / (sa - sb);
  const double px = ax + t * (bx - ax), py = ay + t * (by - ay);
  const double ze = tin.depth[static_cast<std::size_t>(a)] +
                    t * (tin.depth[static_cast<std::size_t>(b)] - tin.depth[static_cast<std::size_t>(a)]);
  return Cross{t, px, py, seabedDepth(sp, px, py) - ze, true};
}

struct XCount
{
  int crossing, high1, high3;
  double worst, wx, wy;
};

// Сколько внутренних рёбер пересекает ось и висит выше дна (deficit). Пересобирает DCEL под текущий TIN.
XCount countTransverse(const TinField &tin, const Quantizer &q, const SeabedParams &sp)
{
  const Dcel d = buildDcel(tin.ct);
  XCount r{0, 0, 0, 0, 0, 0};
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    const HalfEdge &e = d.halfEdges[static_cast<std::size_t>(he)];
    if (e.twin < he || e.twin < 0 || e.constrained || e.wall)
    {
      continue;
    }
    const Cross c = crossAxis(tin, q, sp, e.origin, halfEdgeDest(d, he));
    if (!c.crosses)
    {
      continue;
    }
    ++r.crossing;
    if (c.deficit > 1.0)
    {
      ++r.high1;
    }
    if (c.deficit > 3.0)
    {
      ++r.high3;
    }
    if (c.deficit > r.worst)
    {
      r.worst = c.deficit;
      r.wx = c.px;
      r.wy = c.py;
    }
  }
  return r;
}

void report(const char *lbl, const XCount &x)
{
  std::printf("  %-16s пересекают ось=%-4d  выше дна >1м=%-4d >3м=%-3d  худшее=%.2f м @ (%.0f,%.0f)\n", lbl, x.crossing,
              x.high1, x.high3, x.worst, x.wx, x.wy);
}

} // namespace

int main()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const SeabedParams sp{};
  const TruthField truth = sampleSeabed(sp, spec);
  const Stage4Mesh m = buildStage4Mesh(truth);
  const WallField wf = buildWallField(m.dcel, m.tin);

  // (1) Профиль вдоль оси.
  double sumN = 0.0, sumG = 0.0, maxN = 0.0, maxG = 0.0, worstY = 0.0;
  int n = 0, hint = 0;
  std::printf("(1) ПРОФИЛЬ ВДОЛЬ ОСИ (глубина м, + вниз). surplus = истина − поверхность (>0 = мост поверху)\n");
  for (double y = 20.0; y <= 980.0; y += 20.0)
  {
    const double ax = axisX(sp, y), zt = seabedDepth(sp, ax, y);
    const Point q = m.quant.toGrid(ax, y);
    const int f = locateFace(m.dcel, q, hint);
    if (f < 0)
    {
      continue;
    }
    hint = f;
    const double sN = zt - baryDepth(m.tin, f, q), sG = zt - geomorphDepthAt(m, wf, f, q);
    sumN += sN;
    sumG += sG;
    if (sN > maxN)
    {
      maxN = sN;
      worstY = y;
    }
    maxG = std::max(maxG, sG);
    ++n;
  }
  std::printf("  наив:    surplus mean=%.2f m  max=%.2f m @ y=%.0f\n", sumN / n, maxN, worstY);
  std::printf("  геоморф: surplus mean=%.2f m  max=%.2f m\n\n", sumG / n, maxG);

  // (2) Поперечные рёбра ДО и ПОСЛЕ ddtSwap (своп НЕ в пайплайне — гоняем сами).
  std::printf("(2) ПОПЕРЕЧНЫЕ РЁБРА ДО/ПОСЛЕ ddtSwap (buildStage4Mesh даёт чистый Делоне):\n");
  report("Делоне (baseline)", countTransverse(m.tin, m.quant, sp));
  report("ddt minGain=0.01", countTransverse(ddtSwap(m.tin, kScale, 0.01).tin, m.quant, sp));
  report("ddt minGain=0", countTransverse(ddtSwap(m.tin, kScale, 0.0).tin, m.quant, sp));
  report("ddt mg=0 aw=0.1", countTransverse(ddtSwap(m.tin, kScale, 0.0, 0.1).tin, m.quant, sp));

  // (3) ПОЧЕМУ не свопнулось: классифицируем высокие поперечные рёбра чистого Делоне. Чтобы не выдать
  // желаемое за факт, по КАЖДОМУ проверяем, реально ли своп@mg=0 его убирает (членство в наборе рёбер).
  const Dcel d = buildDcel(m.tin.ct);
  const std::vector<Point> &V = m.tin.ct.mesh.vertices;
  const TinField swapped = ddtSwap(m.tin, kScale, 0.0, 0.1).tin; // самый агрессивный своп
  std::set<std::pair<int, int>> swE;
  for (const Triangle &t : swapped.ct.mesh.triangles)
  {
    for (auto pr : {std::pair<int, int>{t.a, t.b}, {t.b, t.c}, {t.c, t.a}})
    {
      swE.insert({std::min(pr.first, pr.second), std::max(pr.first, pr.second)});
    }
  }
  int nonConvex = 0, bothBridge = 0, altAlongButKept = 0, actuallyFlipped = 0;
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    const HalfEdge &e = d.halfEdges[static_cast<std::size_t>(he)];
    if (e.twin < he || e.twin < 0 || e.constrained || e.wall)
    {
      continue;
    }
    const int p = e.origin, qd = halfEdgeDest(d, he);
    const Cross cur = crossAxis(m.tin, m.quant, sp, p, qd);
    if (!cur.crosses || cur.deficit <= 1.0)
    {
      continue; // интересуют только высокие поперечные
    }
    if (!swE.count({std::min(p, qd), std::max(p, qd)}))
    {
      ++actuallyFlipped; // своп@mg=0 его всё-таки убрал
      continue;
    }
    const int r = apexOf(d, he), s = apexOf(d, e.twin);
    const int o1 =
        orient2d(V[static_cast<std::size_t>(r)], V[static_cast<std::size_t>(s)], V[static_cast<std::size_t>(p)]);
    const int o2 =
        orient2d(V[static_cast<std::size_t>(r)], V[static_cast<std::size_t>(s)], V[static_cast<std::size_t>(qd)]);
    if (!(o1 != 0 && o2 != 0 && (o1 > 0) != (o2 > 0)))
    {
      ++nonConvex; // квад невыпуклый — флип невозможен в принципе
      continue;
    }
    const Cross alt = crossAxis(m.tin, m.quant, sp, r, s); // альтернативная диагональ
    if (alt.crosses && alt.deficit > 1.0)
    {
      ++bothBridge; // обе диагонали мостят высоко — свопать нечего, нужна донная вершина
    }
    else
    {
      ++altAlongButKept; // альт. диагональ вдоль оси ЕСТЬ, но ABN её НЕ выбрал (даже mg=0) — ABN тут слеп
    }
  }
  std::printf("\n(3) ПОЧЕМУ высокие поперечные рёбра (deficit>1м) НЕ свопаются вдоль русла "
              "(своп@mg=0,aw=0.1 — самый агрессивный):\n");
  std::printf("  своп ВСЁ-ТАКИ убрал:                          %d\n", actuallyFlipped);
  std::printf("  квад НЕВЫПУКЛЫЙ (флип невозможен):            %d\n", nonConvex);
  std::printf("  обе диагонали мостят (НЕТ донной вершины):    %d  <- свопом не лечится, нужна вставка 083\n",
              bothBridge);
  std::printf("  альт. вдоль оси ЕСТЬ, но ABN не выбрал:       %d  <- ABN(гладкость) слеп к руслу без донной "
              "точки, не «порог высок»\n",
              altAlongButKept);
  return 0;
}
