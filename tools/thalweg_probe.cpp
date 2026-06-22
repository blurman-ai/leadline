// РАССЛЕДОВАНИЕ: откуда гребни (red) в каналах? На аналитическом дне дампим КАЖДЫЙ raw-гребень (isChannel
// =false, до прунинга): длину, диапазон elevation, долю внутренних вершин с κc>0 (критерий гребня), и
// близость к оси канала x=520+120·sin(0.0055·y). Гипотеза: седло «канального перевала» даёт подъём по
// СТЕНКЕ канала (склон, κc≈0), а не дивергентный гребень — и прунинг 0.5 его не режет. ИНСТРУМЕНТ (ungated).
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <vector>

#include "geomorph/curvature.h"
#include "geomorph/thalweg.h"
#include "interpolate/aniso_estimator.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

double curvAt(const TinField &tin, const Dcel &d, const AnisoField &af, int v)
{
  if (af.incident[static_cast<std::size_t>(v)].empty())
  {
    return 0.0;
  }
  const int face = af.incident[static_cast<std::size_t>(v)][0] / 3;
  return planCurvatureAt(tin, d, af, face, tin.ct.mesh.vertices[static_cast<std::size_t>(v)]);
}

// Поперечный отступ точки от оси канала (минимум |x - axis(y)| по факту в одной точке).
double distToChannelAxis(double wx, double wy)
{
  const SeabedParams p;
  return std::fabs(wx - (p.channelX0 + p.channelAmp * std::sin(p.channelWave * wy)));
}

} // namespace

int main()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const TinField &tin = mesh.tin;
  const std::vector<Point> &V = tin.ct.mesh.vertices;

  int ridge = 0;
  for (const SurfacePath &pth : traceNetwork(tin, mesh.dcel))
  {
    if (pth.isChannel)
    {
      continue;
    }
    const int n = static_cast<int>(pth.vertices.size());
    double zmin = 1e300, zmax = -1e300, axisMin = 1e300;
    int pos = 0, neg = 0, run = 0, bestRun = 0, runStart = 0, bestStart = 0;
    for (int i = 0; i < n; ++i)
    {
      const int v = pth.vertices[static_cast<std::size_t>(i)];
      const double z = -tin.depth[static_cast<std::size_t>(v)];
      zmin = z < zmin ? z : zmin;
      zmax = z > zmax ? z : zmax;
      const double wx = mesh.quant.toWorldX(V[static_cast<std::size_t>(v)].x);
      const double wy = mesh.quant.toWorldY(V[static_cast<std::size_t>(v)].y);
      axisMin = distToChannelAxis(wx, wy) < axisMin ? distToChannelAxis(wx, wy) : axisMin;
      const double kc = curvAt(tin, mesh.dcel, mesh.af, v); // ВСЕ вершины, включая эндпоинты
      pos += kc > 0.0 ? 1 : 0;
      neg += kc < 0.0 ? 1 : 0;
      if (kc > 0.0) // подряд κc>0 (дивергентный гребневой участок)
      {
        if (run++ == 0)
        {
          runStart = i;
        }
        if (run > bestRun)
        {
          bestRun = run;
          bestStart = runStart;
        }
      }
      else
      {
        run = 0;
      }
    }
    // elevation/axis на КОНЦАХ лучшего непрерывного κc>0 участка (что осталось бы после тримминга)
    const int rs = pth.vertices[static_cast<std::size_t>(bestStart)];
    const int re = pth.vertices[static_cast<std::size_t>(bestStart + (bestRun ? bestRun - 1 : 0))];
    const double zrs = -tin.depth[static_cast<std::size_t>(rs)], zre = -tin.depth[static_cast<std::size_t>(re)];
    std::printf("R%-3d n=%-2d elev[%.1f..%.1f] κc>0=%d <0=%d | axisMin=%.0f || bestRun=%d elev[%.1f..%.1f]\n", ridge, n,
                zmin, zmax, pos, neg, axisMin, bestRun, zrs < zre ? zrs : zre, zrs < zre ? zre : zrs);
    if (zmin < -18.0 && axisMin < 40.0) // приканальный спурий: повершинный дамп elev/axis/κc(величина)
    {
      for (int i = 0; i < n; ++i)
      {
        const int v = pth.vertices[static_cast<std::size_t>(i)];
        const double wx = mesh.quant.toWorldX(V[static_cast<std::size_t>(v)].x);
        const double wy = mesh.quant.toWorldY(V[static_cast<std::size_t>(v)].y);
        const double zv = -tin.depth[static_cast<std::size_t>(v)];
        int lower = 0, nb = 0;
        for (const int he : mesh.af.incident[static_cast<std::size_t>(v)])
        {
          const int u = mesh.dcel.halfEdges[static_cast<std::size_t>(he)].origin == v
                            ? halfEdgeDest(mesh.dcel, he)
                            : mesh.dcel.halfEdges[static_cast<std::size_t>(he)].origin;
          lower += (-tin.depth[static_cast<std::size_t>(u)]) < zv ? 1 : 0;
          ++nb;
        }
        std::printf("    R%d[%d] elev=%.1f axis=%.0f κc=%+.3e lower=%d/%d\n", ridge, i, zv, distToChannelAxis(wx, wy),
                    curvAt(tin, mesh.dcel, mesh.af, v), lower, nb);
      }
    }
    ridge++;
  }
  return 0;
}
