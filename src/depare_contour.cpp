#include "depare_contour.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numeric>
#include <tuple>
#include <utility>

#include "predicates.h"

namespace leadline
{

namespace
{

using Endpoint = std::pair<std::int64_t, std::int64_t>;
using EdgeKey = std::pair<Endpoint, Endpoint>;

EdgeKey edgeKey(const Segment &s)
{
  const Endpoint a{s.a.x, s.a.y};
  const Endpoint b{s.b.x, s.b.y};
  return a <= b ? EdgeKey{a, b} : EdgeKey{b, a};
}

struct EdgeUse
{
  std::size_t polygon = 0;
  double zmin = 0.0;
  double zmax = 0.0;
};

using EdgeUses = std::map<EdgeKey, std::vector<EdgeUse>>;

EdgeUses collectEdgeUses(const std::vector<DeparePolygon> &depare)
{
  EdgeUses uses;
  for (std::size_t i = 0; i < depare.size(); ++i)
  {
    for (const Segment &s : depare[i].boundary)
    {
      if (s.a != s.b)
      {
        uses[edgeKey(s)].push_back(EdgeUse{i, depare[i].zmin, depare[i].zmax});
      }
    }
  }
  return uses;
}

struct Candidate
{
  Segment segment;
  double level = 0.0;
  std::array<EdgeUse, 2> uses;
};

bool rangeMeeting(const std::vector<EdgeUse> &uses, double &level)
{
  if (uses.size() != 2 || uses[0].polygon == uses[1].polygon)
  {
    return false;
  }
  if (uses[0].zmin == uses[0].zmax || uses[1].zmin == uses[1].zmax)
  {
    return false;
  }
  for (const double candidate : {uses[0].zmax, uses[1].zmax})
  {
    const bool directional = (uses[0].zmax == candidate && uses[1].zmin == candidate) ||
                             (uses[0].zmin == candidate && uses[1].zmax == candidate);
    if (directional)
    {
      level = candidate;
      return true;
    }
  }
  return false;
}

std::vector<Candidate> candidateEdges(const EdgeUses &edgeUses)
{
  std::vector<Candidate> out;
  for (const auto &[key, uses] : edgeUses)
  {
    double level = 0.0;
    if (!rangeMeeting(uses, level))
    {
      continue;
    }
    const Segment segment{Point{key.first.first, key.first.second}, Point{key.second.first, key.second.second}};
    out.push_back(Candidate{segment, level, {uses[0], uses[1]}});
  }
  return out;
}

struct FrameBox
{
  std::int64_t minX = 0;
  std::int64_t minY = 0;
  std::int64_t maxX = 0;
  std::int64_t maxY = 0;
  bool valid = false;
};

void growFrame(FrameBox &box, const Point &p)
{
  if (!box.valid)
  {
    box = FrameBox{p.x, p.y, p.x, p.y, true};
    return;
  }
  box.minX = std::min(box.minX, p.x);
  box.minY = std::min(box.minY, p.y);
  box.maxX = std::max(box.maxX, p.x);
  box.maxY = std::max(box.maxY, p.y);
}

void growSegments(FrameBox &box, const std::vector<Segment> &segments)
{
  for (const Segment &s : segments)
  {
    growFrame(box, s.a);
    growFrame(box, s.b);
  }
}

FrameBox featureFrameBox(const SparseChart &chart)
{
  FrameBox box;
  for (const DeparePolygon &d : chart.depare)
    growSegments(box, d.boundary);
  for (const LandArea &l : chart.land)
    growSegments(box, l.boundary);
  for (const Wall &w : chart.walls)
    for (const Point &p : w.line)
      growFrame(box, p);
  for (const Sounding &s : chart.soundings)
    growFrame(box, s.pos);
  return box;
}

// Real ingest anchors the chart frame to the DEPCNT box when contours exist; cross-band DEPARE geometry may
// continue outside it. Without contours the format has no separate neatline, so the feature box is the frame.
FrameBox chartFrameBox(const SparseChart &chart)
{
  FrameBox contours;
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      if (!s.restored)
      {
        growFrame(contours, s.a);
        growFrame(contours, s.b);
      }
  if (contours.valid && contours.minX < contours.maxX && contours.minY < contours.maxY)
  {
    return contours;
  }
  return featureFrameBox(chart);
}

bool insideFrame(const Point &p, const FrameBox &box)
{
  return p.x >= box.minX && p.x <= box.maxX && p.y >= box.minY && p.y <= box.maxY;
}

bool onChartFrame(const Segment &s, const FrameBox &box)
{
  if (!box.valid)
  {
    return false;
  }
  if (!insideFrame(s.a, box) || !insideFrame(s.b, box))
  {
    return true;
  }
  const bool vertical = s.a.x == s.b.x && (s.a.x == box.minX || s.a.x == box.maxX);
  const bool horizontal = s.a.y == s.b.y && (s.a.y == box.minY || s.a.y == box.maxY);
  return vertical || horizontal;
}

struct LatticeSpan
{
  std::int64_t dx = 0;
  std::int64_t dy = 0;
  __int128 c = 0;
  std::int64_t t0 = 0;
  std::int64_t t1 = 0;
};

bool latticeSpan(const Segment &s, LatticeSpan &out)
{
  std::int64_t dx = s.b.x - s.a.x;
  std::int64_t dy = s.b.y - s.a.y;
  const std::int64_t g = std::gcd(dx < 0 ? -dx : dx, dy < 0 ? -dy : dy);
  if (g == 0)
  {
    return false;
  }
  dx /= g;
  dy /= g;
  if (dx < 0 || (dx == 0 && dy < 0))
  {
    dx = -dx;
    dy = -dy;
  }
  const std::int64_t ta = dx != 0 ? s.a.x : s.a.y;
  const std::int64_t tb = dx != 0 ? s.b.x : s.b.y;
  out = LatticeSpan{dx, dy, static_cast<__int128>(dx) * s.a.y - static_cast<__int128>(dy) * s.a.x, std::min(ta, tb),
                    std::max(ta, tb)};
  return true;
}

using LineKey = std::tuple<std::int64_t, std::int64_t, __int128>;
// Charted isobaths of any level: where the chart draws a line, that line speaks, not the area border.
using ChartedCoverage = std::map<LineKey, std::vector<LatticeSpan>>;

LineKey lineKey(const LatticeSpan &span) { return {span.dx, span.dy, span.c}; }

void addCoverage(ChartedCoverage &coverage, const Segment &segment)
{
  LatticeSpan span;
  if (latticeSpan(segment, span))
  {
    coverage[lineKey(span)].push_back(span);
  }
}

ChartedCoverage collectCoverage(const SparseChart &chart)
{
  ChartedCoverage coverage;
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      addCoverage(coverage, s);
  return coverage;
}

void emitInterval(std::vector<LatticeSpan> &out, const LatticeSpan &base, std::int64_t t0, std::int64_t t1)
{
  if (t0 < t1)
  {
    LatticeSpan piece = base;
    piece.t0 = t0;
    piece.t1 = t1;
    out.push_back(piece);
  }
}

std::vector<LatticeSpan> subtractCoverage(const LatticeSpan &base, std::vector<LatticeSpan> cover)
{
  std::sort(cover.begin(), cover.end(),
            [](const LatticeSpan &a, const LatticeSpan &b) { return a.t0 != b.t0 ? a.t0 < b.t0 : a.t1 < b.t1; });
  std::vector<LatticeSpan> out;
  std::int64_t cursor = base.t0;
  for (const LatticeSpan &c : cover)
  {
    const std::int64_t lo = std::max(c.t0, base.t0);
    const std::int64_t hi = std::min(c.t1, base.t1);
    if (lo < hi)
    {
      emitInterval(out, base, cursor, lo);
      cursor = std::max(cursor, hi);
    }
  }
  emitInterval(out, base, cursor, base.t1);
  return out;
}

std::vector<LatticeSpan> uncoveredSpans(const Segment &segment, const ChartedCoverage &coverage)
{
  LatticeSpan base;
  if (!latticeSpan(segment, base))
  {
    return {};
  }
  const auto lineIt = coverage.find(lineKey(base));
  return lineIt == coverage.end() ? std::vector<LatticeSpan>{base} : subtractCoverage(base, lineIt->second);
}

Point pointOnLine(const LatticeSpan &span, std::int64_t t)
{
  if (span.dx != 0)
  {
    const __int128 y = (span.c + static_cast<__int128>(span.dy) * t) / span.dx;
    return Point{t, static_cast<std::int64_t>(y)};
  }
  const __int128 x = -span.c / span.dy;
  return Point{static_cast<std::int64_t>(x), t};
}

Segment segmentFromSpan(const LatticeSpan &span)
{
  Segment out{pointOnLine(span, span.t0), pointOnLine(span, span.t1)};
  out.restored = true;
  return out;
}

bool onSegmentExact(const Point &p, const Segment &s)
{
  if (orient2d(s.a, s.b, p) != 0)
  {
    return false;
  }
  return p.x >= std::min(s.a.x, s.b.x) && p.x <= std::max(s.a.x, s.b.x) && p.y >= std::min(s.a.y, s.b.y) &&
         p.y <= std::max(s.a.y, s.b.y);
}

bool rayCrossesRight(const Point &p, const Segment &s)
{
  if ((s.a.y > p.y) == (s.b.y > p.y))
  {
    return false;
  }
  const std::int64_t dx = s.b.x - s.a.x;
  const std::int64_t dy = s.b.y - s.a.y;
  const __int128 num = static_cast<__int128>(p.y - s.a.y) * dx - static_cast<__int128>(p.x - s.a.x) * dy;
  return dy > 0 ? num > 0 : num < 0;
}

bool insideBoundary(const std::vector<Segment> &boundary, const Point &p)
{
  bool inside = false;
  for (const Segment &s : boundary)
  {
    if (onSegmentExact(p, s))
    {
      return true;
    }
    inside = rayCrossesRight(p, s) ? !inside : inside;
  }
  return inside;
}

using Vec2 = std::array<double, 2>;

Vec2 worldPoint(const SparseChart &chart, const Point &p)
{
  return {static_cast<double>(p.x) / chart.scaleX, static_cast<double>(p.y) / chart.scaleY};
}

double distanceToSegmentM(const SparseChart &chart, const Point &p, const Segment &s)
{
  const Vec2 a = worldPoint(chart, s.a);
  const Vec2 b = worldPoint(chart, s.b);
  const Vec2 q = worldPoint(chart, p);
  const double vx = b[0] - a[0];
  const double vy = b[1] - a[1];
  const double len2 = vx * vx + vy * vy;
  double t = 0.0;
  if (len2 > 0.0)
  {
    t = std::clamp(((q[0] - a[0]) * vx + (q[1] - a[1]) * vy) / len2, 0.0, 1.0);
  }
  return std::hypot(q[0] - (a[0] + t * vx), q[1] - (a[1] + t * vy));
}

double segmentLengthM(const SparseChart &chart, const Segment &s)
{
  const Vec2 a = worldPoint(chart, s.a);
  const Vec2 b = worldPoint(chart, s.b);
  return std::hypot(b[0] - a[0], b[1] - a[1]);
}

std::vector<double> referenceLengths(const SparseChart &chart)
{
  std::vector<double> lengths;
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      if (!s.restored)
      {
        lengths.push_back(segmentLengthM(chart, s));
      }
  if (!lengths.empty())
  {
    return lengths;
  }
  for (const DeparePolygon &d : chart.depare)
    for (const Segment &s : d.boundary)
      lengths.push_back(segmentLengthM(chart, s));
  return lengths;
}

double corridorWidthM(const SparseChart &chart)
{
  std::vector<double> lengths = referenceLengths(chart);
  std::sort(lengths.begin(), lengths.end());
  const double median = lengths.empty() ? 0.0 : lengths[lengths.size() / 2];
  const double gridStep = std::max(1.0 / chart.scaleX, 1.0 / chart.scaleY);
  return median > 0.0 ? median : gridStep;
}

bool wrongSideDepth(const EdgeUse &use, double level, double depth)
{
  const bool shallowSide = use.zmax == level && use.zmin < level;
  const bool deepSide = use.zmin == level && use.zmax > level;
  return (shallowSide && depth > level) || (deepSide && depth < level);
}

bool contradictingUse(const SparseChart &chart, const Candidate &candidate, const Sounding &sounding,
                      const Segment &piece)
{
  for (const EdgeUse &use : candidate.uses)
  {
    if (insideBoundary(chart.depare[use.polygon].boundary, sounding.pos) &&
        wrongSideDepth(use, candidate.level, sounding.depth))
    {
      return true;
    }
  }
  return onSegmentExact(sounding.pos, piece) && sounding.depth != candidate.level;
}

const Sounding *contradictionFor(const SparseChart &chart, const Candidate &candidate, const Segment &piece,
                                 double corridorM)
{
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic || distanceToSegmentM(chart, s.pos, piece) > corridorM)
    {
      continue;
    }
    if (contradictingUse(chart, candidate, s, piece))
    {
      return &s;
    }
  }
  return nullptr;
}

