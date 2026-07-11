#pragma once

#include <array>
#include <vector>

#include "dcel.h"
#include "geomorph/contour_graph.h"

namespace leadline
{

// Which point on the adjacent isobath is a point's morphological neighbour — three published
// methods, compared visually (task 092 §2). nearest: closest point on the adjacent line
// (Christiansen-Sederberg 1978). normalRay: ray along the contour normal to the first hit on the
// adjacent line (miss → invalid, not fabricated). mutual: vertex-pairs that are each other's
// nearest, symmetric anchors (mutual nearest neighbour; Gale-Shapley stable-matching lineage).
enum class CorrMethod
{
  Nearest,
  NormalRay,
  Mutual
};

// One correspondence: source point → matched point on the adjacent isobath. from is an ORIGINAL
// chart vertex; to is a CONSTRUCTED match (projection / ray hit), advisory only — no vertex is
// inserted here (that is task 090). valid = false marks "no honest match" (ray missed, no mutual
// partner): mark, do not fabricate.
struct Corr
{
  std::array<double, 2> from;
  std::array<double, 2> to;
  double fromLevel;
  double toLevel;
  bool valid;
};

// Correspondences from every vertex of the `source` lines to the `target` lines by `method`.
// Pure advisory geometry (double); deterministic in line/vertex order.
[[nodiscard]] std::vector<Corr> correspondByLines(const std::vector<ContourLine> &source,
                                                  const std::vector<ContourLine> &target, CorrMethod method);

// Convenience over the graph: correspond the lines at `sourceLevel` to those at its neighbour
// `targetLevel` (must be adjacent rungs; empty if either level is absent from the ladder).
[[nodiscard]] std::vector<Corr> correspond(const ContourGraph &g, double sourceLevel, double targetLevel,
                                           CorrMethod method);

// hLocal v2 (117 part 3 / handoff §4): per-vertex kernel bandwidth base = the CROSS-STRUCTURE
// spacing, i.e. the distance from a contour vertex to its corresponding point on the ADJACENT
// isobath (Nearest method for total coverage; min over both neighbour rungs). Indexed by mesh node
// (dcel); non-contour nodes stay 0 -> the estimator falls back to the mean incident edge. Units:
// grid (same as AnisoField.hLocal), so the h/feature ratio is chart-scale-free by construction.
// Deterministic (ladder + line/vertex order).
[[nodiscard]] std::vector<double> hLocalFromCorrespondence(const SparseChart &chart, const Dcel &dcel);

// Nearest point on a set of contour lines to p (grid doubles); false if lines are empty. Exposed
// for profile samplers (091): the d_i of Hormann's shortest-distance interpolation are exactly
// these distances to the strip's bounding isobaths.
[[nodiscard]] bool nearestPointOnLines(const std::vector<ContourLine> &lines, const std::array<double, 2> &p,
                                       std::array<double, 2> &out);

} // namespace leadline
