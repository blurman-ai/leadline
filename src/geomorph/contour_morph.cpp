#include "geomorph/contour_morph.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <utility>

#include "geomorph/strip_frame.h"

namespace leadline
{

namespace
{

using Vec2 = std::array<double, 2>;
using Key = std::pair<std::int64_t, std::int64_t>;

constexpr double kMmPerM = 1000.0;

Point toMm(const Point &p, const Quantizer &q)
{
  return Point{std::llround(q.toWorldX(p.x) * kMmPerM), std::llround(q.toWorldY(p.y) * kMmPerM)};
}

ContourLine lineToMm(const ContourLine &line, const Quantizer &q)
{
  ContourLine out{line.level, {}, line.closed};
  for (const Point &p : line.pts)
  {
    out.pts.push_back(toMm(p, q));
  }
  return out;
}

std::vector<ContourLine> levelLinesMm(const ContourGraph &g, double level, const Quantizer &q)
{
  std::vector<ContourLine> out;
  for (const ContourLine &line : g.lines)
  {
    if (line.level == level)
    {
      out.push_back(lineToMm(line, q));
    }
  }
  return out;
}

Key keyOf(const Vec2 &p) { return {std::llround(p[0]), std::llround(p[1])}; }
Vec2 pointD(const Point &p) { return {static_cast<double>(p.x), static_cast<double>(p.y)}; }
double dist(const Vec2 &a, const Vec2 &b) { return std::hypot(a[0] - b[0], a[1] - b[1]); }

struct TargetHit
{
  int line = -1;
  double arc = 0.0;
  double distance = std::numeric_limits<double>::max();
};

struct SegScan
{
  Vec2 p{};
  Vec2 a{};
  Vec2 b{};
  double baseArc = 0.0;
  int lineIdx = -1;
};

void scanSeg(const SegScan &in, TargetHit &best)
{
  const double ex = in.b[0] - in.a[0];
  const double ey = in.b[1] - in.a[1];
  const double len2 = ex * ex + ey * ey;
  const double u =
      len2 > 0.0 ? std::clamp(((in.p[0] - in.a[0]) * ex + (in.p[1] - in.a[1]) * ey) / len2, 0.0, 1.0) : 0.0;
  const Vec2 q{in.a[0] + u * ex, in.a[1] + u * ey};
  if (dist(in.p, q) < best.distance)
  {
    best = TargetHit{in.lineIdx, in.baseArc + std::sqrt(len2) * u, dist(in.p, q)};
  }
}

TargetHit locateTarget(const std::vector<ContourLine> &target, const Vec2 &p)
{
  TargetHit best;
  for (std::size_t li = 0; li < target.size(); ++li)
  {
    const ContourLine &line = target[li];
    double arc = 0.0;
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t k = 0; k < nseg; ++k)
    {
      const Vec2 a = pointD(line.pts[k]);
      const Vec2 b = pointD(line.pts[(k + 1) % line.pts.size()]);
      scanSeg(SegScan{p, a, b, arc, static_cast<int>(li)}, best);
      arc += dist(a, b);
    }
  }
  return best;
}

struct Anchor
{
  bool valid = false;
  bool direct = false;
  Vec2 morph{};
  int targetLine = -1;
  double targetArc = 0.0;
};

std::map<Key, int> sourceIndex(const ContourLine &line)
{
  std::map<Key, int> out;
  for (std::size_t i = 0; i < line.pts.size(); ++i)
  {
    out.emplace(Key{line.pts[i].x, line.pts[i].y}, static_cast<int>(i));
  }
  return out;
}

int corrIndex(const Corr &c, CorrMethod method, int ordered, int count, const std::map<Key, int> &byKey)
{
  if (method != CorrMethod::Mutual)
  {
    return ordered < count ? ordered : -1;
  }
  const auto it = byKey.find(keyOf(c.from));
  return it == byKey.end() ? -1 : it->second;
}

void setAnchor(Anchor &a, const Corr &c, const TargetHit &hit, double fraction)
{
  a.valid = true;
  a.direct = true;
  a.morph = {(1.0 - fraction) * c.from[0] + fraction * c.to[0], (1.0 - fraction) * c.from[1] + fraction * c.to[1]};
  a.targetLine = hit.line;
  a.targetArc = hit.arc;
}

std::vector<Anchor> anchorsFor(const ContourLine &source, const std::vector<ContourLine> &target, CorrMethod method,
                               double fraction)
{
  const std::vector<Corr> cs = correspondByLines({source}, target, method);
  std::vector<Anchor> out(source.pts.size());
  const std::map<Key, int> byKey = sourceIndex(source);
  for (std::size_t ordered = 0; ordered < cs.size(); ++ordered)
  {
    const int idx = corrIndex(cs[ordered], method, static_cast<int>(ordered), static_cast<int>(out.size()), byKey);
    if (!cs[ordered].valid || idx < 0)
    {
      continue;
    }
    const TargetHit hit = locateTarget(target, cs[ordered].to);
    if (hit.line >= 0)
    {
      setAnchor(out[static_cast<std::size_t>(idx)], cs[ordered], hit, fraction);
    }
  }
  return out;
}

int scanSide(const std::vector<Anchor> &a, int at, int dir, bool closed)
{
  const int n = static_cast<int>(a.size());
  for (int step = 1; step < n; ++step)
  {
    const int raw = at + dir * step;
    if (!closed && (raw < 0 || raw >= n))
    {
      return -1;
    }
    const int j = (raw % n + n) % n;
    if (a[static_cast<std::size_t>(j)].valid)
    {
      return j;
    }
  }
  return -1;
}

int cyclicDistance(int a, int b, int n)
{
  const int d = (b - a + n) % n;
  return d == 0 ? n : d;
}

Anchor interpolatedAnchor(const Anchor &pa, const Anchor &pb, double u)
{
  Anchor m;
  m.valid = true;
  m.morph = {(1.0 - u) * pa.morph[0] + u * pb.morph[0], (1.0 - u) * pa.morph[1] + u * pb.morph[1]};
  m.targetLine = pa.targetLine == pb.targetLine ? pa.targetLine : -1;
  m.targetArc = (1.0 - u) * pa.targetArc + u * pb.targetArc;
  return m;
}

void fillMissing(const ContourLine &line, std::vector<Anchor> &a, int &interpolated)
{
  const int n = static_cast<int>(a.size());
  for (int i = 0; i < n; ++i)
  {
    const int lo = a[static_cast<std::size_t>(i)].valid ? -1 : scanSide(a, i, -1, line.closed);
    const int hi = a[static_cast<std::size_t>(i)].valid ? -1 : scanSide(a, i, 1, line.closed);
    if (lo < 0 || hi < 0 || lo == hi)
    {
      continue;
    }
    const int span = line.closed ? cyclicDistance(lo, hi, n) : hi - lo;
    const int at = line.closed ? cyclicDistance(lo, i, n) : i - lo;
    if (at > 0 && at < span)
    {
      a[static_cast<std::size_t>(i)] = interpolatedAnchor(
          a[static_cast<std::size_t>(lo)], a[static_cast<std::size_t>(hi)], static_cast<double>(at) / span);
      ++interpolated;
    }
  }
}

bool connectable(const Anchor &a, const Anchor &b)
{
  return a.valid && b.valid && a.targetLine >= 0 && a.targetLine == b.targetLine;
}

double polylineLengthM(const std::vector<Vec2> &pts, bool closed)
{
  double length = 0.0;
  const std::size_t nseg = pts.size() - 1 + (closed ? 1 : 0);
  for (std::size_t i = 0; i < nseg; ++i)
  {
    length += dist(pts[i], pts[(i + 1) % pts.size()]);
  }
  return length;
}

struct RunInfo
{
  std::vector<Vec2> pts;
  bool closed = false;
  int sourceLine = -1;
  int anchors = 0;
  int interpolated = 0;
  int breaks = 0;
};

void appendRun(MorphResult &out, const RunInfo &info)
{
  if (info.pts.size() < 2)
  {
    return;
  }
  MorphLine line;
  line.pts = info.pts;
  line.closed = info.closed;
  line.sourceLine = info.sourceLine;
  line.anchors = info.anchors;
  line.interpolated = info.interpolated;
  line.branchBreaks = info.breaks;
  for (Vec2 &p : line.pts)
  {
    p[0] /= kMmPerM;
    p[1] /= kMmPerM;
  }
  line.lengthM = polylineLengthM(line.pts, line.closed);
  out.stats.lengthM += line.lengthM;
  out.lines.push_back(line);
}

int countBreaks(const std::vector<Anchor> &a)
{
  int breaks = 0;
  for (std::size_t i = 0; i + 1 < a.size(); ++i)
  {
    if (a[i].valid && a[i + 1].valid && !connectable(a[i], a[i + 1]))
    {
      ++breaks;
    }
  }
  return breaks;
}

void pushRunPoint(RunInfo &run, const Anchor &cur)
{
  run.pts.push_back(cur.morph);
  run.anchors += cur.direct ? 1 : 0;
  run.interpolated += cur.direct ? 0 : 1;
}

struct RunBuilder
{
  MorphResult &out;
  int sourceLine = -1;
  RunInfo run;

