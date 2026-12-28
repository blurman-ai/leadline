#pragma once

#include <array>
#include <vector>

#include "contour_types.h"
#include "geomorph/segment_index.h"
#include "quantizer.h"

namespace leadline
{

// Plan-view distance between two sets of lines, in world metres. Used by the compute service (hold-out
// report) and by the strip bench, which keeps the scenes and the reconstruction (#145, #306).

struct StripDevStats
{
  int n = 0;
  double mean = 0.0;
  double p95 = 0.0;
  double max = 0.0;
  double worstX = 0.0; // world metres at the maximum
  double worstY = 0.0;
};

// Low-level, unit-testable plan-view metric: walk `from` segments at ~stepM arc-length spacing and
// measure each sample's nearest distance to `to` (both in world metres via `quant`). Deterministic
// in segment order; duplicate samples at shared endpoints are harmless (zero distance for identical
// geometry). This is the primitive the bench uses for both directions.
[[nodiscard]] StripDevStats deviationStats(const std::vector<Segment> &from, const std::vector<Segment> &to,
                                           const Quantizer &quant, double stepM);

// Non-owning input of a one-direction bracketed line measurement. `reachM < 0` disables the width
// filter but keeps the projection/sum bracket test, matching the bench's no-width fallback.
struct BracketDeviationInput
{
  const std::vector<Segment> *from = nullptr;
  const std::vector<Segment> *to = nullptr;
  const std::vector<Segment> *shallow = nullptr;
  const std::vector<Segment> *deep = nullptr;
  const Quantizer *quant = nullptr;
  double stepM = 10.0;
  double reachM = -1.0;
};

struct BracketDeviation
{
  StripDevStats bracketed;
  StripDevStats unbounded;
};

// One direction of the #145 population split for an arbitrary segment set. The reach is caller-supplied
// so competing constructions are filtered by exactly the same bracket as the naive control.
[[nodiscard]] BracketDeviation directionalBracketedDeviation(const BracketDeviationInput &input);

// Building blocks shared with the strip bench.
namespace line_detail
{

struct WorldSeg
{
  double ax = 0.0;
  double ay = 0.0;
  double bx = 0.0;
  double by = 0.0;
};

struct DistAccum
{
  std::vector<double> d;
  std::vector<double> x;
  std::vector<double> y;

  void add(double dist, const std::array<double, 2> &p)
  {
    d.push_back(dist);
    x.push_back(p[0]);
    y.push_back(p[1]);
  }

  [[nodiscard]] StripDevStats finish() const;
};

// Nearest points on the two bracketing rungs. `have` only says both lines exist; `inside` also
// requires the query to lie between them: the strip width is bounded by the reach, and the query's
// projection onto q1->q2 falls on the segment (not past either rung). The 1.5 width slack keeps a
// point slightly off the q1->q2 normal but genuinely between the isobaths.
struct BracketGeom
{
  bool have = false;
  double d1 = 0.0;
  double d2 = 0.0;
  std::array<double, 2> q1{};
  std::array<double, 2> q2{};
};

[[nodiscard]] WorldSeg toWorld(const Segment &s, const Quantizer &quant);

[[nodiscard]] std::vector<WorldSeg> toWorld(const std::vector<Segment> &segs, const Quantizer &quant);

// R-tree over a world-metre segment list (#150): the bench walks 10-60k samples per side, and a
// linear segment scan per sample was seconds on 50k-vertex cells.
[[nodiscard]] SegmentIndex indexSegs(const std::vector<WorldSeg> &segs);

[[nodiscard]] double nearestDistance(const SegmentIndex &idx, const std::array<double, 2> &p);

[[nodiscard]] bool nearestPointOnSegs(const SegmentIndex &idx, const std::array<double, 2> &p,
                                      std::array<double, 2> &out);

// Walk every segment at ~stepM arc length, including both endpoints (shared endpoints duplicate
// between adjacent segments, which is harmless for nearest-distance statistics).
[[nodiscard]] std::vector<std::array<double, 2>> sampleWorld(const std::vector<Segment> &segs, const Quantizer &quant,
                                                             double stepM);

[[nodiscard]] BracketGeom bracketAt(const SegmentIndex &l1, const SegmentIndex &l2, const std::array<double, 2> &p);

[[nodiscard]] double bracketWidth(const BracketGeom &b);

[[nodiscard]] bool insideBracket(const BracketGeom &b, const std::array<double, 2> &p, double reachM);

} // namespace line_detail

} // namespace leadline
