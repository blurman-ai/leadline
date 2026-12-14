#pragma once

#include <vector>

#include "chart.h"
#include "geomorph/feature_label.h"
#include "stage4_mesh.h"

namespace leadline
{

// Feature support from data (089/#103/#5): separates confident label from "uncertain". Classifier #089
// decides face shape; this layer decides WHETHER a feature is supported by source data (contour bracket or
// sounding density) — so render/export honestly show uncertain. Previously duplicated in inspect_at /
// geometry_inspection_export; single source of truth here.

// Label each face of base CDT (parallel to mesh.tin.ct.mesh.triangles). Face centroid -> classifyFace.
[[nodiscard]] std::vector<BathyFeature> classifyAll(const Stage4Mesh &mesh);

// Unique levels of source chart contours (ascending). Vertical bracket reference.
[[nodiscard]] std::vector<double> chartLevelsUnique(const SparseChart &chart);

// Support parameters (passive carrier). levels — by value (no dangling reference to foreign vector).
struct Support
{
  std::vector<double> levels;
  double maxGap = 0.0;
  double soundingRadius = 0.0;
};

// Support threshold from chart: maxGap = kGapFactor x median contour interval; at <2 levels —
// support radius from median sounding density (S-44 / Tobler 1987). Deterministic.
[[nodiscard]] Support makeSupport(const Stage4Mesh &mesh, const std::vector<double> &levels);

// Channel/Ridge face is "supported" by SLOPE-INDEPENDENT criteria: not a sliver AND EITHER depth is bracketed
// by source contours (interval <= maxGap), OR — without contours — rests on soundings. Otherwise uncertain.
[[nodiscard]] bool featureSupported(const Stage4Mesh &mesh, int face, const Support &sup);

} // namespace leadline