  explicit RunBuilder(MorphResult &result, int lineIdx) : out(result), sourceLine(lineIdx) { run.sourceLine = lineIdx; }

  void flush()
  {
    appendRun(out, run);
    run = RunInfo{};
    run.sourceLine = sourceLine;
  }

  void push(const Anchor &cur) { pushRunPoint(run, cur); }
};

void emitOpen(const std::vector<Anchor> &a, MorphResult &out, int sourceLine)
{
  out.stats.branchBreaks += countBreaks(a);
  RunBuilder builder(out, sourceLine);
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    if (!a[i].valid)
    {
      builder.flush();
      continue;
    }
    if (!builder.run.pts.empty() && !connectable(a[i - 1], a[i]))
    {
      builder.flush();
    }
    builder.push(a[i]);
  }
  builder.flush();
}

int firstValid(const std::vector<Anchor> &a)
{
  const auto it = std::find_if(a.begin(), a.end(), [](const Anchor &cur) { return cur.valid; });
  return it == a.end() ? -1 : static_cast<int>(std::distance(a.begin(), it));
}

int firstClosedBreak(const std::vector<Anchor> &a)
{
  const int n = static_cast<int>(a.size());
  for (int i = 0; i < n; ++i)
  {
    const Anchor &next = a[static_cast<std::size_t>((i + 1) % n)];
    if (!a[static_cast<std::size_t>(i)].valid || !next.valid || !connectable(a[static_cast<std::size_t>(i)], next))
    {
      return i;
    }
  }
  return -1;
}

