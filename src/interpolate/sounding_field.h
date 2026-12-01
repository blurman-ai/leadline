#pragma once

#include <optional>
#include <vector>

#include "chart.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/strip_common.h"
#include "point.h"
#include "quantizer.h"

namespace leadline
{

// Sounding-residual correction field (enc_breakthrough Idea A). The #150 guard/skip regimes treat
// charted soundings that contradict the Hormann strip prior as VETOES — which is why spanning
// densification stays off wherever soundings exist (the measured -1..-3% real-ENC ceiling). This
// field flips the polarity: the residual r_g = z_g - hormannPrior(x_g) at every ladder-span
// sounding is DATA, spread smoothly by a Wendland C2 kernel (phi(t) = (1-t)^4 (4t+1), compact
// support R) as a partition-of-unity correction, so prior(x) + field(x) passes THROUGH the charted
// soundings while keeping the profile's C1 bend shape between them. Smooth by construction (no IDW
// cusps — the #150 --strip-residual failure mode), deterministic (map-keyed bucket grid, fixed ring
// order).
//
// The residual is computed once per sounding against the prior evaluated in the sounding's OWN
// strip (hormannAtDepth with zRef = the charted depth); soundings off the ladder span are excluded
// entirely (mark, don't fabricate — same policy as the profile).

struct SoundingFieldParams
{
  double supportM = 0.0; // kernel support radius (world m); 0 -> max(10, 3 x median usable spacing)
};

class SoundingField
{
public:
  // Residuals are built against the contour-only prior of `ll`; soundings off the ladder span and
  // non-cartographic soundings never enter the kernel support.
  SoundingField(const SparseChart &chart, const LevelLines &ll, const Quantizer &quant,
                const SoundingFieldParams &params = {});

  [[nodiscard]] bool empty() const { return !grid_.has_value() || grid_->empty(); }
  [[nodiscard]] double supportM() const { return supportM_; }

  // Wendland partition-of-unity correction at grid point p (metres); 0 where no sounding support.
  [[nodiscard]] double at(const Point &p) const;

private:
  Quantizer quant_;
  std::optional<strip_detail::SoundingGrid> grid_; // set only with usable soundings
  std::vector<double> residual_;                   // per grid entry index (usable soundings, insertion order)
  double supportM_ = 0.0;
};

// Wendland C2 compactly-supported kernel, phi(t) = (1 - t)^4 (4 t + 1) on [0, 1), else 0.
[[nodiscard]] double wendlandC2(double t);

} // namespace leadline
