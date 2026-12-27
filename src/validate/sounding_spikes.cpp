#include "validate/sounding_spikes.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "chart_quantizer.h"
#include "dcel_ops.h"
#include "geomorph/segment_index.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "land_mask.h"
#include "predicates.h"
#include "tin_field.h"
namespace leadline
{
namespace
{
using WorldPoint = std::array<double, 2>;
using SegWorld = std::pair<WorldPoint, WorldPoint>;
using PointKey = strip_detail::GridKey;
using AngledPart = std::pair<double, double>;
constexpr double kPi = 3.14159265358979323846;
constexpr int kMinControls = 8;
constexpr double kLimitQuantile = 0.99;
constexpr double kRefineStep = kPi / 180.0;
constexpr int kRefineHalfSteps = 30;
constexpr double kChartRadiusFraction = 1.0 / 3.0;
[[nodiscard]] WorldPoint worldOf(const Quantizer &q, const Point &p)
{
  return WorldPoint{q.toWorldX(p.x), q.toWorldY(p.y)};
}
[[nodiscard]] double dist2(const WorldPoint &a, const WorldPoint &b)
{
  const double dx = a[0] - b[0];
  const double dy = a[1] - b[1];
  return dx * dx + dy * dy;
}
[[nodiscard]] double quantile(std::vector<double> values, double q)
{
  if (values.empty())
    return 0.0;
  std::sort(values.begin(), values.end());
  const double idx = q * static_cast<double>(values.size() - 1);
  const std::size_t lo = static_cast<std::size_t>(std::floor(idx));
  const std::size_t hi = std::min(lo + 1, values.size() - 1);
  const double frac = idx - static_cast<double>(lo);
  return values[lo] * (1.0 - frac) + values[hi] * frac;
}
[[nodiscard]] bool onClosedSegment(const Point &a, const Point &b, const Point &p)
{
  return orient2d(a, b, p) == 0 && std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) &&
         std::min(a.y, b.y) <= p.y && p.y <= std::max(a.y, b.y);
}
[[nodiscard]] bool segmentsTouch(const Point &a, const Point &b, const Point &c, const Point &d)
{
  const int o1 = orient2d(a, b, c);
  const int o2 = orient2d(a, b, d);
  const int o3 = orient2d(c, d, a);
  const int o4 = orient2d(c, d, b);
  if ((o1 == 0 && onClosedSegment(a, b, c)) || (o2 == 0 && onClosedSegment(a, b, d)) ||
      (o3 == 0 && onClosedSegment(c, d, a)) || (o4 == 0 && onClosedSegment(c, d, b)))
    return true;
  if (o1 == 0 || o2 == 0 || o3 == 0 || o4 == 0)
    return false;
  return (o1 > 0) != (o2 > 0) && (o3 > 0) != (o4 > 0);
}
class WaterGuard
{
public:
  WaterGuard(const SparseChart &chart, const Quantizer &q) : quant_(q), land_(chart.land)
  {
    for (const Contour &c : chart.contours)
      addSegs(c.segments, false, q);
    for (const DeparePolygon &d : chart.depare)
      addSegs(d.boundary, false, q);
    for (const Wall &w : chart.walls)
    {
      for (const Point &p : w.line)
        nodes_.emplace(p.x, p.y);
      for (std::size_t k = 0; k + 1 < w.line.size(); ++k)
        addSegs({Segment{w.line[k], w.line[k + 1]}}, true, q);
    }
    for (const LandArea &l : chart.land)
      addSegs(l.boundary, true, q);
    for (const Sounding &s : chart.soundings)
    {
      nodes_.emplace(s.pos.x, s.pos.y);
      const WorldPoint p = worldOf(q, s.pos);
      lines_.push_back({p, p});
    }
    lineIndex_.build(lines_);
    barrierIndex_.build(barriers_);
    barrierGridIndex_.build(barrierGrid_);
  }
  [[nodiscard]] bool isChartNode(const Point &p) const { return nodes_.count({p.x, p.y}) != 0; }
  [[nodiscard]] double lineDistance(const WorldPoint &p) const
  {
    double d2 = 0.0;
    return nearest2(lineIndex_, p, d2) ? std::sqrt(d2) : std::numeric_limits<double>::infinity();
  }
  [[nodiscard]] bool siteInWater(const Point &gridPoint, const WorldPoint &world, double radius) const
  {
    double d2 = 0.0;
    if (land_.covers(gridPoint))
      return false;
    return !(nearest2(barrierIndex_, world, d2) && d2 <= (1e-6 * radius) * (1e-6 * radius));
  }
  [[nodiscard]] Point gridPointOf(const WorldPoint &w) const
  {
    return Point{std::llround((w[0] - quant_.originX()) * quant_.scaleX()),
                 std::llround((w[1] - quant_.originY()) * quant_.scaleY())};
  }
  [[nodiscard]] bool barrierTouch(const Point &a, const Point &b) const
  {
    return barrierGridIndex_.anyAlong(a, b, [this, &a, &b](std::size_t i)
                                      { return segmentsTouch(a, b, barrierGrid_[i].first, barrierGrid_[i].second); });
  }
  [[nodiscard]] bool segmentInWater(const WorldPoint &p, const WorldPoint &q) const
  {
    const double gx = (q[0] - quant_.originX()) * quant_.scaleX();
    const double gy = (q[1] - quant_.originY()) * quant_.scaleY();
    if (land_.contains(gx, gy) || barrierTouch(gridPointOf(p), gridPointOf(q)))
      return false;
    double d2 = 0.0;
    const double tol = 1e-6 * std::sqrt(dist2(p, q));
    return !(nearest2(barrierIndex_, q, d2) && d2 <= tol * tol);
  }

private:
  void addSegs(const std::vector<Segment> &segs, bool barrier, const Quantizer &q)
  {
    for (const Segment &s : segs)
    {
      nodes_.emplace(s.a.x, s.a.y);
      nodes_.emplace(s.b.x, s.b.y);
      if (s.a == s.b)
        continue;
      lines_.push_back({worldOf(q, s.a), worldOf(q, s.b)});
      if (barrier)
      {
        barriers_.push_back(lines_.back());
        barrierGrid_.push_back({s.a, s.b});
      }
    }
  }
  [[nodiscard]] static bool nearest2(const SegmentIndex &index, const WorldPoint &p, double &d2)
  {
    WorldPoint hit{};
    if (!index.nearest(p, hit))
      return false;
    d2 = (hit[0] - p[0]) * (hit[0] - p[0]) + (hit[1] - p[1]) * (hit[1] - p[1]);
    return true;
  }
  Quantizer quant_;
  LandQuery land_;
  SegmentIndex lineIndex_;
  SegmentIndex barrierIndex_;
  SegmentIndex barrierGridIndex_;
  std::vector<SegWorld> lines_;
  std::vector<SegWorld> barriers_;
  std::vector<std::pair<Point, Point>> barrierGrid_;
  std::set<PointKey> nodes_;
};
[[nodiscard]] std::vector<SegWorld> chartObjectSegments(const SparseChart &chart, const Quantizer &q)
{
  std::vector<SegWorld> segments;
  for (const Contour &contour : chart.contours)
    for (const Segment &segment : contour.segments)
      segments.push_back({worldOf(q, segment.a), worldOf(q, segment.b)});
  for (const Wall &wall : chart.walls)
  {
    if (wall.line.empty())
      continue;
    if (wall.line.size() == 1)
    {
      const WorldPoint p = worldOf(q, wall.line[0]);
      segments.push_back({p, p});
      continue;
    }
    for (std::size_t k = 0; k + 1 < wall.line.size(); ++k)
      segments.push_back({worldOf(q, wall.line[k]), worldOf(q, wall.line[k + 1])});
  }
  return segments;
}
struct ChartSpacing
{
  explicit ChartSpacing(const SparseChart &chart, const Quantizer &q)
  {
    buildSoundings(chart, q);
    buildOthers(chart, q);
    assignRadii(chart.soundings.size());
    buildUsable();
  }
  void buildSoundings(const SparseChart &chart, const Quantizer &q)
  {
    std::vector<SegWorld> segments;
    soundingWorld.reserve(chart.soundings.size());
    segments.reserve(chart.soundings.size());
    WorldPoint mn{std::numeric_limits<double>::max(), std::numeric_limits<double>::max()};
    WorldPoint mx{std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest()};
    for (const Sounding &sounding : chart.soundings)
    {
      const WorldPoint world = worldOf(q, sounding.pos);
      soundingWorld.push_back(world);
      segments.push_back({world, world});
      mn = {std::min(mn[0], world[0]), std::min(mn[1], world[1])};
      mx = {std::max(mx[0], world[0]), std::max(mx[1], world[1])};
    }
    soundingIndex.build(segments);
    reachM = std::hypot(mx[0] - mn[0], mx[1] - mn[1]) * (1.0 + 1e-12);
  }
  void buildOthers(const SparseChart &chart, const Quantizer &q) { otherIndex.build(chartObjectSegments(chart, q)); }
  void assignRadii(std::size_t count)
  {
    radii.assign(count, 0.0);
    for (std::size_t i = 0; i < count; ++i)
    {
      double nearest = std::numeric_limits<double>::infinity();
      const double point =
          soundingIndex.nearestAccepted(soundingWorld[i], reachM, [i](std::size_t id) { return id != i; });
      if (point >= 0.0)
        nearest = std::min(nearest, point);
      std::array<double, 2> hit{};
      if (!otherIndex.empty() && otherIndex.nearest(soundingWorld[i], hit))
        nearest = std::min(nearest, std::sqrt(dist2(soundingWorld[i], hit)));
      if (std::isfinite(nearest) && nearest > 0.0)
        radii[i] = nearest * kChartRadiusFraction;
    }
  }
  void buildUsable()
  {
    std::vector<SegWorld> segments;
    usableIds.clear();
    for (std::size_t i = 0; i < radii.size(); ++i)
    {
      if (radii[i] > 0.0)
      {
        usableIds.push_back(i);
        segments.push_back({soundingWorld[i], soundingWorld[i]});
      }
    }
    usableIndex.build(segments);
  }
  [[nodiscard]] double controlRadius(const WorldPoint &p) const
  {
    std::array<double, 2> hit{};
    std::size_t id = 0;
    if (usableIndex.empty() || !usableIndex.nearestWithId(p, hit, id))
      return 0.0;
    return radii[usableIds[id]];
  }
  std::vector<double> radii;
  std::vector<WorldPoint> soundingWorld;
  SegmentIndex otherIndex;
  SegmentIndex soundingIndex;
  SegmentIndex usableIndex;
  std::vector<std::size_t> usableIds;
  double reachM = 0.0;
};
[[nodiscard]] std::vector<std::vector<double>> computeEdgeAngles(const TinField &tin, const Quantizer &q)
{
  const std::vector<Point> &vertices = tin.ct.mesh.vertices;
  std::vector<std::vector<double>> angles(vertices.size());
  std::set<std::pair<int, int>> seen;
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    const std::array<int, 3> ids{t.a, t.b, t.c};
    for (int k = 0; k < 3; ++k)
    {
      const int u = ids[static_cast<std::size_t>(k)];
      const int v = ids[static_cast<std::size_t>((k + 1) % 3)];
      if (!seen.emplace(std::min(u, v), std::max(u, v)).second)
        continue;
      const double wx = static_cast<double>(vertices[v].x - vertices[u].x) / q.scaleX();
      const double wy = static_cast<double>(vertices[v].y - vertices[u].y) / q.scaleY();
      double a = std::atan2(wy, wx);
      if (a < 0.0)
        a += kPi;
      else if (a >= kPi)
        a -= kPi;
      angles[static_cast<std::size_t>(u)].push_back(a);
      angles[static_cast<std::size_t>(v)].push_back(a);
    }
  }
  return angles;
}
struct SiteSample
{
  bool inWater = false;
  double depth = 0.0;
  double value = 0.0;
  double slope = 0.0;
  double spacingM = 0.0;
};
[[nodiscard]] double narrowPart(double z0, const std::array<double, 4> &z)
{
  const double h1 = 0.5 * (z[0] + z[1]) - z0;
  const double h2 = 0.5 * (z[2] + z[3]) - z0;
  return h1 - 0.25 * h2;
}
[[nodiscard]] double signedNarrowness(const std::vector<AngledPart> &samples, double zeroTol)
{
  bool positive = true;
  bool negative = true;
  double best = 0.0;
  for (const AngledPart &sample : samples)
  {
    const double part = sample.second;
    positive = positive && part > zeroTol;
    negative = negative && part < -zeroTol;
    if (std::fabs(part) > 0.0 && (best == 0.0 || std::fabs(part) < std::fabs(best)))
      best = part;
  }
  return positive || negative ? best : 0.0;
}
struct SiteContext
{
  SiteContext(const TinField &tinIn, const SparseChart &chartIn, const Quantizer &quantIn)
      : tin(&tinIn), chart(&chartIn), quant(quantIn), guard(chartIn, quantIn), chartSpacing(chartIn, quantIn),
        dcel(buildDcel(tinIn.ct)), edgeAngles(computeEdgeAngles(tinIn, quantIn)),
        faceAt(tinIn.ct.mesh.vertices.size(), -1), depthRange(depthRangeOf(tinIn))
  {
    for (int i = 0; i < static_cast<int>(tinIn.ct.mesh.vertices.size()); ++i)
    {
      const Point &p = tinIn.ct.mesh.vertices[static_cast<std::size_t>(i)];
      vertexAt.emplace(PointKey{p.x, p.y}, i);
    }
    for (int f = 0; f < static_cast<int>(tinIn.ct.mesh.triangles.size()); ++f)
    {
      const Triangle &t = tinIn.ct.mesh.triangles[static_cast<std::size_t>(f)];
      for (const int v : {t.a, t.b, t.c})
        if (faceAt[static_cast<std::size_t>(v)] < 0)
          faceAt[static_cast<std::size_t>(v)] = f;
    }
  }
  [[nodiscard]] static double depthRangeOf(const TinField &tin)
  {
    if (tin.depth.empty())
      return 0.0;
    const auto mm = std::minmax_element(tin.depth.begin(), tin.depth.end());
    return *mm.second - *mm.first;
  }
  const TinField *tin;
  const SparseChart *chart;
  Quantizer quant;
  WaterGuard guard;
  ChartSpacing chartSpacing;
  Dcel dcel;
  std::vector<std::vector<double>> edgeAngles;
  std::map<PointKey, int> vertexAt;
  std::vector<int> faceAt;
  double depthRange = 0.0;
};
struct Ray
{
  const SiteContext *ctx = nullptr;
  int face = -1;
  int vertex = -1;
  WorldPoint origin{};
  bool checkWater = false;
};
[[nodiscard]] bool rayDepth(const Ray &ray, const WorldPoint &target, double &depth)
{
  if (ray.checkWater && !ray.ctx->guard.segmentInWater(ray.origin, target))
    return false;
  const Quantizer &q = ray.ctx->quant;
  const Point p{std::llround((target[0] - q.originX()) * q.scaleX()),
                std::llround((target[1] - q.originY()) * q.scaleY())};
  const std::optional<double> z = sampleDepth(*ray.ctx->tin, ray.ctx->dcel, p, ray.face);
  if (!z)
    return false;
  depth = *z;
  return true;
}
[[nodiscard]] bool rayFour(const Ray &ray, double angle, double r, std::array<double, 4> &z)
{
  const double dx = r * std::cos(angle);
  const double dy = r * std::sin(angle);
  return rayDepth(ray, WorldPoint{ray.origin[0] + dx, ray.origin[1] + dy}, z[0]) &&
         rayDepth(ray, WorldPoint{ray.origin[0] - dx, ray.origin[1] - dy}, z[1]) &&
         rayDepth(ray, WorldPoint{ray.origin[0] + 2.0 * dx, ray.origin[1] + 2.0 * dy}, z[2]) &&
         rayDepth(ray, WorldPoint{ray.origin[0] - 2.0 * dx, ray.origin[1] - 2.0 * dy}, z[3]);
}
[[nodiscard]] std::optional<double> rayNarrowPart(const Ray &ray, double angle, double z0, double r)
{
  std::array<double, 4> z{};
  if (!rayFour(ray, angle, r, z))
    return std::nullopt;
  return narrowPart(z0, z);
}
[[nodiscard]] bool baseParts(const Ray &ray, double z0, double r, std::vector<AngledPart> &samples)
{
  const std::vector<double> &edges = ray.ctx->edgeAngles[static_cast<std::size_t>(ray.vertex)];
  for (int k = 0; k < kSoundingSpikeDirections; ++k)
  {
    const double angle = k * 2.0 * kPi / kSoundingSpikeDirections;
    const std::optional<double> part = rayNarrowPart(ray, angle, z0, r);
    if (!part)
      return false;
    samples.emplace_back(angle, *part);
  }
  for (const double angle : edges)
  {
    const std::optional<double> part = rayNarrowPart(ray, angle, z0, r);
    if (!part)
      return false;
    samples.emplace_back(angle, *part);
  }
  return true;
}
[[nodiscard]] bool refineAroundBest(const Ray &ray, double z0, double r, std::vector<AngledPart> &samples)
{
  std::size_t best = 0;
  for (std::size_t i = 1; i < samples.size(); ++i)
    if (std::fabs(samples[i].second) < std::fabs(samples[best].second))
      best = i;
  const double centre = samples[best].first;
  // A P1 mesh bends only along mesh edges, so a crease between the fixed rays has its minimum
  // narrowness at an intermediate angle: refine around the smallest deviation to about 1 degree.
  for (int k = -kRefineHalfSteps; k <= kRefineHalfSteps; ++k)
  {
    const double angle = centre + static_cast<double>(k) * kRefineStep;
    const std::optional<double> part = rayNarrowPart(ray, angle, z0, r);
    if (!part)
      return false;
    samples.emplace_back(angle, *part);
  }
  return true;
}
[[nodiscard]] bool measureDirections(const Ray &ray, double z0, double r, SiteSample &out)
{
  std::vector<AngledPart> samples;
  const auto &edges = ray.ctx->edgeAngles[static_cast<std::size_t>(ray.vertex)];
  samples.reserve(static_cast<std::size_t>(kSoundingSpikeDirections + edges.size() + 2 * kRefineHalfSteps + 1));
  if (!baseParts(ray, z0, r, samples) || !refineAroundBest(ray, z0, r, samples))
    return false;
  double slopeSum = 0.0;
  for (int k = 0; k < kSoundingSpikeDirections; ++k)
  {
    std::array<double, 4> z{};
    if (!rayFour(ray, k * 2.0 * kPi / kSoundingSpikeDirections, r, z))
      return false;
    const double grad = (z[0] - z[1]) / (2.0 * r);
    slopeSum += grad * grad;
  }
  out.slope = std::sqrt(slopeSum / kSoundingSpikeDirections);
  const double verticalScale = std::max({std::fabs(z0), out.slope * r, ray.ctx->depthRange});
  const double zeroTol = 64.0 * std::numeric_limits<double>::epsilon() * verticalScale;
  out.value = signedNarrowness(samples, zeroTol);
  out.inWater = true;
  return true;
}
[[nodiscard]] SiteSample measureSite(const SiteContext &ctx, int vertex, double r)
{
  SiteSample out;
  const Point &p = ctx.tin->ct.mesh.vertices[static_cast<std::size_t>(vertex)];
  if (!(r > 0.0))
    return out;
  const WorldPoint world = worldOf(ctx.quant, p);
  out.spacingM = r;
  out.depth = ctx.tin->depth[static_cast<std::size_t>(vertex)];
  if (!ctx.guard.siteInWater(p, world, r))
    return out;
  const Ray ray{&ctx, ctx.faceAt[static_cast<std::size_t>(vertex)], vertex, world,
                ctx.guard.lineDistance(world) <= 2.0 * r};
  if (!measureDirections(ray, out.depth, r, out))
    out.inWater = false;
  return out;
}
struct ControlSample
{
  double slope = 0.0;
  double value = 0.0;
};
[[nodiscard]] std::vector<ControlSample> collectControls(const SiteContext &ctx)
{
  std::vector<ControlSample> controls;
  const std::vector<Point> &vertices = ctx.tin->ct.mesh.vertices;
  for (int v = 0; v < static_cast<int>(vertices.size()); ++v)
  {
    const Point &p = vertices[static_cast<std::size_t>(v)];
    const WorldPoint world = worldOf(ctx.quant, p);
    const double r = ctx.chartSpacing.controlRadius(world);
    if (ctx.guard.isChartNode(p) || !(r > 0.0))
      continue;
    if (ctx.guard.lineDistance(world) <= 2.0 * r)
      continue;
    const SiteSample sample = measureSite(ctx, v, r);
    if (sample.inWater)
      controls.push_back(ControlSample{sample.slope, std::fabs(sample.value)});
  }
  return controls;
}
struct LimitResult
{
  bool available = false;
  int count = 0;
  double limit = 0.0;
};
class ControlPopulation
{
public:
  explicit ControlPopulation(std::vector<ControlSample> samples) : samples_(std::move(samples))
  {
    std::vector<double> slopes;
    slopes.reserve(samples_.size());
    for (const ControlSample &s : samples_)
    {
      slopes.push_back(s.slope);
      minSlope_ = std::min(minSlope_, s.slope);
      maxSlope_ = std::max(maxSlope_, s.slope);
    }
    medianSlope_ = quantile(slopes, 0.5);
  }
  [[nodiscard]] int size() const { return static_cast<int>(samples_.size()); }
  [[nodiscard]] std::vector<double> valuesInBand(double slope, double halfWidth) const
  {
    std::vector<double> values;
    for (const ControlSample &s : samples_)
      if (std::fabs(s.slope - slope) <= halfWidth)
        values.push_back(s.value);
    return values;
  }
  [[nodiscard]] LimitResult limitFor(double slope, double numericFloor) const
  {
    LimitResult out;
    if (static_cast<int>(samples_.size()) < kMinControls)
      return out;
    const double reach = std::max(std::fabs(maxSlope_ - slope), std::fabs(minSlope_ - slope));
    double half = std::max(0.5 * slope, 0.25 * medianSlope_);
    std::vector<double> values = valuesInBand(slope, half);
    while (static_cast<int>(values.size()) < kMinControls && half < reach)
    {
      half = half > 0.0 ? half * 2.0 : std::max(reach, 1e-300);
      values = valuesInBand(slope, half);
    }
    if (static_cast<int>(values.size()) < kMinControls)
      return out;
    out.available = true;
    out.count = static_cast<int>(values.size());
    out.limit = std::max(quantile(values, kLimitQuantile), numericFloor);
    return out;
  }

private:
  std::vector<ControlSample> samples_;
  double medianSlope_ = 0.0;
  double minSlope_ = std::numeric_limits<double>::infinity();
  double maxSlope_ = 0.0;
};
void fillExcess(SoundingSpikeClassTotal &out, const std::vector<double> &e)
{
  if (e.empty())
    return;
  out.excessMedian = quantile(e, 0.5);
  out.excessP90 = quantile(e, 0.9);
  out.excessMax = *std::max_element(e.begin(), e.end());
  out.excessSum = std::accumulate(e.begin(), e.end(), 0.0);
}