void emitClosedRing(const std::vector<Anchor> &a, MorphResult &out, int sourceLine)
{
  RunInfo run;
  run.closed = true;
  run.sourceLine = sourceLine;
  for (const Anchor &cur : a)
  {
    pushRunPoint(run, cur);
  }
  appendRun(out, run);
}

void emitRuns(const ContourLine &source, const std::vector<Anchor> &a, MorphResult &out, int sourceLine)
{
  if (!source.closed || a.empty())
  {
    emitOpen(a, out, sourceLine);
    return;
  }
  if (firstValid(a) < 0)
  {
    return;
  }
  const int breakAt = firstClosedBreak(a);
  if (breakAt < 0)
  {
    emitClosedRing(a, out, sourceLine);
    return;
  }
  ++out.stats.branchBreaks;
  std::vector<Anchor> rotated;
  for (std::size_t k = 1; k <= a.size(); ++k)
  {
    rotated.push_back(a[static_cast<std::size_t>((breakAt + static_cast<int>(k)) % a.size())]);
  }
  emitOpen(rotated, out, sourceLine);
}

MorphResult emptyResult(CorrMethod method, double fraction)
{
  MorphResult out;
  out.method = method;
  out.fraction = fraction;
  return out;
}

struct MorphBuild
{
  const std::vector<ContourLine> &target;
  double fraction = 0.5;
  CorrMethod method = CorrMethod::Nearest;
};

