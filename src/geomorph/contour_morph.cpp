#include "geomorph/contour_morph.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <utility>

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
  const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
  for (std::size_t i = 0; i < nseg; ++i)
  {
    line.lengthM += dist(line.pts[i], line.pts[(i + 1) % line.pts.size()]);
  }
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

std::vector<Segment> morphSegments(const MorphResult &morph, const Quantizer &quant)
{
  std::vector<Segment> out;
  for (const MorphLine &line : morph.lines)
  {
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t i = 0; i < nseg; ++i)
    {
      const Vec2 &a = line.pts[i];
      const Vec2 &b = line.pts[(i + 1) % line.pts.size()];
      out.push_back(Segment{quant.toGrid(a[0], a[1]), quant.toGrid(b[0], b[1])});
    }
  }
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
