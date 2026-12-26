#include "validate/sounding_spikes.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "cdt_input.h"
#include "dcel.h"
#include "dcel_ops.h"
#include "geomorph/segment_index.h"
#include "land_mask.h"

namespace leadline
{

namespace
{

using Vec2 = std::array<double, 2>;
using SegWorld = std::pair<Vec2, Vec2>;
using PointKey = std::pair<std::int64_t, std::int64_t>;

constexpr double kPi = 3.14159265358979323846;
constexpr int kMinControls = 8;
constexpr double kLimitQuantile = 0.99;

struct Frame
{
  double scaleX = 1.0;
  double scaleY = 1.0;

  [[nodiscard]] Vec2 toWorld(const Point &p) const
  {
    return {static_cast<double>(p.x) / scaleX, static_cast<double>(p.y) / scaleY};
  }
  [[nodiscard]] double gridX(double worldX) const { return worldX * scaleX; }
  [[nodiscard]] double gridY(double worldY) const { return worldY * scaleY; }
};

[[nodiscard]] Frame frameOf(const SparseChart &chart)
{
  Frame frame;
  frame.scaleX = chart.scaleX > 0.0 ? chart.scaleX : 1.0;
  frame.scaleY = chart.scaleY > 0.0 ? chart.scaleY : 1.0;
  return frame;
}

[[nodiscard]] double dist2(const Vec2 &a, const Vec2 &b)
{
  const double dx = a[0] - b[0];
  const double dy = a[1] - b[1];
  return dx * dx + dy * dy;
}

void pushSegment(const Point &a, const Point &b, const Frame &frame, std::vector<SegWorld> &out)
{
  if (a == b)
  {
    return;
  }
  out.push_back({frame.toWorld(a), frame.toWorld(b)});
}

void appendContourLines(const SparseChart &chart, const Frame &frame, std::vector<SegWorld> &lines)
{
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      pushSegment(s.a, s.b, frame, lines);
    }
  }
  for (const DeparePolygon &d : chart.depare)
  {
    for (const Segment &s : d.boundary)
    {
      pushSegment(s.a, s.b, frame, lines);
    }
  }
}

void appendShoreLines(const SparseChart &chart, const Frame &frame, std::vector<SegWorld> &lines,
                      std::vector<SegWorld> &barriers)
{
  for (const Wall &w : chart.walls)
  {
    for (std::size_t k = 0; k + 1 < w.line.size(); ++k)
    {
      pushSegment(w.line[k], w.line[k + 1], frame, lines);
      pushSegment(w.line[k], w.line[k + 1], frame, barriers);
    }
  }
  for (const LandArea &l : chart.land)
  {
    for (const Segment &s : l.boundary)
    {
      pushSegment(s.a, s.b, frame, lines);
      pushSegment(s.a, s.b, frame, barriers);
    }
  }
}

void appendTinWalls(const TinField &tin, const Frame &frame, std::vector<SegWorld> &lines,
                    std::vector<SegWorld> &barriers)
{
  const std::vector<Point> &vertices = tin.ct.mesh.vertices;
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    if (!c.wall)
    {
      continue;
    }
    const Point &a = vertices[static_cast<std::size_t>(c.u)];
    const Point &b = vertices[static_cast<std::size_t>(c.v)];
    pushSegment(a, b, frame, lines);
    pushSegment(a, b, frame, barriers);
  }
}

void addSegmentKeys(std::set<PointKey> &keys, const std::vector<Segment> &segments)
{
  for (const Segment &s : segments)
  {
    keys.emplace(s.a.x, s.a.y);
    keys.emplace(s.b.x, s.b.y);
  }
}

void addContourKeys(std::set<PointKey> &keys, const SparseChart &chart)
{
  for (const Contour &c : chart.contours)
  {
    addSegmentKeys(keys, c.segments);
  }
  for (const DeparePolygon &d : chart.depare)
  {
    addSegmentKeys(keys, d.boundary);
  }
}