void buildOneLine(const ContourLine &line, const MorphBuild &build, int lineIdx, MorphResult &out)
{
  std::vector<Anchor> anchors = anchorsFor(line, build.target, build.method, build.fraction);
  int interpolated = 0;
  out.stats.sourceVertices += static_cast<int>(anchors.size());
  for (const Anchor &a : anchors)
  {
    out.stats.anchored += a.valid ? 1 : 0;
  }
  fillMissing(line, anchors, interpolated);
  out.stats.interpolated += interpolated;
  emitRuns(line, anchors, out, lineIdx);
}

enum class SoundingSide : std::uint8_t
{
  Exact,
  LineDeeper,
  LineShallower
};

SoundingSide sideOf(double depth, double target)
{
  if (depth < target)
  {
    return SoundingSide::LineDeeper;
  }
  return depth > target ? SoundingSide::LineShallower : SoundingSide::Exact;
}

struct StripSounding
{
  Vec2 pos{};
  StripFrame frame;
  SoundingSide side = SoundingSide::Exact;
  double depth = 0.0;
};

struct FusionFrame
{
  const SegmentIndex &shallow;
  const SegmentIndex &deep;
  const SoundingFusionParams &params;
};

std::vector<StripSounding> collectStripSoundings(const SparseChart &chart, const FusionFrame &fusion,
                                                 SoundingFusionStats &stats)
{
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  std::vector<StripSounding> out;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const Vec2 p{quant.toWorldX(s.pos.x), quant.toWorldY(s.pos.y)};
    const StripFrame frame = stripFrameAt(fusion.shallow, fusion.deep, p);
    if (!frame.inside(-1.0))
    {
      continue;
    }
    const SoundingSide side = sideOf(s.depth, fusion.params.targetLevel);
    ++stats.insideSoundings;
    stats.shallowEvidence += side == SoundingSide::LineDeeper ? 1 : 0;
    stats.deepEvidence += side == SoundingSide::LineShallower ? 1 : 0;
    out.push_back(StripSounding{p, frame, side, s.depth});
  }
  return out;
}

struct FusionWork
{
  const FusionFrame &fusion;
  const std::vector<StripSounding> &soundings;
  SoundingFusionStats &stats;
  double shiftSum = 0.0;
};

struct ShiftBounds
{
  double lower = -std::numeric_limits<double>::infinity();
  double upper = std::numeric_limits<double>::infinity();
  double lowerWeight = 0.0;
  double upperWeight = 0.0;
  int lowerCount = 0;
  int upperCount = 0;
  std::vector<std::pair<double, double>> targetSamples;

  [[nodiscard]] bool constrained() const { return lowerCount + upperCount > 0; }
  [[nodiscard]] bool conflicted() const { return lower > upper; }
  [[nodiscard]] bool hasTarget() const { return !targetSamples.empty(); }

  void addLower(double shift, double weight)
  {
    ++lowerCount;
    lowerWeight += weight;
    lower = std::max(lower, shift);
  }

  void addUpper(double shift, double weight)
  {
    ++upperCount;
    upperWeight += weight;
    upper = std::min(upper, shift);
  }

  void addTarget(double crossM, double weight) { targetSamples.push_back({crossM, weight}); }