void fillTotals(SoundingSpikeResult &result)
{
  const std::array<SoundingSpikeClass, kSoundingSpikeClassCount> classes = {
      SoundingSpikeClass::Ordinary, SoundingSpikeClass::Bank, SoundingSpikeClass::Pit, SoundingSpikeClass::Unknown};
  std::array<std::vector<double>, kSoundingSpikeClassCount> excess;
  for (int i = 0; i < kSoundingSpikeClassCount; ++i)
    result.totals[static_cast<std::size_t>(i)].soundingClass = classes[static_cast<std::size_t>(i)];
  for (const SoundingSpikeRecord &r : result.records)
  {
    SoundingSpikeClassTotal &t = result.totals[static_cast<std::size_t>(r.soundingClass)];
    ++t.soundings;
    r.judged ? ++t.judged : ++t.notJudged;
    if (r.standingOut)
    {
      ++t.standingOut;
      excess[static_cast<std::size_t>(r.soundingClass)].push_back(r.excess);
    }
  }
  for (int c = 0; c < kSoundingSpikeClassCount; ++c)
  {
    const SoundingSpikeClassTotal &t = result.totals[static_cast<std::size_t>(c)];
    result.judged += t.judged;
    result.standingOut += t.standingOut;
    fillExcess(result.totals[static_cast<std::size_t>(c)], excess[static_cast<std::size_t>(c)]);
  }
}