void addShoreKeys(std::set<PointKey> &keys, const SparseChart &chart)
{
  for (const Wall &w : chart.walls)
  {
    for (const Point &p : w.line)
    {
      keys.emplace(p.x, p.y);
    }
  }
  for (const LandArea &l : chart.land)
  {
    addSegmentKeys(keys, l.boundary);
  }
}

void addChartNodeKeys(std::set<PointKey> &keys, const SparseChart &chart)
{
  const CdtInput input = cdtInputFromChart(chart);
  for (const Point &p : input.nodes)
  {
    keys.emplace(p.x, p.y);
  }
  addContourKeys(keys, chart);
  addShoreKeys(keys, chart);
  for (const Sounding &s : chart.soundings)
  {
    keys.emplace(s.pos.x, s.pos.y);
  }
}

[[nodiscard]] std::set<PointKey> chartNodeKeys(const SparseChart &chart)
{
  std::set<PointKey> keys;
  addChartNodeKeys(keys, chart);
  return keys;
}

class SurfaceSampler
{
public:
  explicit SurfaceSampler(const TinField &tin)
      : tin_(&tin), dcel_(buildDcel(tin.ct)), vertexFace_(tin.ct.mesh.vertices.size(), -1)
  {
    const int faces = faceCount();
    for (int f = 0; f < faces; ++f)
    {
      const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
      setFace(t.a, f);
      setFace(t.b, f);
      setFace(t.c, f);
    }
  }

  [[nodiscard]] int startFace(int vertex) const
  {
    if (vertex < 0 || vertex >= static_cast<int>(vertexFace_.size()))
    {
      return -1;
    }
    return vertexFace_[static_cast<std::size_t>(vertex)];
  }

  [[nodiscard]] bool depthAt(double gx, double gy, int hintFace, double &depth) const
  {
    const int face = locate(gx, gy, hintFace);
    if (face < 0)
    {
      return false;
    }
    depth = depthInFace(face, gx, gy);
    return true;
  }

private:
  void setFace(int vertex, int face)
  {
    const std::size_t k = static_cast<std::size_t>(vertex);
    if (vertexFace_[k] < 0)
    {
      vertexFace_[k] = face;
    }
  }

  [[nodiscard]] int faceCount() const { return static_cast<int>(dcel_.halfEdges.size() / 3); }

  [[nodiscard]] int locate(double gx, double gy, int hintFace) const
  {
    const int faces = faceCount();
    if (faces == 0)
    {
      return -1;
    }
    int face = (hintFace >= 0 && hintFace < faces) ? hintFace : 0;
    const int cap = 2 * faces + 8;
    for (int step = 0; step < cap; ++step)
    {
      const int edge = outsideEdge(face, gx, gy);
      if (edge < 0)
      {
        return face;
      }
      const HalfEdge &he = dcel_.halfEdges[static_cast<std::size_t>(3 * face + edge)];
      if (he.twin < 0)
      {
        return -1;
      }
      face = dcel_.halfEdges[static_cast<std::size_t>(he.twin)].face;
    }
    return -1;
  }

  [[nodiscard]] int outsideEdge(int face, double gx, double gy) const
  {
    const int base = 3 * face;
    for (int k = 0; k < 3; ++k)
    {
      const HalfEdge &he = dcel_.halfEdges[static_cast<std::size_t>(base + k)];
      const Point &a = dcel_.vertices[static_cast<std::size_t>(he.origin)];
      const int dest = halfEdgeDest(dcel_, base + k);
      const Point &b = dcel_.vertices[static_cast<std::size_t>(dest)];
      const double ax = static_cast<double>(a.x);
      const double ay = static_cast<double>(a.y);
      const double bx = static_cast<double>(b.x);
      const double by = static_cast<double>(b.y);
      const double cross = (bx - ax) * (gy - ay) - (by - ay) * (gx - ax);
      const double mag = std::fabs((bx - ax) * (gy - ay)) + std::fabs((by - ay) * (gx - ax));
      const double tol = 64.0 * std::numeric_limits<double>::epsilon() * std::max(mag, 1.0);
      if (cross < -tol)
      {
        return k;
      }
    }
    return -1;
  }

