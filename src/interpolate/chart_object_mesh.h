#pragma once

#include <vector>

#include "tin_field.h"

namespace leadline
{

struct CdtInput;
struct ConstraintSegment;
class Quantizer;
struct SparseChart;

// Assigns a chart-object ID to every vertex in `baseIn.nodes`:
// - same-depth contour constraint components share one ID per component,
// - wall constraint components share one ID per component,
// - each isolated sounding gets its own unique ID.
[[nodiscard]] std::vector<int> labelChartObjects(const CdtInput &baseIn);

struct DirectObjectEdgeStats
{
  int splitCount = 0;
  int rounds = 0;
  int remainingSplittable = 0;
  int remainingConstrained = 0;
};

struct DirectEdgeCheckInput
{
  const TinField *tin = nullptr;
  const std::vector<bool> *land = nullptr;
  const std::vector<int> *objId = nullptr;
  const std::vector<ConstraintSegment> *constraints = nullptr;
  int origN = 0;
};

// Counts water-triangle edges joining two different charted objects directly.
[[nodiscard]] DirectObjectEdgeStats countDirectObjectEdges(const DirectEdgeCheckInput &in);

// Splits water-triangle edges that directly join two different charted objects (M3, author
// 2026-12-26) by inserting a midpoint free vertex and retriangulating, repeating until none
// remain except hard constraint segments joining two objects.
[[nodiscard]] DirectObjectEdgeStats splitDirectObjectEdges(const SparseChart &chart, const Quantizer &q,
                                                           const std::vector<int> &objId, CdtInput &io);

// Per-vertex distance to the nearest different charted object on the base water TIN, smoothly
// graded by Dijkstra relaxation (rules M1/M2: no fixed metres, averaging only makes finer).
// Also records sounding-only spacing (never shrunk by narrow contour gaps) for gap classification
// and the tension length L_t(x).
struct ObjectSpacingField
{
  std::vector<double> nodeSpacingM;     // cross-object distance, indexed by base-TIN vertex [0, origN)
  std::vector<double> soundingSpacingM; // distance between neighbouring soundings, [0, origN)
  std::vector<double> wideSpacingM;     // median water edge of the soundings, graded: the size of wide gaps, [0, origN)
  std::vector<char> isSounding;         // 1 for isolated sounding vertices (not on any constraint)
  double fallbackM = 1.0;               // global median cross-object water edge length
  double soundingFallbackM = 1.0;       // global median sounding-to-sounding distance
};

[[nodiscard]] ObjectSpacingField buildObjectSpacingField(const TinField &baseTin, const std::vector<bool> &baseLand,
                                                         const std::vector<int> &objId, const Quantizer &q);

} // namespace leadline