  [[nodiscard]] double targetCrossM() const
  {
    std::vector<std::pair<double, double>> ordered = targetSamples;
    std::sort(ordered.begin(), ordered.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
    double total = 0.0;
    for (const auto &[cross, weight] : ordered)
    {
      total += weight;
    }
    double acc = 0.0;
    for (const auto &[cross, weight] : ordered)
    {
      acc += weight;
      if (acc >= 0.5 * total)
      {
        return cross;
      }
    }
    return ordered.empty() ? 0.0 : ordered.back().first;
  }

  void dropWeakerSide()
  {
    if (lowerWeight >= upperWeight)
    {
      upper = std::numeric_limits<double>::infinity();
    }
    else
    {
      lower = -std::numeric_limits<double>::infinity();
    }
  }
};

[[nodiscard]] bool compatibleFrames(const Vec2 &p, const StripFrame &vertexFrame, const StripSounding &s,
                                    const SoundingFusionParams &params)
{
  const double vx = s.pos[0] - p[0];
  const double vy = s.pos[1] - p[1];
  const double geometricDelta = vx * vertexFrame.axis[0] + vy * vertexFrame.axis[1];
  const double frameDelta = s.frame.crossM - vertexFrame.crossM;
  const double tolerance = 0.1 * std::min(vertexFrame.widthM, s.frame.widthM) + params.clearanceM;
  return s.frame.widthM > 0.0 && std::abs(frameDelta - geometricDelta) <= tolerance;
}

void addSoundingEvidence(ShiftBounds &out, const Vec2 &p, const StripFrame &vertexFrame, const StripSounding &s,
                         const FusionWork &work)
{
  const double d = dist(p, s.pos);
  const double influence = std::max(work.fusion.params.influenceM, 0.5 * vertexFrame.widthM);
  const bool separated = work.fusion.shallow.crossesAny(p, s.pos) || work.fusion.deep.crossesAny(p, s.pos);
  if (d > influence || separated || !compatibleFrames(p, vertexFrame, s, work.fusion.params))
  {
    return;
  }
  const double taper = (1.0 - d / influence) * (1.0 - d / influence);
  const double weight = taper / (d + 1.0);
  const double depthGradient = (work.fusion.params.deepLevel - work.fusion.params.shallowLevel) / s.frame.widthM;
  const double implied = s.frame.crossM + (work.fusion.params.targetLevel - s.depth) / depthGradient;
  out.addTarget(std::clamp(implied, 0.0, s.frame.widthM), weight);
  if (s.side == SoundingSide::LineDeeper)
  {
    out.addLower(s.frame.crossM + work.fusion.params.clearanceM - vertexFrame.crossM, weight);
  }
  else if (s.side == SoundingSide::LineShallower)
  {
    out.addUpper(s.frame.crossM - work.fusion.params.clearanceM - vertexFrame.crossM, weight);
  }
}

ShiftBounds boundsForVertex(const Vec2 &p, const StripFrame &vertexFrame, const FusionWork &work)
{
  ShiftBounds out;
  for (const StripSounding &s : work.soundings)
  {
    addSoundingEvidence(out, p, vertexFrame, s, work);
  }
  return out;
}

double clampToBounds(double shift, const ShiftBounds &bounds) { return std::clamp(shift, bounds.lower, bounds.upper); }

double smoothedShiftAt(const std::vector<double> &shifts, int at, bool closed)
{
  const int n = static_cast<int>(shifts.size());
  if (n == 1)
  {
    return shifts[0];
  }
  if (closed)
  {
    const int prev = (at + n - 1) % n;
    const int next = (at + 1) % n;
    return 0.5 * shifts[static_cast<std::size_t>(at)] +
           0.25 * (shifts[static_cast<std::size_t>(prev)] + shifts[static_cast<std::size_t>(next)]);
  }
  if (at == 0)
  {
    return 0.5 * (shifts[0] + shifts[1]);
  }
  if (at + 1 == n)
  {
    return 0.5 * (shifts[static_cast<std::size_t>(n - 1)] + shifts[static_cast<std::size_t>(n - 2)]);
  }
  return 0.5 * shifts[static_cast<std::size_t>(at)] +
         0.25 * (shifts[static_cast<std::size_t>(at - 1)] + shifts[static_cast<std::size_t>(at + 1)]);
}

void smoothShifts(std::vector<double> &shifts, const std::vector<ShiftBounds> &bounds, bool closed, int passes)
{
  for (int pass = 0; pass < passes; ++pass)
  {
    const std::vector<double> before = shifts;
    for (std::size_t i = 0; i < shifts.size(); ++i)
    {
      shifts[i] = clampToBounds(smoothedShiftAt(before, static_cast<int>(i), closed), bounds[i]);
    }
  }
}

std::vector<double> lineShiftPlan(const MorphLine &line, const std::vector<StripFrame> &frames, FusionWork &work)
{
  std::vector<ShiftBounds> bounds(line.pts.size());
  std::vector<double> shifts(line.pts.size(), 0.0);
  for (std::size_t i = 0; i < line.pts.size(); ++i)
  {
    if (!frames[i].inside(-1.0))
    {
      continue;
    }
    bounds[i] = boundsForVertex(line.pts[i], frames[i], work);
    if (bounds[i].conflicted())
    {
      ++work.stats.conflictedVertices;
      bounds[i].dropWeakerSide();
    }
    work.stats.constrainedVertices += bounds[i].constrained() || bounds[i].hasTarget() ? 1 : 0;
    const double desired = bounds[i].hasTarget() ? bounds[i].targetCrossM() - frames[i].crossM : 0.0;
    shifts[i] = clampToBounds(desired, bounds[i]);
  }
  smoothShifts(shifts, bounds, line.closed, work.fusion.params.smoothPasses);
  return shifts;
}

void applyLineShifts(MorphLine &line, const std::vector<StripFrame> &frames, const std::vector<double> &shifts,
                     FusionWork &work)
{
  for (std::size_t i = 0; i < line.pts.size(); ++i)
  {
    const double shift = shifts[i];
    if (shift == 0.0)
    {
      continue;
    }
    line.pts[i][0] += frames[i].axis[0] * shift;
    line.pts[i][1] += frames[i].axis[1] * shift;
    ++work.stats.shiftedVertices;
    work.shiftSum += std::abs(shift);
    work.stats.maxShiftM = std::max(work.stats.maxShiftM, std::abs(shift));
  }
  line.lengthM = polylineLengthM(line.pts, line.closed);
}

void deformOneLine(MorphLine &line, FusionWork &work)
{
  std::vector<StripFrame> frames;
  frames.reserve(line.pts.size());
  for (const Vec2 &p : line.pts)
  {
    frames.push_back(stripFrameAt(work.fusion.shallow, work.fusion.deep, p));
  }
  const std::vector<double> shifts = lineShiftPlan(line, frames, work);
  applyLineShifts(line, frames, shifts, work);
}

template <typename F> void forEachMorphSegment(const MorphResult &morph, F &&visit)
{
  for (const MorphLine &line : morph.lines)
  {
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t i = 0; i < nseg; ++i)
    {
      visit(line.pts[i], line.pts[(i + 1) % line.pts.size()]);
    }
  }
}

