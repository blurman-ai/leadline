#pragma once

#include <vector>

#include "dcel.h"
#include "geomorph/feature_label.h"
#include "tin_field.h"

namespace leadline
{

// Threshold for "linearity" of channel/ridge. Channel/ridge are ELONGATED connected troughs/ridges
// (Wood 1996), not single concave/convex faces: per-face corridor class is noisy on real TIN plan-curvature
// and generates spurious Channel/Ridge scatter (measurement #103: 75% of components ≤3 faces, median = 2).
// Thresholds are relative, tuned to author's gate.
struct CoherenceParams
{
  int minFaces = 6;           // connected component smaller → noise, not feature
  double minElongation = 2.0; // less elongated (bbox long/short) → blob (pit/bank/slope), not linear feature
};

// Demote to Slope faces labeled Channel/Ridge whose connected (DCEL same-label, stop at walls/boundary)
// component is small OR not elongated. Pit/Bank/Slope/Flat untouched (Pit/Bank are point features,
// shown by Morse markers, not faces). Input not mutated; returns filtered labels. Deterministic.
[[nodiscard]] std::vector<BathyFeature> coherentFeatureLabels(const TinField &tin, const Dcel &dcel,
                                                              const std::vector<BathyFeature> &labels,
                                                              const CoherenceParams &params = {});

} // namespace leadline