bool sharedEdge(const std::vector<EdgeUse> &uses) { return uses.size() == 2 && uses[0].polygon != uses[1].polygon; }

// Depth-area borders lying on one exact line, by that line.
struct BorderPiece
{
  LatticeSpan span;
  bool meets = false;
  double level = 0.0;
};

using BordersByLine = std::map<LineKey, std::vector<BorderPiece>>;

BordersByLine bordersByLine(const EdgeUses &uses)
{
  BordersByLine out;
  for (const auto &[key, use] : uses)
  {
    BorderPiece piece;
    const Segment s{Point{key.first.first, key.first.second}, Point{key.second.first, key.second.second}};
    if (sharedEdge(use) && latticeSpan(s, piece.span))
    {
      piece.meets = rangeMeeting(use, piece.level);
      out[lineKey(piece.span)].push_back(piece);
    }
  }
  return out;
}

bool sameEvidence(const BorderPiece &a, const BorderPiece &b)
{
  return a.meets == b.meets && (!a.meets || a.level == b.level);
}

// Where two source cells join, one straight cut runs through areas of every depth. Its pieces say different things
// (another level, or ranges that do not meet), and a real isobath cannot: such a run is a seam, not depth evidence.
void noteSeamRun(const std::vector<BorderPiece> &run, ChartedCoverage &seams)
{
  const bool uniform =
      std::all_of(run.begin(), run.end(), [&run](const BorderPiece &p) { return sameEvidence(p, run.front()); });
  if (!uniform)
  {
    for (const BorderPiece &p : run)
      seams[lineKey(p.span)].push_back(p.span);
  }
}

