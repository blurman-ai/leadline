#include "interpolate/sounding_field.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace leadline
{

namespace
{

using strip_detail::findLevelIndex;

// Usable soundings with their prior residuals, in chart order. A sounding is usable when it is
// cartographic AND its charted depth sits inside the ladder span (its own Hormann strip exists).
// Returns the median usable nearest-neighbour spacing (world m; 0 when < 2 usable).
double buildUsableResiduals(const SparseChart &chart, const LevelLines &ll, const Quantizer &quant,
                            std::vector<Sounding> &outSoundings, std::vector<double> &outResidual)
{
  outSoundings.reserve(chart.soundings.size());
  outResidual.reserve(chart.soundings.size());
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const std::array<double, 2> p{static_cast<double>(s.pos.x), static_cast<double>(s.pos.y)};
    const HormannSample hs = hormannAtDepth(ll, p, s.depth);
    if (!hs.ok)
    {
      continue;
    }
    const bool hasOuter = findLevelIndex(ll.levels, hs.l1) > 0 &&
                          findLevelIndex(ll.levels, hs.l2) + 1 < static_cast<int>(ll.levels.size());
    outSoundings.push_back(Sounding{s.pos, s.depth, SoundingRole::Cartographic});
    outResidual.push_back(s.depth - hormannPrior(hs, hasOuter, false));
  }
  return strip_detail::medianSoundingSpacingM(outSoundings, quant);
}

} // namespace

double wendlandC2(double t)
{
  if (t < 0.0 || t >= 1.0)
  {
    return 0.0;
  }
  const double u = 1.0 - t;
  return u * u * u * u * (4.0 * t + 1.0);
}

SoundingField::SoundingField(const SparseChart &chart, const LevelLines &ll, const Quantizer &quant,
                             const SoundingFieldParams &params)
    : quant_(quant)
{
  std::vector<Sounding> usable;
  std::vector<double> residual;
  const double sndSpacingM = buildUsableResiduals(chart, ll, quant, usable, residual);
  if (usable.empty())
  {
    supportM_ = std::max(params.supportM, 0.0);
    return;
  }
  supportM_ = params.supportM > 0.0 ? params.supportM : std::max(10.0, 3.0 * sndSpacingM);
  residual_ = std::move(residual);
  grid_.emplace(usable, quant_, std::max(supportM_, 1.0));
}

double SoundingField::at(const Point &p) const
{
  if (!grid_.has_value())
  {
    return 0.0;
  }
  std::vector<strip_detail::SoundingEntry> near;
  grid_->collectWithin(p, supportM_, near);
  double acc = 0.0;
  double wsum = 0.0;
  for (const strip_detail::SoundingEntry &e : near)
  {
    const double w = wendlandC2(strip_detail::worldLen(quant_, p.x - e.pos.x, p.y - e.pos.y) / supportM_);
    if (w <= 0.0)
    {
      continue;
    }
    acc += w * residual_[static_cast<std::size_t>(e.index)];
    wsum += w;
  }
  return wsum > 0.0 ? acc / wsum : 0.0;
}

} // namespace leadline