std::vector<std::pair<Vec2, Vec2>> morphPairs(const MorphResult &morph)
{
  std::vector<std::pair<Vec2, Vec2>> out;
  forEachMorphSegment(morph, [&out](const Vec2 &a, const Vec2 &b) { out.push_back({a, b}); });
  return out;
}

int countViolations(const std::vector<StripSounding> &soundings, const SegmentIndex &shallow, const SegmentIndex &deep,
                    const MorphResult &morph)
{
  SegmentIndex lineIdx;
  lineIdx.build(morphPairs(morph));
  int violations = 0;
  for (const StripSounding &s : soundings)
  {
    if (s.side == SoundingSide::Exact)
    {
      continue;
    }
    Vec2 onLine{};
    if (!lineIdx.nearest(s.pos, onLine))
    {
      continue;
    }
    const StripFrame lineFrame = stripFrameAt(shallow, deep, onLine);
    const bool shallowViolated = s.side == SoundingSide::LineDeeper && lineFrame.crossM <= s.frame.crossM;
    const bool deepViolated = s.side == SoundingSide::LineShallower && lineFrame.crossM >= s.frame.crossM;
    violations += shallowViolated || deepViolated ? 1 : 0;
  }
  return violations;
}

void recomputeMorphLength(MorphResult &morph)
{
  morph.stats.lengthM = 0.0;
  for (MorphLine &line : morph.lines)
  {
    morph.stats.lengthM += line.lengthM;
  }
}

} // namespace