ChartedCoverage collectSeams(const EdgeUses &uses)
{
  ChartedCoverage seams;
  for (auto &[line, pieces] : bordersByLine(uses))
  {
    std::vector<BorderPiece> sorted = pieces;
    std::sort(sorted.begin(), sorted.end(),
              [](const BorderPiece &a, const BorderPiece &b) { return a.span.t0 < b.span.t0; });
    std::vector<BorderPiece> run;
    for (const BorderPiece &p : sorted)
    {
      if (!run.empty() && run.back().span.t1 != p.span.t0)
      {
        noteSeamRun(run, seams);
        run.clear();
      }
      run.push_back(p);
    }
    noteSeamRun(run, seams);
  }
  return seams;
}

struct RestorationContext
{
  const SparseChart &chart;
  const ChartedCoverage &coverage;
  const ChartedCoverage &seams;
  FrameBox frame;
  double corridorM = 0.0;
};

using PiecesByLevel = std::map<double, std::vector<Segment>>;

void restoreCandidate(const Candidate &candidate, const RestorationContext &ctx, DepareRestoration &out,
                      PiecesByLevel &pieces)
{
  if (onChartFrame(candidate.segment, ctx.frame) || uncoveredSpans(candidate.segment, ctx.seams).empty())
  {
    ++out.frameEdges;
    return;
  }
  const std::vector<LatticeSpan> spans = uncoveredSpans(candidate.segment, ctx.coverage);
  out.chartedEdges += spans.empty() ? 1 : 0;
  for (const LatticeSpan &span : spans)
  {
    const Segment piece = segmentFromSpan(span);
    if (const Sounding *s = contradictionFor(ctx.chart, candidate, piece, ctx.corridorM))
    {
      out.rejections.push_back(RestoredIsobathRejection{piece.a, piece.b, candidate.level, *s});
    }
    else
    {
      pieces[candidate.level].push_back(piece);
    }
  }
}