  [[nodiscard]] double depthInFace(int face, double gx, double gy) const
  {
    const Triangle &t = tin_->ct.mesh.triangles[static_cast<std::size_t>(face)];
    const std::vector<Point> &v = tin_->ct.mesh.vertices;
    const Point &pa = v[static_cast<std::size_t>(t.a)];
    const Point &pb = v[static_cast<std::size_t>(t.b)];
    const Point &pc = v[static_cast<std::size_t>(t.c)];
    const double ax = static_cast<double>(pa.x);
    const double ay = static_cast<double>(pa.y);
    const double bx = static_cast<double>(pb.x);
    const double by = static_cast<double>(pb.y);
    const double cx = static_cast<double>(pc.x);
    const double cy = static_cast<double>(pc.y);
    const double det = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    if (det == 0.0)
    {
      return tin_->depth[static_cast<std::size_t>(t.a)];
    }
    const double wa = ((bx - gx) * (cy - gy) - (by - gy) * (cx - gx)) / det;
    const double wb = ((cx - gx) * (ay - gy) - (cy - gy) * (ax - gx)) / det;
    const double wc = 1.0 - wa - wb;
    return wa * tin_->depth[static_cast<std::size_t>(t.a)] + wb * tin_->depth[static_cast<std::size_t>(t.b)] +
           wc * tin_->depth[static_cast<std::size_t>(t.c)];
  }

  const TinField *tin_;
  Dcel dcel_;
  std::vector<int> vertexFace_;
};

class WaterGuard
{
public:
  WaterGuard(const TinField &tin, const SparseChart &chart, const Frame &frame) : frame_(frame), land_(chart.land)
  {
    std::vector<SegWorld> lines;
    std::vector<SegWorld> barriers;
    appendContourLines(chart, frame, lines);
    appendShoreLines(chart, frame, lines, barriers);
    appendTinWalls(tin, frame, lines, barriers);
    lineIndex_.build(lines);
    barrierIndex_.build(barriers);
    std::vector<SegWorld> soundingSegs;
    soundingSegs.reserve(chart.soundings.size());
    for (const Sounding &s : chart.soundings)
    {
      const Vec2 p = frame.toWorld(s.pos);
      soundingSegs.push_back({p, p});
    }
    soundingIndex_.build(soundingSegs);
  }

  [[nodiscard]] double lineDistance(const Vec2 &p) const
  {
    Vec2 hit{};
    if (!lineIndex_.nearest(p, hit))
    {
      return std::numeric_limits<double>::infinity();
    }
    return std::sqrt(dist2(p, hit));
  }

  [[nodiscard]] double soundingDistance(const Vec2 &p) const
  {
    Vec2 hit{};
    if (!soundingIndex_.nearest(p, hit))
    {
      return std::numeric_limits<double>::infinity();
    }
    return std::sqrt(dist2(p, hit));
  }

  [[nodiscard]] bool siteInWater(const Point &gridPoint, const Vec2 &world, double radius) const
  {
    if (land_.covers(gridPoint))
    {
      return false;
    }
    const double tol = 1e-6 * radius;
    Vec2 hit{};
    if (barrierIndex_.nearest(world, hit) && dist2(world, hit) <= tol * tol)
    {
      return false;
    }
    return true;
  }

  [[nodiscard]] bool segmentInWater(const Vec2 &p, const Vec2 &q) const
  {
    if (land_.contains(frame_.gridX(q[0]), frame_.gridY(q[1])))
    {
      return false;
    }
    if (barrierIndex_.crossesAny(p, q))
    {
      return false;
    }
    const double len = std::sqrt(dist2(p, q));
    const double tol = 1e-6 * len;
    Vec2 hit{};
    if (barrierIndex_.nearest(q, hit) && dist2(q, hit) <= tol * tol)
    {
      return false;
    }
    return true;
  }

private:
  Frame frame_;
  LandQuery land_;
  SegmentIndex lineIndex_;
  SegmentIndex barrierIndex_;
  SegmentIndex soundingIndex_;
};

