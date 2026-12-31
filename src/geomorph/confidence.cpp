#include "geomorph/confidence.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <functional>
#include <future>
#include <limits>
#include <map>
#include <stdexcept>
#include <utility>

#include "chart_quantizer.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "land_mask.h"
#include "predicates.h"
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

double densityFallbackWidthM(const CdtInput &input, const Quantizer &q)
{
  const int n = static_cast<int>(input.nodes.size());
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

double referenceScale(const TinField &tin)
{
  const auto &v = tin.ct.mesh.vertices;
  double sum = 0.0;
  int n = 0;
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    sum += dist(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)]);
    sum += dist(v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]);
    sum += dist(v[static_cast<std::size_t>(t.c)], v[static_cast<std::size_t>(t.a)]);
    n += 3;
  }
  return (n > 0) ? sum / n : 1.0;
}

double confidenceAt(const TinField &tin, int face, Point q, double dRef)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const auto &v = tin.ct.mesh.vertices;
  const double d = std::min({dist(v[static_cast<std::size_t>(t.a)], q), dist(v[static_cast<std::size_t>(t.b)], q),
                             dist(v[static_cast<std::size_t>(t.c)], q)});
  const double r = d / dRef;
  return std::exp(-r * r);
}

namespace
{

// A hundredth inside the limits, so that no rounding in an output moves a number out of its class.
constexpr double kMostBounded = 0.99 * kSureConfidence;
constexpr double kLeastBounded = 1.01 * kBoundedConfidence;
constexpr double kMostAssumed = 0.99 * kBoundedConfidence;

double mostOf(EvidenceClass evidence)
{
  constexpr std::array<double, 4> kMost = {kMostAssumed, kMostBounded, 1.0, 1.0};
  return kMost.at(static_cast<std::size_t>(evidence));
}

bool touchesLimited(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const auto is = [&](int v) { return tin.limited[static_cast<std::size_t>(v)] != 0; };
  return !tin.limited.empty() && (is(t.a) || is(t.b) || is(t.c));
}

double chartReferenceWidthM(const SparseChart &chart, const CdtInput &input, const Quantizer &quant)
{
  const std::map<double, std::vector<std::pair<Point, Point>>> byLevel = contourSegmentsByLevel(chart);
  const std::vector<double> levels = strip_detail::ladderLevels(chart);
  std::vector<SegmentIndex> index(levels.size());
  for (std::size_t i = 0; i < levels.size(); ++i)
  {
    const auto it = byLevel.find(levels[i]);
    if (it != byLevel.end())
    {
      index[i].build(worldSegmentPairs(it->second, quant));
    }
  }
  const double stripMedian = medianStripWidthM(byLevel, levels, index, quant);
  return stripMedian > 0.0 ? stripMedian : densityFallbackWidthM(input, quant);
}

// Depth accuracy of ZOC A2 and B (IHO S-57 Ed. 3.1, attribute CATZOC): 1 m and 2 % of the depth.
double zoneOfConfidenceB(double depth) { return 1.0 + 0.02 * std::abs(depth); }

PlaceConfidence least(const PlaceConfidence &a, const PlaceConfidence &b)
{
  return {std::min(a.value, b.value), std::min(a.evidence, b.evidence), std::max(a.support, b.support)};
}

// The greatest spacing of registered depths that a survey may have, 3 depths or 25 m (IHO S-44 Ed. 6.1.0, 3.5.2; Ed. 5,
// Table 1, Order 1b).
double surveySpacingM(double depth) { return std::max(25.0, 3.0 * std::abs(depth)); }

// The support points of the neatline carry a depth that nobody measured.
SparseChart observed(const SparseChart &chart)
{
  SparseChart out = chart;
  std::erase_if(out.soundings, [](const Sounding &s) { return s.role != SoundingRole::Cartographic; });
  return out;
}

Point gridPoint(const Vec2 &g)
{
  return {static_cast<std::int64_t>(std::llround(g[0])), static_cast<std::int64_t>(std::llround(g[1]))};
}

double gaussian(double distanceM, double scaleM)
{
  return distanceM < 0.0 ? 0.0 : std::exp(-std::pow(distanceM / scaleM, 2.0));
}

} // namespace