std::vector<Contour> contoursByLevel(PiecesByLevel &pieces)
{
  std::vector<Contour> out;
  out.reserve(pieces.size());
  for (auto &[level, segments] : pieces)
  {
    out.push_back(Contour{level, std::move(segments)});
  }
  return out;
}

} // namespace

DepareRestoration restoreDepareIsobaths(const SparseChart &chart)
{
  DepareRestoration out;
  const ChartedCoverage coverage = collectCoverage(chart);
  const EdgeUses uses = collectEdgeUses(chart.depare);
  const ChartedCoverage seams = collectSeams(uses);
  RestorationContext ctx{chart, coverage, seams, chartFrameBox(chart), corridorWidthM(chart)};
  PiecesByLevel pieces;
  for (const Candidate &candidate : candidateEdges(uses))
  {
    restoreCandidate(candidate, ctx, out, pieces);
  }
  out.contours = contoursByLevel(pieces);
  return out;
}

void appendRestored(Contour &contour, const std::vector<Segment> &segments)
{
  contour.segments.insert(contour.segments.end(), segments.begin(), segments.end());
}

SparseChart mergeRestoredIsobaths(const SparseChart &chart, const DepareRestoration &restoration)
{
  SparseChart out = chart;
  for (const Contour &restored : restoration.contours)
  {
    const auto it = std::find_if(out.contours.begin(), out.contours.end(),
                                 [&restored](const Contour &c) { return c.level == restored.level; });
    if (it == out.contours.end())
    {
      out.contours.push_back(restored);
    }
    else
    {
      appendRestored(*it, restored.segments);
    }
  }
  return out;
}

SparseChart withRestoredIsobaths(const SparseChart &chart)
{
  return mergeRestoredIsobaths(chart, restoreDepareIsobaths(chart));
}

} // namespace leadline