struct SiteSample
{
  bool inWater = false;
  double depth = 0.0;
  double value = 0.0;
  double slope = 0.0;
  double spacingM = 0.0;
};

[[nodiscard]] double medianOf(std::vector<double> &values)
{
  if (values.empty())
  {
    return 0.0;
  }
  const std::size_t mid = values.size() / 2;
  std::nth_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(mid), values.end());
  const double upper = values[mid];
  if (values.size() % 2 != 0)
  {
    return upper;
  }
  const double lower = *std::max_element(values.begin(), values.begin() + static_cast<std::ptrdiff_t>(mid));
  return 0.5 * (lower + upper);
}

[[nodiscard]] std::vector<double> computeSpacings(const TinField &tin, const Frame &frame)
{
  const std::size_t nv = tin.ct.mesh.vertices.size();
  std::vector<std::vector<double>> incident(nv);
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    const std::size_t ids[3] = {static_cast<std::size_t>(t.a), static_cast<std::size_t>(t.b),
                                static_cast<std::size_t>(t.c)};
    for (int k = 0; k < 3; ++k)
    {
      const std::size_t u = ids[k];
      const std::size_t v = ids[(k + 1) % 3];
      const double len =
          std::sqrt(dist2(frame.toWorld(tin.ct.mesh.vertices[u]), frame.toWorld(tin.ct.mesh.vertices[v])));
      incident[u].push_back(len);
      incident[v].push_back(len);
    }
  }
  std::vector<double> out(nv, 0.0);
  for (std::size_t i = 0; i < nv; ++i)
  {
    out[i] = medianOf(incident[i]);
  }
  return out;
}

[[nodiscard]] double depthRangeOf(const TinField &tin)
{
  if (tin.depth.empty())
  {
    return 0.0;
  }
  const auto mm = std::minmax_element(tin.depth.begin(), tin.depth.end());
  return *mm.second - *mm.first;
}

[[nodiscard]] std::map<PointKey, int> vertexIndexMap(const TinField &tin)
{
  std::map<PointKey, int> map;
  const std::vector<Point> &vertices = tin.ct.mesh.vertices;
  for (int i = 0; i < static_cast<int>(vertices.size()); ++i)
  {
    map.emplace(PointKey{vertices[static_cast<std::size_t>(i)].x, vertices[static_cast<std::size_t>(i)].y}, i);
  }
  return map;
}

struct SiteContext
{
  SiteContext(const TinField &tinIn, const SparseChart &chartIn, const Frame &frameIn)
      : tin(&tinIn), chart(&chartIn), sampler(tinIn), guard(tinIn, chartIn, frameIn),
        spacings(computeSpacings(tinIn, frameIn)), vertexAt(vertexIndexMap(tinIn)), frame(frameIn),
        depthRange(depthRangeOf(tinIn))
  {
  }

  const TinField *tin = nullptr;
  const SparseChart *chart = nullptr;
  SurfaceSampler sampler;
  WaterGuard guard;
  std::vector<double> spacings;
  std::map<PointKey, int> vertexAt;
  Frame frame;
  double depthRange = 0.0;
};

class SiteSampler
{
public:
  SiteSampler(const SiteContext &ctx, int face, const Vec2 &origin, bool checkWater)
      : ctx_(ctx), face_(face), origin_(origin), checkWater_(checkWater)
  {
  }

  [[nodiscard]] bool depthAt(double wx, double wy, double &depth) const
  {
    const Vec2 target{wx, wy};
    if (checkWater_ && !ctx_.guard.segmentInWater(origin_, target))
    {
      return false;
    }
    return ctx_.sampler.depthAt(ctx_.frame.gridX(wx), ctx_.frame.gridY(wy), face_, depth);
  }