ConfidenceField::ConfidenceField(const SparseChart &chart) : quant_(quantizerFromChart(chart)), evidence_(chart)
{
  const SparseChart seen = observed(chart);
  const CdtInput base = cdtInputFromChart(seen);
  referenceWidthM_ = chartReferenceWidthM(chart, base, quant_);
  originalTin_ = buildTinField(delaunayConstrained(base.nodes, base.constraints), base.depth);
  originalDcel_ = buildDcel(originalTin_.ct);
  triangles_ = ChartedTriangles(seen, originalTin_, originalDcel_, quant_);
}

// How far the data hold there; under kSureConfidence where no charted depth is right there.
double ConfidenceField::hold(const DepthEvidence &e, double nearestM, std::array<double, 2> inside,
                             Cursor &cursor) const
{
  const double width = e.widthM > 0.0 ? e.widthM * referenceWidthM_ / (e.widthM + referenceWidthM_) : referenceWidthM_;
  const double sounding = gaussian(e.soundingM, width);
  // Where the chart's own triangle is flat between lines, the depth ignores the sounding next to it.
  const bool bounded = e.ground == EvidenceClass::Bounded;
  const bool atSounding = e.soundingM >= 0.0 && e.soundingM <= kSoundingSpotM && sounding >= kSureConfidence &&
                          (bounded || !isUnsoundedFlat(inside, cursor));
  const double lines =
      bounded ? gaussian(nearestM, e.widthM > 0.0 ? std::min(e.widthM, referenceWidthM_) : referenceWidthM_) : 0.0;
  return std::max(lines, atSounding ? sounding : 0.0);
}

double ConfidenceField::support(double nearestM) const
{
  return std::isfinite(nearestM) ? gaussian(nearestM, referenceWidthM_) : 0.0;
}

// The depth decides the class and not the support.
double ConfidenceField::supportAt(const TinField &tin, int face, std::array<double, 2> qGrid) const
{
  return at(tin, face, qGrid, baryDepth(tin, face, gridPoint(qGrid))).support;
}

double ConfidenceField::distanceM(std::array<double, 2> aGrid, std::array<double, 2> bGrid) const
{
  return std::hypot((aGrid[0] - bGrid[0]) / quant_.scaleX(), (aGrid[1] - bGrid[1]) / quant_.scaleY());
}

PlaceConfidence ConfidenceField::between(EvidenceClass evidence, double nearestM, int chartFace) const
{
  const double gap = chartFace < 0 ? 0.0 : triangles_.gapM(chartFace);
  const double closeness = gap > 0.0 ? 1.0 - std::min(2.0 * nearestM / gap, 1.0) : 0.0;
  const bool bounded = evidence == EvidenceClass::Bounded;
  const double bottom = bounded ? kLeastBounded : kLeast;
  const double top = bounded ? kMostBounded : kMostAssumed;
  return {bottom + closeness * (top - bottom), evidence, support(nearestM)};
}

namespace
{
bool inferredQuayCorner(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[face];
  for (const int v : {t.a, t.b, t.c})
    if (v < static_cast<int>(tin.quayFeet.size()) && inferredQuayFoot(tin.quayFeet[v]))
      return true;
  return false;
}
} // namespace

PlaceConfidence ConfidenceField::at(const TinField &tin, int face, std::array<double, 2> qGrid, double depth,
                                    Cursor &cursor) const
{
  // A sixteenth of the way to the centroid is off any line that the point lies on, on the side of the face.
  const Point c = faceCentroid(tin, face);
  const Vec2 inside{qGrid[0] + (static_cast<double>(c.x) - qGrid[0]) / 16.0,
                    qGrid[1] + (static_cast<double>(c.y) - qGrid[1]) / 16.0};
  const DepthEvidence e = evidence_.at(qGrid, inside, cursor.evidence);
  const double nearest = std::min(e.soundingM >= 0.0 ? e.soundingM : std::numeric_limits<double>::infinity(),
                                  e.isobathM >= 0.0 ? e.isobathM : std::numeric_limits<double>::infinity());
  const int onChart = chartFace(gridPoint(inside), cursor);
  // On a charted sounding or isobath the distance is exactly 0, found on the grid and not in metres.
  if (unknownQuayFace(tin, face))
    return {kLeast, EvidenceClass::Assumed};
  if (nearest > 0.0 && (touchesLimited(tin, face) || inferredQuayCorner(tin, face)))
  {
    return between(EvidenceClass::Assumed, nearest, onChart);
  }
  const double miss = possibleMissM({qGrid, inside, depth}, e, nearest, cursor) / zoneOfConfidenceB(depth);
  const double spacing = surveySpacingM(depth);
  const double here = std::min(hold(e, nearest, inside, cursor) / (1.0 + miss * miss), spacing / (spacing + nearest));
  if (here >= kSureConfidence)
  {
    return {here, EvidenceClass::Measured, support(nearest)};
  }
  // A surface more than a whole step off the chart's own depth is outside the two isobaths (#208).
  const bool betweenLines =
      e.ground == EvidenceClass::Bounded &&
      (onChart < 0 || std::abs(depth - baryDepth(originalTin_, onChart, gridPoint(qGrid))) <= e.stepM);
  const bool bounded = betweenLines || (onChart >= 0 && triangles_.isBounded(onChart));
  return between(bounded ? EvidenceClass::Bounded : EvidenceClass::Assumed, nearest, onChart);
}

