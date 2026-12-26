#include <algorithm>
#include <cmath>
#include <cstddef>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

#include "cdt.h"
#include "depare_contour.h"
#include "geomorph/confidence.h"
#include "interpolate/height_evidence.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "tin_build.h"
#include "tin_face.h"

namespace leadline
{

namespace
{

using Vec2 = std::array<double, 2>;

Vec2 worldPoint(const Quantizer &q, double gx, double gy)
{
  return Vec2{q.originX() + gx / q.scaleX(), q.originY() + gy / q.scaleY()};
}

Vec2 worldPoint(const Quantizer &q, const Point &p)
{
  return worldPoint(q, static_cast<double>(p.x), static_cast<double>(p.y));
}

double distanceTo(const SegmentIndex &index, const Vec2 &p)
{
  Vec2 nearest{};
  if (!index.nearest(p, nearest))
  {
    return -1.0;
  }
  return std::hypot(nearest[0] - p[0], nearest[1] - p[1]);
}

double directionAmbiguity(const Vec2 &q, const Vec2 &near1, const Vec2 &near2)
{
  const Vec2 v1{near1[0] - q[0], near1[1] - q[1]};
  const Vec2 v2{near2[0] - q[0], near2[1] - q[1]};
  const double len1 = std::hypot(v1[0], v1[1]);
  const double len2 = std::hypot(v2[0], v2[1]);
  if (len1 == 0.0 || len2 == 0.0)
  {
    return 0.0; // on a constraint direction cannot reduce confidence below the exact-data value
  }
  const double cosine = (v1[0] * v2[0] + v1[1] * v2[1]) / (len1 * len2);
  return std::clamp((cosine + 1.0) / 2.0, 0.0, 1.0);
}

std::vector<std::pair<Vec2, Vec2>> worldSegmentPairs(const std::vector<std::pair<Point, Point>> &segments,
                                                     const Quantizer &q)
{
  std::vector<std::pair<Vec2, Vec2>> out;
  out.reserve(segments.size());
  for (const auto &[a, b] : segments)
  {
    out.push_back({worldPoint(q, a), worldPoint(q, b)});
  }
  return out;
}

using PointKey = std::pair<std::int64_t, std::int64_t>;
using EdgeKey = std::pair<PointKey, PointKey>;

PointKey pointKey(const Point &p) { return {p.x, p.y}; }

EdgeKey edgeKey(const Point &a, const Point &b)
{
  const PointKey pa = pointKey(a);
  const PointKey pb = pointKey(b);
  return pa < pb ? EdgeKey{pa, pb} : EdgeKey{pb, pa};
}

struct RestoredGeometry
{
  std::set<EdgeKey> edges;
  std::set<PointKey> nodes;
};

void noteSourcePoint(std::set<PointKey> &points, const Point &p) { points.insert(pointKey(p)); }

std::set<PointKey> sourcePoints(const SparseChart &chart)
{
  std::set<PointKey> out;
  for (const Sounding &s : chart.soundings)
    noteSourcePoint(out, s.pos);
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      if (!s.restored)
      {
        noteSourcePoint(out, s.a);
        noteSourcePoint(out, s.b);
      }
  for (const Wall &w : chart.walls)
    for (const Point &p : w.line)
      noteSourcePoint(out, p);
  return out;
}

RestoredGeometry restoredGeometry(const SparseChart &chart)
{
  RestoredGeometry out;
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      if (s.restored)
        out.edges.insert(edgeKey(s.a, s.b));
  for (const EdgeKey &e : out.edges)
  {
    out.nodes.insert(e.first);
    out.nodes.insert(e.second);
  }
  for (const PointKey &p : sourcePoints(chart))
    out.nodes.erase(p);
  return out;
}

std::map<double, std::vector<std::pair<Point, Point>>> contourSegmentsByLevel(const SparseChart &chart)
{
  std::map<double, std::vector<std::pair<Point, Point>>> byLevel;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      byLevel[c.level].push_back({s.a, s.b});
    }
  }
  return byLevel;
}

std::vector<std::pair<Vec2, Vec2>> dataGeometry(const CdtInput &input, int originalNodeCount, const Quantizer &q,
                                                const RestoredGeometry &restored)
{
  std::vector<std::pair<Vec2, Vec2>> out;
  for (const ConstraintSegment &c : input.constraints)
  {
    const Point &a = input.nodes[static_cast<std::size_t>(c.u)];
    const Point &b = input.nodes[static_cast<std::size_t>(c.v)];
    if (restored.edges.count(edgeKey(a, b)) == 0)
    {
      out.push_back({worldPoint(q, a), worldPoint(q, b)});
    }
  }
  const int n = std::min(originalNodeCount, static_cast<int>(input.nodes.size()));
  for (int i = 0; i < n; ++i)
  {
    const Point &pnt = input.nodes[static_cast<std::size_t>(i)];
    const Vec2 p = worldPoint(q, pnt);
    if (restored.nodes.count(pointKey(pnt)) == 0)
    {
      out.push_back({p, p}); // point data (soundings/contour vertices) as degenerate segments
    }
  }
  return out;
}

