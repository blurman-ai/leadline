#include "validate/error_metrics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "interpolate/sample.h"

namespace leadline
{

namespace
{

constexpr double kWallBand = 25.0; // мировой полу-ширина зоны стены (исключается из честного сравнения)

struct Acc
{
  double sumSq = 0.0;
  double sumAbs = 0.0;
  double maxAbs = 0.0;
  int n = 0;
};

void add(Acc &a, double err)
{
  const double e = std::fabs(err);
  a.sumSq += err * err;
  a.sumAbs += e;
  a.maxAbs = std::max(a.maxAbs, e);
  ++a.n;
}

ErrorStats finalize(const Acc &a)
{
  if (a.n == 0)
  {
    return ErrorStats{};
  }
  return ErrorStats{std::sqrt(a.sumSq / a.n), a.sumAbs / a.n, a.maxAbs, a.n};
}

double reduction(const ErrorStats &nv, const ErrorStats &gm)
{
  return (nv.rmse > 0.0) ? (nv.rmse - gm.rmse) / nv.rmse * 100.0 : 0.0;
}

} // namespace

Region regionOf(const SeabedParams &p, double wx, double wy)
{
  if (wy >= p.wallY0 && wy <= p.wallY1 && std::fabs(wx - p.wallX) < kWallBand)
  {
    return Region::Wall;
  }
  const double cx = p.channelX0 + p.channelAmp * std::sin(p.channelWave * wy);
  if (std::fabs(wx - cx) < 2.0 * p.channelSigma)
  {
    return Region::Channel;
  }
  if (std::hypot(wx - p.bankX, wy - p.bankY) < 2.0 * p.bankSigma)
  {
    return Region::Bank;
  }
  return Region::Slope;
}

// Сэмплировать обе поверхности во всех узлах правды внутри оболочки, накопить ошибки по регионам.
void accumulateAll(const ValidationInput &in, std::array<Acc, 4> &nAcc, std::array<Acc, 4> &gAcc)
{
  int hint = 0;
  const int step = in.sampleStride > 0 ? in.sampleStride : 1;
  for (int j = 0; j < in.truth.ny(); j += step)
  {
    for (int i = 0; i < in.truth.nx(); i += step)
    {
      const double wx = in.truth.worldX(i);
      const double wy = in.truth.worldY(j);
      const Point q = in.quant.toGrid(wx, wy);
      const int f = locateFace(in.dcel, q, hint);
      if (f < 0)
      {
        continue; // вне выпуклой оболочки
      }
      hint = f;
      const std::size_t r = static_cast<std::size_t>(regionOf(in.params, wx, wy));
      const double zt = in.truth.at(i, j);
      add(nAcc[r], baryDepth(in.tin, f, q) - zt);
      add(gAcc[r], anisoEstimateAt(in.tin, in.dcel, in.af, f, q) - zt);
    }
  }
}

std::vector<RegionReport> regionReports(const ValidationInput &in)
{
  std::array<Acc, 4> nAcc;
  std::array<Acc, 4> gAcc;
  accumulateAll(in, nAcc, gAcc);
  std::vector<RegionReport> out;
  for (std::size_t r = 0; r < 4; ++r)
  {
    const ErrorStats nv = finalize(nAcc[r]);
    const ErrorStats gm = finalize(gAcc[r]);
    out.push_back(RegionReport{static_cast<Region>(r), nv, gm, reduction(nv, gm)});
  }
  return out;
}

HeldOutReport heldOutReport(const std::vector<HeldOutSample> &samples)
{
  Acc nAcc;
  Acc gAcc;
  for (const HeldOutSample &s : samples)
  {
    add(nAcc, s.naive - s.truth);
    add(gAcc, s.geomorph - s.truth);
  }
  const ErrorStats nv = finalize(nAcc);
  const ErrorStats gm = finalize(gAcc);
  return HeldOutReport{nv, gm, reduction(nv, gm)};
}

} // namespace leadline