  [[nodiscard]] bool four(double angle, double r, std::array<double, 4> &z) const
  {
    const double dx = r * std::cos(angle);
    const double dy = r * std::sin(angle);
    return depthAt(origin_[0] + dx, origin_[1] + dy, z[0]) && depthAt(origin_[0] - dx, origin_[1] - dy, z[1]) &&
           depthAt(origin_[0] + 2.0 * dx, origin_[1] + 2.0 * dy, z[2]) &&
           depthAt(origin_[0] - 2.0 * dx, origin_[1] - 2.0 * dy, z[3]);
  }

private:
  const SiteContext &ctx_;
  int face_ = -1;
  Vec2 origin_{};
  bool checkWater_ = false;
};

[[nodiscard]] double narrowPart(double z0, const std::array<double, 4> &z)
{
  const double h1 = 0.5 * (z[0] + z[1]) - z0;
  const double h2 = 0.5 * (z[2] + z[3]) - z0;
  return h1 - 0.25 * h2;
}

[[nodiscard]] double signedNarrowness(const std::array<double, kSoundingSpikeDirections> &parts, double zeroTol)
{
  bool allPositive = true;
  bool allNegative = true;
  double best = 0.0;
  double bestAbs = std::numeric_limits<double>::infinity();
  for (const double part : parts)
  {
    if (std::fabs(part) <= zeroTol)
    {
      allPositive = false;
      allNegative = false;
      continue;
    }
    if (part < 0.0)
    {
      allPositive = false;
    }
    if (part > 0.0)
    {
      allNegative = false;
    }
    if (std::fabs(part) < bestAbs)
    {
      bestAbs = std::fabs(part);
      best = part;
    }
  }
  return (allPositive || allNegative) ? best : 0.0;
}

struct DirectionSamples
{
  std::array<double, kSoundingSpikeDirections> parts{};
  double slope = 0.0;
};

[[nodiscard]] bool sampleDirections(const SiteSampler &sampler, double z0, double r, DirectionSamples &out)
{
  double slopeSum = 0.0;
  for (int k = 0; k < kSoundingSpikeDirections; ++k)
  {
    std::array<double, 4> z{};
    if (!sampler.four(k * 2.0 * kPi / kSoundingSpikeDirections, r, z))
    {
      return false;
    }
    out.parts[static_cast<std::size_t>(k)] = narrowPart(z0, z);
    const double grad = (z[0] - z[1]) / (2.0 * r);
    slopeSum += grad * grad;
  }
  out.slope = std::sqrt(slopeSum / kSoundingSpikeDirections);
  return true;
}

[[nodiscard]] SiteSample measureSite(const SiteContext &ctx, int vertex)
{
  SiteSample out;
  const Point &p = ctx.tin->ct.mesh.vertices[static_cast<std::size_t>(vertex)];
  const double r = ctx.spacings[static_cast<std::size_t>(vertex)];
  if (!(r > 0.0))
  {
    return out;
  }
  const Vec2 world = ctx.frame.toWorld(p);
  out.spacingM = r;
  out.depth = ctx.tin->depth[static_cast<std::size_t>(vertex)];
  if (!ctx.guard.siteInWater(p, world, r))
  {
    return out;
  }
  const bool checkWater = ctx.guard.lineDistance(world) <= 2.0 * r;
  const SiteSampler sampler(ctx, ctx.sampler.startFace(vertex), world, checkWater);
  DirectionSamples samples;
  if (!sampleDirections(sampler, out.depth, r, samples))
  {
    return out;
  }
  out.slope = samples.slope;
  const double verticalScale = std::max({std::fabs(out.depth), out.slope * r, ctx.depthRange});
  const double zeroTol = 64.0 * std::numeric_limits<double>::epsilon() * verticalScale;
  out.value = signedNarrowness(samples.parts, zeroTol);
  out.inWater = true;
  return out;
}

struct ControlSample
{
  double slope = 0.0;
  double value = 0.0;
  double spacingM = 0.0;
};

