// Probe: на КАЖДОМ проходе кластер-рефайнмента мерим расстояние ВСТАВЛЕННЫХ точек до ближайшего КОНТУРА
// (non-wall constraint). Гипотеза: на проходах 3+ точки прижимаются к контуру (близко → тонкие грани →
// каскад), а на 1–2 — в открытом интерьере. Чистая диагностика, ничего не коммитит в пайплайн.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "geomorph/sliver.h"
#include "preprocess/contour_collapse.h"

using namespace leadline;

namespace
{

double ptSegDist2(const Point &p, const Point &a, const Point &b)
{
  const double ax = static_cast<double>(a.x);
  const double ay = static_cast<double>(a.y);
  const double dx = static_cast<double>(b.x) - ax;
  const double dy = static_cast<double>(b.y) - ay;
  const double l2 = dx * dx + dy * dy;
  double t = (l2 > 0.0) ? ((static_cast<double>(p.x) - ax) * dx + (static_cast<double>(p.y) - ay) * dy) / l2 : 0.0;
  t = std::max(0.0, std::min(1.0, t));
  const double ex = static_cast<double>(p.x) - (ax + t * dx);
  const double ey = static_cast<double>(p.y) - (ay + t * dy);
  return ex * ex + ey * ey;
}

double minDistToContour(const Point &p, const CdtInput &in)
{
  double best = 1e300;
  for (const ConstraintSegment &cs : in.constraints)
  {
    if (cs.wall)
    {
      continue;
    }
    best = std::min(best,
                    ptSegDist2(p, in.nodes[static_cast<std::size_t>(cs.u)], in.nodes[static_cast<std::size_t>(cs.v)]));
  }
  return std::sqrt(best);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: sliver_distprobe <chart>\n");
    return 2;
  }
  const SparseChart chart = readChart(argv[1]);
  CdtInput cur = collapseContourNeedles(cdtInputFromChart(chart)).input;
  std::printf("проход | вставлено | dist-до-контура (grid-ед.): min / median / mean / p90\n");
  for (int pass = 1; pass <= 6; ++pass)
  {
    const ConstrainedTriangulation ct = delaunayConstrained(cur.nodes, cur.constraints);
    const CdtInput next = refineSliverClusters(cur, ct.mesh, 10.0, 30.0, 0.05);
    std::vector<double> d;
    for (std::size_t i = cur.nodes.size(); i < next.nodes.size(); ++i)
    {
      d.push_back(minDistToContour(next.nodes[i], cur));
    }
    std::sort(d.begin(), d.end());
    if (d.empty())
    {
      std::printf("  %d    | 0 (фикс-точка)\n", pass);
      break;
    }
    const double sum = std::accumulate(d.begin(), d.end(), 0.0);
    std::printf("  %d    | %6zu    | %.0f / %.0f / %.0f / %.0f\n", pass, d.size(), d.front(), d[d.size() / 2],
                sum / static_cast<double>(d.size()), d[d.size() * 9 / 10]);
    cur = next;
  }
  return 0;
}
