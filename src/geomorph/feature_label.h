#pragma once

#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

enum class BathyFeature
{
  Unknown,
  Flat,
  Slope,
  Pit,
  Bank,
  Channel,
  Ridge,
  Wall
};

struct FeatureLabelView
{
  const TinField &tin;
  const Dcel &dcel;
  const AnisoField &af;
};

[[nodiscard]] const char *featureName(BathyFeature f);

// Thin facade for 089. It consolidates existing operators and chart evidence; it does not rederive
// BPI/TPI. bankPitEvidence is optional external evidence from detectBankLifts for this face.
[[nodiscard]] BathyFeature classifyFace(const FeatureLabelView &view, int face, Point q,
                                        BathyFeature bankPitEvidence = BathyFeature::Unknown);

} // namespace leadline