double densityFallbackWidthM(const CdtInput &input, int originalNodeCount, const Quantizer &q)
{
  const int n = std::min(originalNodeCount, static_cast<int>(input.nodes.size()));
  if (n < 2)
  {
    return 1.0;
  }
  Vec2 mn{1e300, 1e300};
  Vec2 mx{-1e300, -1e300};
  for (int i = 0; i < n; ++i)
  {
    const Vec2 p = worldPoint(q, input.nodes[static_cast<std::size_t>(i)]);
    mn[0] = std::min(mn[0], p[0]);
    mn[1] = std::min(mn[1], p[1]);
    mx[0] = std::max(mx[0], p[0]);
    mx[1] = std::max(mx[1], p[1]);
  }
  const double diagonal = std::hypot(mx[0] - mn[0], mx[1] - mn[1]);
  return std::max(1e-9, diagonal / std::sqrt(static_cast<double>(n)));
}

double median(std::vector<double> values, double fallback)
{
  if (values.empty())
  {
    return fallback;
  }
  std::sort(values.begin(), values.end());
  return values[values.size() / 2];
}

double medianStripWidthM(const std::map<double, std::vector<std::pair<Point, Point>>> &byLevel,
                         const std::vector<double> &levels, const std::vector<SegmentIndex> &levelIndex,
                         const Quantizer &quant)
{
  std::vector<double> widths;
  for (std::size_t i = 0; i + 1 < levels.size(); ++i)
  {
    for (const auto &[a, b] : byLevel.at(levels[i]))
    {
      const Vec2 wa = worldPoint(quant, a);
      const Vec2 wb = worldPoint(quant, b);
      const double d = distanceTo(levelIndex[i + 1], Vec2{(wa[0] + wb[0]) / 2.0, (wa[1] + wb[1]) / 2.0});
      if (d > 0.0)
      {
        widths.push_back(d);
      }
    }
  }
  return median(widths, -1.0);
}

} // namespace

namespace
{

// Depth interval between the two charted rungs bracketing z; false outside the chart ladder.
bool levelIntervalContaining(const std::vector<double> &levels, double z, double &interval)
{
  if (levels.size() < 2 || z < levels.front() || z > levels.back())
  {
    return false;
  }
  std::size_t upper = 1;
  while (upper < levels.size() && z > levels[upper])
  {
    ++upper;
  }
  if (upper >= levels.size())
  {
    upper = levels.size() - 1;
  }
  interval = levels[upper] - levels[upper - 1];
  return interval > 0.0;
}

} // namespace

DistanceConfidence::DistanceConfidence(const SparseChart &chart, const CdtInput &input, int originalNodeCount)
    : quant_(chart.scaleX, chart.scaleY, chart.originX, chart.originY), originalNodeCount_(originalNodeCount)
{
  const SparseChart model = withRestoredIsobaths(chart);
  const std::vector<std::pair<Vec2, Vec2>> dataSegments =
      dataGeometry(input, originalNodeCount_, quant_, restoredGeometry(model));
  dataIndex_.build(dataSegments);

  const std::map<double, std::vector<std::pair<Point, Point>>> byLevel = contourSegmentsByLevel(model);
  levels_ = strip_detail::ladderLevels(model);
  levelIndex_.resize(levels_.size());
  for (std::size_t i = 0; i < levels_.size(); ++i)
  {
    const auto it = byLevel.find(levels_[i]);
    if (it != byLevel.end())
    {
      levelIndex_[i].build(worldSegmentPairs(it->second, quant_));
    }
  }

  const double stripMedian = medianStripWidthM(byLevel, levels_, levelIndex_, quant_);
  referenceWidthM_ = stripMedian > 0.0 ? stripMedian : densityFallbackWidthM(input, originalNodeCount_, quant_);

  hasFreeNodes_ = static_cast<int>(input.nodes.size()) > originalNodeCount_;
  if (hasFreeNodes_)
  {
    const CdtInput base = cdtInputFromChart(model);
    ConstrainedTriangulation ct = delaunayConstrained(base.nodes, base.constraints);
    originalTin_ = buildTinField(std::move(ct), base.depth);
    originalDcel_ = buildDcel(originalTin_.ct);
  }
}