[[nodiscard]] std::vector<ControlSample> collectControls(const SiteContext &ctx, const std::set<PointKey> &chartNodes)
{
  std::vector<ControlSample> controls;
  const std::vector<Point> &vertices = ctx.tin->ct.mesh.vertices;
  for (int v = 0; v < static_cast<int>(vertices.size()); ++v)
  {
    const Point &p = vertices[static_cast<std::size_t>(v)];
    if (chartNodes.count(PointKey{p.x, p.y}) != 0)
    {
      continue;
    }
    const double r = ctx.spacings[static_cast<std::size_t>(v)];
    if (!(r > 0.0))
    {
      continue;
    }
    const Vec2 world = ctx.frame.toWorld(p);
    if (ctx.guard.lineDistance(world) <= r || ctx.guard.soundingDistance(world) <= r)
    {
      continue;
    }
    const SiteSample sample = measureSite(ctx, v);
    if (sample.inWater)
    {
      controls.push_back(ControlSample{sample.slope, std::fabs(sample.value), sample.spacingM});
    }
  }
  return controls;
}

[[nodiscard]] double quantile(std::vector<double> values, double q)
{
  if (values.empty())
  {
    return 0.0;
  }
  std::sort(values.begin(), values.end());
  if (values.size() == 1)
  {
    return values.front();
  }
  const double idx = q * static_cast<double>(values.size() - 1);
  const std::size_t lo = static_cast<std::size_t>(std::floor(idx));
  const std::size_t hi = std::min(lo + 1, values.size() - 1);
  const double frac = idx - static_cast<double>(lo);
  return values[lo] * (1.0 - frac) + values[hi] * frac;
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
    medianSlope_ = medianSlope();
    for (const ControlSample &s : samples_)
    {
      minSlope_ = std::min(minSlope_, s.slope);
      maxSlope_ = std::max(maxSlope_, s.slope);
    }
  }

  [[nodiscard]] int size() const { return static_cast<int>(samples_.size()); }

  [[nodiscard]] LimitResult limitFor(double slope, double numericFloor) const
  {
    LimitResult out;
    if (static_cast<int>(samples_.size()) < kMinControls)
    {
      return out;
    }
    const double reach = std::max(std::fabs(maxSlope_ - slope), std::fabs(minSlope_ - slope));
    double half = std::max(0.5 * slope, 0.25 * medianSlope_);
    std::vector<double> values = valuesInBand(slope, half);
    while (static_cast<int>(values.size()) < kMinControls && half < reach)
    {
      half = half > 0.0 ? half * 2.0 : std::max(reach, 1e-300);
      values = valuesInBand(slope, half);
    }
    if (static_cast<int>(values.size()) < kMinControls)
    {
      return out;
    }
    out.available = true;
    out.count = static_cast<int>(values.size());
    out.limit = std::max(quantile(values, kLimitQuantile), numericFloor);
    return out;
  }

private:
  [[nodiscard]] double medianSlope() const
  {
    std::vector<double> slopes;
    slopes.reserve(samples_.size());
    for (const ControlSample &s : samples_)
    {
      slopes.push_back(s.slope);
    }
    return medianOf(slopes);
  }

  [[nodiscard]] std::vector<double> valuesInBand(double slope, double halfWidth) const
  {
    std::vector<double> values;
    for (const ControlSample &s : samples_)
    {
      if (std::fabs(s.slope - slope) <= halfWidth)
      {
        values.push_back(s.value);
      }
    }
    return values;
  }

  std::vector<ControlSample> samples_;
  double medianSlope_ = 0.0;
  double minSlope_ = std::numeric_limits<double>::infinity();
  double maxSlope_ = 0.0;
};

void initTotals(SoundingSpikeResult &result)
{
  const std::array<SoundingSpikeClass, kSoundingSpikeClassCount> classes = {
      SoundingSpikeClass::Ordinary, SoundingSpikeClass::Bank, SoundingSpikeClass::Pit, SoundingSpikeClass::Unknown};
  for (int i = 0; i < kSoundingSpikeClassCount; ++i)
  {
    result.totals[static_cast<std::size_t>(i)].soundingClass = classes[static_cast<std::size_t>(i)];
  }
}

