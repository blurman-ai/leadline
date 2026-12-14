#include "validate/error_metrics.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "interpolate/sample.h"
#include "stage4_sampler.h"

namespace leadline
{

namespace
{

constexpr double kWallBand = 25.0; // world half-width of wall zone (excluded from fair comparison)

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

// Shared dense-truth walk (117): visit every stride-th truth node inside the hull with its
// containing face (deterministic hint-walk), so every regional eye samples IDENTICALLY —
// visit(face, gridPoint, wx, wy, truthDepth).
template <typename Visit>
void forEachTruthNode(const Dcel &dcel, const Quantizer &quant, const TruthField &truth, int stride, Visit visit)
{
  int hint = 0;
  const int step = stride > 0 ? stride : 1;
  for (int j = 0; j < truth.ny(); j += step)
  {
    for (int i = 0; i < truth.nx(); i += step)
    {
      const double wx = truth.worldX(i);
      const double wy = truth.worldY(j);
      const Point q = quant.toGrid(wx, wy);
      const int f = locateFace(dcel, q, hint);
      if (f < 0)
      {
        continue; // outside convex hull
      }
      hint = f;
      visit(f, q, wx, wy, truth.at(i, j));
    }
  }
}

// Sample both surfaces at all truth nodes inside hull, accumulate errors by region.
void accumulateAll(const ValidationInput &in, std::array<Acc, 4> &nAcc, std::array<Acc, 4> &gAcc)
{
  forEachTruthNode(in.dcel, in.quant, in.truth, in.sampleStride,
                   [&](int f, const Point &q, double wx, double wy, double zt)
                   {
                     const std::size_t r = static_cast<std::size_t>(regionOf(in.params, wx, wy));
                     add(nAcc[r], baryDepth(in.tin, f, q) - zt);
                     add(gAcc[r], anisoEstimateAt(in.tin, in.dcel, in.af, f, q) - zt);
                   });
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

RegionalSurfaceError regionalSurfaceError(const Stage4Mesh &mesh, const WallField &wf, const TruthField &truth,
                                          int sampleStride)
{
  std::array<Acc, 4> nAcc;
  std::array<Acc, 4> gAcc;
  forEachTruthNode(mesh.dcel, mesh.quant, truth, sampleStride,
                   [&](int f, const Point &q, double wx, double wy, double zt)
                   {
                     const std::size_t r = static_cast<std::size_t>(regionOf(SeabedParams{}, wx, wy));
                     add(nAcc[r], baryDepth(mesh.tin, f, q) - zt);
                     add(gAcc[r], geomorphDepthAt(mesh, wf, f, q) - zt);
                   });
  RegionalSurfaceError out;
  for (std::size_t r = 0; r < 4; ++r)
  {
    out.naive[r] = finalize(nAcc[r]);
    out.geomorph[r] = finalize(gAcc[r]);
  }
  return out;
}

SoundingSplit splitSoundingsFold(std::vector<Sounding> all, int k)
{
  std::sort(all.begin(), all.end(), [](const Sounding &a, const Sounding &b)
            { return a.pos.x != b.pos.x ? a.pos.x < b.pos.x : a.pos.y < b.pos.y; });
  SoundingSplit s;
  int obs = 0; // fold-index over cartographic only; support-fixtures always input, never held out (095)
  for (const Sounding &snd : all)
  {
    if (snd.role == SoundingRole::NeatlineSupport)
    {
      s.input.push_back(snd);
      continue;
    }
    (obs++ % k == 0 ? s.heldOut : s.input).push_back(snd);
  }
  return s;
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