bool DistanceConfidence::stripWidthAt(Vec2 qWorld, double depth, double &widthM, double &dirAmbiguity) const
{
  dirAmbiguity = 1.0;
  if (levels_.size() < 2 || depth < levels_.front() || depth > levels_.back())
  {
    return false;
  }
  std::size_t upper = 1;
  while (upper < levels_.size() && depth > levels_[upper])
  {
    ++upper;
  }
  if (upper >= levels_.size())
  {
    upper = levels_.size() - 1;
  }
  const std::size_t lower = upper - 1;
  Vec2 near1{};
  Vec2 near2{};
  if (!levelIndex_[lower].nearest(qWorld, near1) || !levelIndex_[upper].nearest(qWorld, near2))
  {
    return false;
  }
  const double d1 = std::hypot(near1[0] - qWorld[0], near1[1] - qWorld[1]);
  const double d2 = std::hypot(near2[0] - qWorld[0], near2[1] - qWorld[1]);
  widthM = std::max(1e-9, d1 + d2);
  dirAmbiguity = directionAmbiguity(qWorld, near1, near2);
  return true;
}

double DistanceConfidence::morphologyAmbiguity(const TinField &tin, int face, double depth,
                                               double directionAmbiguity) const
{
  if (levels_.size() < 2 || depth < levels_.front() || depth > levels_.back())
  {
    return 1.0;
  }
  const std::array<double, 3> z = faceDepths(tin, face);
  const double zmin = std::min({z[0], z[1], z[2]});
  const double zmax = std::max({z[0], z[1], z[2]});
  for (std::size_t i = 0; i + 1 < levels_.size(); ++i)
  {
    if (zmin >= levels_[i] && zmax <= levels_[i + 1])
    {
      return directionAmbiguity; // one strip bracket; directional rung geometry carries morphology ambiguity
    }
  }
  for (std::size_t i = 0; i + 2 < levels_.size(); ++i)
  {
    if (zmin >= levels_[i] && zmax <= levels_[i + 2])
    {
      return std::max(0.5, directionAmbiguity); // one bracket boundary crosses the face: mixed assignment
    }
  }
  return 1.0;
}

double DistanceConfidence::atGrid(const TinField &tin, int face, std::array<double, 2> qGrid, double depth) const
{
  const Vec2 qWorld = worldPoint(quant_, qGrid[0], qGrid[1]);
  const double d = distanceTo(dataIndex_, qWorld);
  if (d < 0.0)
  {
    throw std::invalid_argument("confidence field has no original chart data");
  }
  if (d == 0.0)
  {
    return 1.0;
  }
  double width = referenceWidthM_;
  double direction = 1.0;
  if (!stripWidthAt(qWorld, depth, width, direction))
  {
    width = referenceWidthM_;
  }
  const double scale = std::max(1e-9, width * referenceWidthM_ / (width + referenceWidthM_));
  const double ambiguity = morphologyAmbiguity(tin, face, depth, direction);
  const double r = d / scale;
  return std::exp(-(1.0 + ambiguity) * r * r) * departureWeight(tin, qGrid, depth);
}

// #208 evidence term: the surface's departure from the chart's own linear P1 height, normalised by
// the level interval L of the two charted rungs bracketing that original-chart P1 height. The
// reference P1 is the original chart TIN (#195 true P1) and the tolerance is the height-evidence
// coplanarity epsilon; the dimensionless departure Δ/L enters the same squared-exponential frame as
// the distance term, with 0.3·L as the characteristic scale. Source: Hörmann et al. 2003 bracket
// profile / linear between-contour height, Fritsch & Carlson 1980 shape-preserving interpolation
// (overshoot criterion), Amante & Eakins 2016 for uncertainty growing away from what the chart says.
double DistanceConfidence::departureWeight(const TinField &tin, std::array<double, 2> qGrid, double depth) const
{
  constexpr double kLevelFraction = 1.0 / 3.0;
  if (!hasFreeNodes_ || static_cast<int>(tin.ct.mesh.vertices.size()) <= originalNodeCount_ || levels_.size() < 2)
  {
    return 1.0;
  }
  const Point pnt{static_cast<std::int64_t>(std::llround(qGrid[0])), static_cast<std::int64_t>(std::llround(qGrid[1]))};
  const int bf = locateFace(originalDcel_, pnt, originalHint_);
  if (bf < 0)
  {
    return 1.0;
  }
  originalHint_ = bf;
  const double zP1 = baryDepth(originalTin_, bf, pnt);
  double interval = 0.0;
  if (!levelIntervalContaining(levels_, zP1, interval))
  {
    return 1.0;
  }
  const double departure = std::abs(depth - zP1);
  if (departure <= height_evidence::kCoplanarEpsM)
  {
    return 1.0;
  }
  const double ratio = departure / (kLevelFraction * interval);
  return std::exp(-ratio * ratio);
}

} // namespace leadline