void addRecordTotal(SoundingSpikeResult &result, const SoundingSpikeRecord &record)
{
  SoundingSpikeClassTotal &total = result.totals[static_cast<std::size_t>(record.soundingClass)];
  ++total.soundings;
  if (record.judged)
  {
    ++total.judged;
    ++result.judged;
  }
  else
  {
    ++total.notJudged;
  }
  if (record.standingOut)
  {
    ++total.standingOut;
    ++result.standingOut;
  }
}

[[nodiscard]] SoundingSpikeRecord makeRecord(const Sounding &sounding, int index, SoundingSpikeClass soundingClass)
{
  SoundingSpikeRecord record;
  record.soundingIndex = index;
  record.pos = sounding.pos;
  record.chartDepth = sounding.depth;
  record.soundingClass = soundingClass;
  return record;
}

void judgeSounding(const SiteContext &ctx, const ControlPopulation &population, const SiteSample &sample,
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
  const LimitResult limit = population.limitFor(sample.slope, numericFloor);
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
}

[[nodiscard]] SoundingSpikeRecord measureSounding(const SiteContext &ctx, const ControlPopulation &population,
                                                  int index, SoundingSpikeClass soundingClass)
{
  const Sounding &sounding = ctx.chart->soundings[static_cast<std::size_t>(index)];
  SoundingSpikeRecord record = makeRecord(sounding, index, soundingClass);
  const auto it = ctx.vertexAt.find(PointKey{sounding.pos.x, sounding.pos.y});
  if (it == ctx.vertexAt.end())
  {
    record.reason = SoundingSpikeReason::NotOnSurface;
    return record;
  }
  const SiteSample sample = measureSite(ctx, it->second);
  judgeSounding(ctx, population, sample, record);
  return record;
}

} // namespace

const char *soundingSpikeClassName(SoundingSpikeClass soundingClass)
{
  switch (soundingClass)
  {
  case SoundingSpikeClass::Ordinary:
    return "ordinary";
  case SoundingSpikeClass::Bank:
    return "bank";
  case SoundingSpikeClass::Pit:
    return "pit";
  case SoundingSpikeClass::Unknown:
    return "unknown";
  }
  return "unknown";
}

const char *soundingSpikeReasonName(SoundingSpikeReason reason)
{
  switch (reason)
  {
  case SoundingSpikeReason::None:
    return "none";
  case SoundingSpikeReason::NotOnSurface:
    return "not_on_surface";
  case SoundingSpikeReason::LeavesWater:
    return "leaves_water";
  case SoundingSpikeReason::InsufficientControls:
    return "insufficient_controls";
  }
  return "none";
}

SoundingSpikeResult measureSoundingSpikes(const TinField &tin, const SparseChart &chart,
                                          const std::vector<SoundingSpikeClass> &classes)
{
  SoundingSpikeResult result;
  initTotals(result);
  if (tin.ct.mesh.vertices.empty() || tin.ct.mesh.triangles.empty())
  {
    return result;
  }
  const Frame frame = frameOf(chart);
  const SiteContext ctx(tin, chart, frame);
  const std::set<PointKey> chartNodes = chartNodeKeys(chart);
  const ControlPopulation population(collectControls(ctx, chartNodes));
  result.controlNodes = population.size();
  result.records.reserve(chart.soundings.size());
  for (int i = 0; i < static_cast<int>(chart.soundings.size()); ++i)
  {
    const SoundingSpikeClass cls = static_cast<std::size_t>(i) < classes.size() ? classes[static_cast<std::size_t>(i)]
                                                                                : SoundingSpikeClass::Unknown;
    const SoundingSpikeRecord record = measureSounding(ctx, population, i, cls);
    addRecordTotal(result, record);
    result.records.push_back(record);
  }
  return result;
}

} // namespace leadline
