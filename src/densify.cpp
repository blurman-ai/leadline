#include "densify.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace leadline
{

namespace
{

// Уникальные источник-уровни чарта, отсортированы по возрастанию.
std::vector<double> sourceLevels(const SparseChart &chart)
{
  std::vector<double> src;
  src.reserve(chart.contours.size());
  for (const Contour &c : chart.contours)
  {
    src.push_back(c.level);
  }
  std::sort(src.begin(), src.end());
  src.erase(std::unique(src.begin(), src.end()), src.end());
  return src;
}

// Порядковый номер уровня в глобальной решётке шага interval от base. Решётка одна на весь
// чарт -> кратность stride'у даёт согласованное прореживание между гранями (детерминизм).
int latticeIndex(double level, double base, double interval)
{
  return static_cast<int>(std::lround((level - base) / interval));
}

} // namespace

std::vector<double> densifiedLevels(const SparseChart &chart, const DensifyParams &p)
{
  const std::vector<double> src = sourceLevels(chart);
  std::vector<double> out;
  for (std::size_t i = 0; i + 1 < src.size(); ++i)
  {
    for (int k = 1; src[i] + k * p.interval < src[i + 1] - 1e-9; ++k)
    {
      const double level = src[i] + k * p.interval;
      if (level <= p.maxDepth)
      {
        out.push_back(level);
      }
    }
  }
  return out;
}

int faceStride(const TinField &tin, int face, double scale, const DensifyParams &p)
{
  const double edgeM = faceMeanEdge(tin, face) / scale; // grid-единицы -> мировые метры
  if (edgeM <= p.denseEdgeM)
  {
    return 1;
  }
  if (edgeM >= p.sparseEdgeM)
  {
    return p.maxStride;
  }
  const double frac = (edgeM - p.denseEdgeM) / (p.sparseEdgeM - p.denseEdgeM);
  const int stride = 1 + static_cast<int>(std::lround(frac * (p.maxStride - 1)));
  return std::clamp(stride, 1, p.maxStride);
}

std::vector<IsoLevel> densifyAdaptive(const TinField &tin, double scale, const DensifyParams &p,
                                      const std::vector<double> &levels)
{
  std::vector<IsoLevel> out;
  out.reserve(levels.size());
  const double base = levels.empty() ? 0.0 : levels.front();
  const int nFaces = static_cast<int>(tin.ct.mesh.triangles.size());
  for (const double level : levels)
  {
    const int idx = latticeIndex(level, base, p.interval);
    IsoLevel full = contourLevel(tin, level);
    IsoLevel kept;
    kept.level = level;
    for (const IsoSeg &s : full.segs)
    {
      if (s.face >= 0 && s.face < nFaces && idx % faceStride(tin, s.face, scale, p) == 0)
      {
        kept.segs.push_back(s);
      }
    }
    out.push_back(std::move(kept));
  }
  return out;
}

} // namespace leadline