MorphResult buildMorphLines(const SparseChart &chart, double l1, double l2, double fraction, CorrMethod method)
{
  MorphResult out = emptyResult(method, fraction);
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const ContourGraph g = buildContourGraph(chart);
  const std::vector<ContourLine> source = levelLinesMm(g, l1, quant);
  const std::vector<ContourLine> target = levelLinesMm(g, l2, quant);
  if (source.empty() || target.empty() || fraction < 0.0 || fraction > 1.0)
  {
    return out;
  }
  for (std::size_t li = 0; li < source.size(); ++li)
  {
    buildOneLine(source[li], MorphBuild{target, fraction, method}, static_cast<int>(li), out);
  }
  int constructed = 0;
  for (const MorphLine &line : out.lines)
  {
    constructed += static_cast<int>(line.pts.size());
  }
  out.stats.dropped = out.stats.sourceVertices - constructed;
  return out;
}

FusedMorphResult fuseMorphWithSoundings(const SparseChart &chart, const MorphResult &backbone,
                                        const SoundingFusionParams &params)
{
  FusedMorphResult out;
  out.morph = backbone;
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const SegmentIndex shallow = indexWorldSegments(worldLevelSegments(chart, params.shallowLevel, quant));
  const SegmentIndex deep = indexWorldSegments(worldLevelSegments(chart, params.deepLevel, quant));
  if (shallow.empty() || deep.empty() || out.morph.lines.empty() || params.influenceM <= 0.0)
  {
    return out;
  }
  const FusionFrame frame{shallow, deep, params};
  const std::vector<StripSounding> soundings = collectStripSoundings(chart, frame, out.fusion);
  out.fusion.violationsBefore = countViolations(soundings, shallow, deep, out.morph);
  FusionWork work{frame, soundings, out.fusion};
  for (MorphLine &line : out.morph.lines)
  {
    deformOneLine(line, work);
  }
  out.fusion.meanAbsShiftM = out.fusion.shiftedVertices > 0 ? work.shiftSum / out.fusion.shiftedVertices : 0.0;
  recomputeMorphLength(out.morph);
  out.fusion.violationsAfter = countViolations(soundings, shallow, deep, out.morph);
  return out;
}

std::vector<Segment> morphSegments(const MorphResult &morph, const Quantizer &quant)
{
  std::vector<Segment> out;
  forEachMorphSegment(morph, [&out, &quant](const Vec2 &a, const Vec2 &b)
                      { out.push_back(Segment{quant.toGrid(a[0], a[1]), quant.toGrid(b[0], b[1])}); });
  return out;
}

double contourLinesLengthM(const std::vector<ContourLine> &lines, const Quantizer &quant)
{
  double total = 0.0;
  for (const ContourLine &line : lines)
  {
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t i = 0; i < nseg; ++i)
    {
      const Point &a = line.pts[i];
      const Point &b = line.pts[(i + 1) % line.pts.size()];
      total += std::hypot(quant.toWorldX(b.x) - quant.toWorldX(a.x), quant.toWorldY(b.y) - quant.toWorldY(a.y));
    }
  }
  return total;
}

} // namespace leadline