int ConfidenceField::chartFace(Point p, Cursor &cursor) const
{
  const int face = locateFace(originalDcel_, p, cursor.chart);
  cursor.chart = face < 0 ? cursor.chart : face;
  return face;
}

bool ConfidenceField::isUnsoundedFlat(std::array<double, 2> qGrid, Cursor &cursor) const
{
  const int face = chartFace(gridPoint(qGrid), cursor);
  if (face < 0)
  {
    return false;
  }
  const Triangle &t = originalTin_.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const auto a = static_cast<std::size_t>(t.a);
  const auto b = static_cast<std::size_t>(t.b);
  const auto c = static_cast<std::size_t>(t.c);
  return originalTin_.depth[a] == originalTin_.depth[b] && originalTin_.depth[b] == originalTin_.depth[c] &&
         !triangles_.isSounding(t.a) && !triangles_.isSounding(t.b) && !triangles_.isSounding(t.c);
}

// Metres of depth per metre in the plane of one of the chart's own triangles.
double ConfidenceField::chartSlope(int face) const
{
  const P1Triangle t = faceTriangle(originalTin_, face);
  const Vec2 a = worldPoint(quant_, t.a);
  const Vec2 b = worldPoint(quant_, t.b);
  const Vec2 c = worldPoint(quant_, t.c);
  const Vec2 u{b[0] - a[0], b[1] - a[1]};
  const Vec2 v{c[0] - a[0], c[1] - a[1]};
  const double area = u[0] * v[1] - u[1] * v[0];
  const double zu = t.zb - t.za;
  const double zv = t.zc - t.za;
  return std::hypot(zu * v[1] - zv * u[1], zv * u[0] - zu * v[0]) / std::abs(area);
}

// What the chart's own slope makes of the distance to the nearest charted depth and of its error in position, and how
// far the surface leaves the chart's own linear depth. Outside the triangulation the chart says neither.
double ConfidenceField::possibleMissM(const Place &place, const DepthEvidence &e, double nearestM, Cursor &cursor) const
{
  const Point p = gridPoint(place.grid);
  const int face = chartFace(gridPoint(place.inside), cursor); // of the two sides of an edge the one that is meant
  const double strip = e.ground == EvidenceClass::Bounded && e.widthM > 0.0 ? e.stepM / e.widthM : 0.0;
  const double awayM = std::hypot(nearestM, kPositionErrorM);
  return face < 0
             ? strip * awayM
             : std::max(chartSlope(face), strip) * awayM + std::abs(place.depth - baryDepth(originalTin_, face, p));
}

namespace
{

// Calls work(begin, end) for the whole range in chunks of a fixed size on a few threads. Every chunk starts from the
// same state wherever it runs, so the answers do not depend on the number of cores.
void inChunks(std::size_t count, const std::function<void(std::size_t, std::size_t)> &work)
{
  constexpr std::size_t kChunk = 2048;
  constexpr std::size_t kMaxWorkers = 4;
  std::atomic<std::size_t> next{0};
  const auto run = [&]
  {
    for (std::size_t begin = next.fetch_add(kChunk); begin < count; begin = next.fetch_add(kChunk))
    {
      work(begin, std::min(begin + kChunk, count));
    }
  };
  std::vector<std::future<void>> helpers;
  for (std::size_t k = 1; k < kMaxWorkers && k * kChunk < count; ++k)
  {
    helpers.push_back(std::async(std::launch::async, run));
  }
  run();
  std::for_each(helpers.begin(), helpers.end(), [](std::future<void> &f) { f.get(); });
}

} // namespace

