#pragma once

#include <array>
#include <vector>

#include "chart.h"
#include "geomorph/contour_morph.h"
#include "geomorph/segment_index.h"
#include "quantizer.h"
#include "tin_field.h"

namespace leadline
{

// World-metre nearest-point frame of one strip. `u` is the Hormann linear normalized coordinate
// d(shallow)/(d(shallow)+d(deep)): 0 on the shallow rung, 1 on the deep rung (Hormann 2003, eq. 2).
struct StripFrame
{
  SegmentIndex shallow;
  SegmentIndex deep;
};

struct StripGeometry
{
  bool ok = false;
  bool inside = false;
  double u = 0.0;
  double spanM = 0.0;
  double widthM = 0.0;
  std::array<double, 2> deepDir{};
};

[[nodiscard]] StripFrame buildStripFrame(const SparseChart &chart, double l1, double l2);
[[nodiscard]] StripGeometry stripGeometryAt(const StripFrame &frame, const std::array<double, 2> &p);

struct SoundingConstraintParams
{
  double zStar = 0.0;
  double depthEpsilonM = 1.0; // |zs-z*| within the band carries no side evidence
  double smoothLambda = 200.0;
  int sweeps = 500;
  double assignWidthFactor = 0.75;
};

struct SoundingConstraintStats
{
  int soundings = 0;
  int insideStrip = 0;
  int ignoredBand = 0;
  int assigned = 0;
  int skippedFar = 0;
  int conflictVertices = 0;
  int droppedConstraints = 0;
  int constrainedVertices = 0;
  int residualViolations = 0;
  double maxResidualU = 0.0;
};

struct SoundingConstraintResult
{
  std::vector<MorphLine> lines;
  SoundingConstraintStats stats;
};

// Constraint-driven deformation of constructed lines. The scalar cross-strip coordinate is relaxed by
// projected Gauss-Seidel under a snake-like smoothness/data energy (Kass-Witkin-Terzopoulos 1988;
// spline-snake displacement under chart safety constraints: Guilbert-Lin 2007 / Guilbert-Saux 2008),
// then the polyline is moved only along the local shallow→deep direction. Input xy shape is unchanged
// where no sounding evidence reaches.
[[nodiscard]] SoundingConstraintResult deformBySoundings(const std::vector<MorphLine> &lines, const SparseChart &chart,
                                                         const StripFrame &frame,
                                                         const SoundingConstraintParams &params);

// Constant-fraction normalized-distance isoline through `tin` (the documented coverage fallback),
// filtered to the strip and returned as world-metre polylines. The input TIN topology is unchanged;
// only a copied scalar field is contoured.
[[nodiscard]] std::vector<MorphLine> normalizedDistanceLines(const TinField &tin, const StripFrame &frame,
                                                             const Quantizer &quant, double fraction);

// Keep the runs of `fallback` farther than radiusM from any backbone segment. This prevents duplicate
// overlapping geometry while retaining branches/reaches the morph backbone does not construct.
[[nodiscard]] std::vector<MorphLine> fallbackAwayFromBackbone(const std::vector<MorphLine> &fallback,
                                                              const std::vector<MorphLine> &backbone, double radiusM);

} // namespace leadline