void judgeSample(const SiteContext &ctx, const ControlPopulation &population, const SiteSample &sample,
                 SoundingSpikeRecord &record)
{
  record.surfaceDepth = sample.depth;
  record.localSpacingM = sample.spacingM;
  record.localSlope = sample.slope;
  record.value = sample.value;
  if (!sample.inWater)
  {
    record.reason = SoundingSpikeReason::LeavesWater;
    return;
  }
  const double verticalScale = std::max({std::fabs(sample.depth), sample.slope * sample.spacingM, ctx.depthRange});
  const double numericFloor = 64.0 * std::numeric_limits<double>::epsilon() * verticalScale;
  const LimitResult limit = population.limitFor(sample.slope, std::max(numericFloor, kChartedDepthFloorM));
  record.controlCount = limit.count;
  if (!limit.available)
  {
    record.reason = SoundingSpikeReason::InsufficientControls;
    return;
  }
  record.hasLimit = true;
  record.limit = limit.limit;
  record.judged = true;
  record.standingOut = std::fabs(record.value) > record.limit;
  record.excess = record.standingOut ? std::fabs(record.value) - record.limit : 0.0;
}

[[nodiscard]] SoundingSpikeRecord measureSounding(const SiteContext &ctx, const ControlPopulation &population,
                                                  int index, SoundingSpikeClass cls)
{
  const Sounding &sounding = ctx.chart->soundings[static_cast<std::size_t>(index)];
  SoundingSpikeRecord record;
  record.soundingIndex = index;
  record.pos = sounding.pos;
  record.chartDepth = sounding.depth;
  record.soundingClass = cls;
  const auto it = ctx.vertexAt.find(PointKey{record.pos.x, record.pos.y});
  if (it == ctx.vertexAt.end())
  {
    record.reason = SoundingSpikeReason::NotOnSurface;
    return record;
  }
  const double r = ctx.chartSpacing.radii[static_cast<std::size_t>(index)];
  if (!(r > 0.0))
  {
    record.reason = SoundingSpikeReason::InsufficientControls;
    return record;
  }
  judgeSample(ctx, population, measureSite(ctx, it->second, r), record);
  return record;
}
} // namespace
const char *soundingSpikeClassName(SoundingSpikeClass soundingClass)
{
  static const char *const names[] = {"ordinary", "bank", "pit", "unknown"};
  const std::size_t i = static_cast<std::size_t>(soundingClass);
  return i < kSoundingSpikeClassCount ? names[i] : "unknown";
}
const char *soundingSpikeReasonName(SoundingSpikeReason reason)
{
  static const char *const names[] = {"none", "not_on_surface", "leaves_water", "insufficient_controls"};
  const std::size_t i = static_cast<std::size_t>(reason);
  return i < 4 ? names[i] : "none";
}
SoundingSpikeResult measureSoundingSpikes(const TinField &tin, const SparseChart &chart,
                                          const std::vector<SoundingSpikeClass> &classes)
{
  SoundingSpikeResult result;
  if (tin.ct.mesh.vertices.empty() || tin.ct.mesh.triangles.empty())
    return result;
  const Quantizer quant = quantizerFromChart(chart);
  const SiteContext ctx(tin, chart, quant);
  const ControlPopulation population(collectControls(ctx));
  result.controlNodes = population.size();
  result.records.reserve(chart.soundings.size());
  for (int i = 0; i < static_cast<int>(chart.soundings.size()); ++i)
  {
    const SoundingSpikeClass cls = static_cast<std::size_t>(i) < classes.size() ? classes[static_cast<std::size_t>(i)]
                                                                                : SoundingSpikeClass::Unknown;
    result.records.push_back(measureSounding(ctx, population, i, cls));
  }
  fillTotals(result);
  return result;
}
} // namespace leadline