namespace
{

// The layer from the corners and centroids of all faces. Land has the greatest class, so any water around a vertex
// outranks it.
ConfidenceLayer gather(const TinField &tin, const std::vector<std::array<PlaceConfidence, 4>> &ofFace,
                       const PlaceConfidence &land)
{
  ConfidenceLayer out;
  out.vertices.assign(tin.ct.mesh.vertices.size(), {1.0, EvidenceClass::Land, 0.0});
  for (std::size_t f = 0; f < ofFace.size(); ++f)
  {
    out.faces.push_back(ofFace[f][3]);
    const Triangle &t = tin.ct.mesh.triangles[f];
    const std::array<int, 3> corners{t.a, t.b, t.c};
    for (std::size_t k = 0; k < 3 && out.faces[f].evidence != EvidenceClass::Land; ++k)
    {
      PlaceConfidence &v = out.vertices[static_cast<std::size_t>(corners[k])];
      v = least(v, ofFace[f][k]);
    }
  }
  std::replace_if(
      out.vertices.begin(), out.vertices.end(),
      [](const PlaceConfidence &v) { return v.evidence == EvidenceClass::Land; }, land);
  return out;
}

} // namespace

std::array<PlaceConfidence, 4> ConfidenceField::faceConfidence(const TinField &tin, int face, Cursor &cursor) const
{
  const auto place = [&](Point p, double depth)
  { return at(tin, face, {static_cast<double>(p.x), static_cast<double>(p.y)}, depth, cursor); };
  const P1Triangle t = faceTriangle(tin, face);
  const Point c = faceCentroid(tin, face);
  return {place(t.a, t.za), place(t.b, t.zb), place(t.c, t.zc), place(c, baryDepth(tin, face, c))};
}

ConfidenceLayer ConfidenceField::layer(const TinField &tin, const std::vector<LandArea> &land) const
{
  constexpr PlaceConfidence kLand{kLeast, EvidenceClass::Land};
  const std::vector<Triangle> &triangles = tin.ct.mesh.triangles;
  const LandQuery query(land);
  std::vector<std::array<PlaceConfidence, 4>> ofFace(triangles.size(), {kLand, kLand, kLand, kLand});
  const auto judge = [&](std::size_t begin, std::size_t end)
  {
    Cursor cursor;
    for (std::size_t f = begin; f < end; ++f)
    {
      const int face = static_cast<int>(f);
      const P1Triangle t = faceTriangle(tin, face);
      if (orient2d(t.a, t.b, t.c) != 0 && !query.contains(centroid(t)))
        ofFace[f] = faceConfidence(tin, face, cursor);
    }
  };
  inChunks(triangles.size(), judge);
  return gather(tin, ofFace, kLand);
}

IsoConfidence ConfidenceField::segment(const TinField &tin, double level, const IsoSeg &seg, Cursor &cursor) const
{
  if (seg.face < 0 || seg.face >= static_cast<int>(tin.ct.mesh.triangles.size()))
  {
    throw std::out_of_range("isobath segment references a face outside the product TIN");
  }
  IsoConfidence out;
  out.mean = 0.0;
  out.min = 1.0;
  for (int sample = 0; sample < 5; ++sample)
  {
    const double t = static_cast<double>(sample) / 4.0;
    const std::array<double, 2> q{seg.ax + t * (seg.bx - seg.ax), seg.ay + t * (seg.by - seg.ay)};
    const PlaceConfidence c = at(tin, seg.face, q, level, cursor);
    out.mean += c.value;
    out.min = std::min(out.min, c.value);
    out.evidence = std::min(out.evidence, c.evidence);
  }
  // Not above the class of the weakest sample; five equal values may round below themselves.
  out.mean = std::max(std::min(out.mean / 5.0, mostOf(out.evidence)), out.min);
  return out;
}

void ConfidenceField::attach(std::vector<IsoLevel> &isobaths, const TinField &tin) const
{
  std::vector<std::pair<double, IsoSeg *>> segments;
  for (IsoLevel &level : isobaths)
  {
    for (IsoSeg &seg : level.segs)
    {
      segments.emplace_back(level.level, &seg);
    }
  }
  const auto judge = [&](std::size_t begin, std::size_t end)
  {
    Cursor cursor;
    for (std::size_t i = begin; i < end; ++i)
    {
      IsoSeg &seg = *segments[i].second;
      const IsoConfidence c = segment(tin, segments[i].first, seg, cursor);
      seg.meanConfidence = c.mean;
      seg.minConfidence = c.min;
      seg.evidence = c.evidence;
      seg.hasConfidence = true;
    }
  };
  inChunks(segments.size(), judge);
}

} // namespace leadline
