#pragma once

#include <array>
#include <map>
#include <vector>

#include "chart.h"
#include "geomorph/segment_index.h"
#include "quantizer.h"

namespace leadline
{

// One segment in world metres. Chart grid coordinates are anisotropic on real ENC input (#133), so
// cross-strip geometry must be measured after the per-axis Quantizer transform, never in grid units.
struct WorldSeg
{
  double ax = 0.0;
  double ay = 0.0;
  double bx = 0.0;
  double by = 0.0;
};

[[nodiscard]] WorldSeg segmentToWorld(const Segment &s, const Quantizer &quant);
[[nodiscard]] std::vector<WorldSeg> segmentsToWorld(const std::vector<Segment> &segs, const Quantizer &quant);
[[nodiscard]] std::vector<WorldSeg> worldLevelSegments(const SparseChart &chart, double level, const Quantizer &quant);
[[nodiscard]] std::map<double, std::vector<WorldSeg>> worldLadderSegments(const SparseChart &chart,
                                                                          const Quantizer &quant);
[[nodiscard]] SegmentIndex indexWorldSegments(const std::vector<WorldSeg> &segs);

// Local shallow->deep strip frame at a world-metre point. `crossM` is signed distance along the
// q1->q2 axis, `alongM` is the perpendicular strip-following coordinate, and `projectionT` is
// crossM / widthM. The frame is geometric evidence only; it is not a stored lifecycle state.
struct StripFrame
{
  bool have = false;
  double d1 = 0.0;
  double d2 = 0.0;
  double widthM = 0.0;
  double crossM = 0.0;
  double alongM = 0.0;
  double projectionT = 0.0;
  std::array<double, 2> q1{};
  std::array<double, 2> q2{};
  std::array<double, 2> axis{};

  // The #145 bracket rule: projection inside q1->q2, optional width cap, and the 1.5-width slack
  // that keeps genuinely interior points near the oblique ends of a strip. reachM < 0 disables the cap.
  [[nodiscard]] bool inside(double reachM) const;
};

[[nodiscard]] StripFrame stripFrameAt(const SegmentIndex &l1, const SegmentIndex &l2, const std::array<double, 2> &p);

} // namespace leadline
