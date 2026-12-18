#include "chart_curve.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <unordered_map>
#include <utility>
#include <vector>

#include "chart_quantizer.h"
#include "predicates.h"

namespace leadline
{

namespace
{

constexpr double kFlatness = 0.02;      // chordal tolerance, as a fraction of the local source step
constexpr int kMaxDepth = 3;            // at most 2^3 = 8 sub-segments (7 new vertices) per span
constexpr double kMinSubFraction = 0.5; // shortest new sub-segment, as a fraction of the local source step

using Key = std::pair<std::int64_t, std::int64_t>;
using W2 = std::array<double, 2>;

Key key(const Point &p) { return {p.x, p.y}; }

// --- chaining the unordered contour segments into lines --------------------------------------
struct Line
{
  std::size_t contour = 0;
  std::vector<Point> pts;
  bool closed = false;
};

using Adjacency = std::map<Key, std::vector<int>>;

Adjacency buildAdjacency(const Contour &c)
{
  Adjacency adj;
  for (int i = 0; i < static_cast<int>(c.segments.size()); ++i)
  {
    adj[key(c.segments[static_cast<std::size_t>(i)].a)].push_back(i);
    adj[key(c.segments[static_cast<std::size_t>(i)].b)].push_back(i);
  }
  return adj;
}

int nextUnused(const Adjacency &adj, const Key &k, const std::vector<char> &used)
{
  const auto it = adj.find(k);
  if (it == adj.end() || it->second.size() != 2)
  {
    return -1; // a line end or a branch point stops the walk
  }
  for (const int s : it->second)
  {
    if (used[static_cast<std::size_t>(s)] == 0)
    {
      return s;
    }
  }
  return -1;
}

struct ChainCtx
{
  const Contour &c;
  const Adjacency &adj;
  std::vector<char> &used;
  std::size_t contour;
};

Line walkFrom(ChainCtx &cx, const Key &start, int seg)
{
  Line line;
  line.contour = cx.contour;
  Key at = start;
  line.pts.push_back(Point{start.first, start.second});
  while (seg >= 0)
  {
    cx.used[static_cast<std::size_t>(seg)] = 1;
    const Segment &s = cx.c.segments[static_cast<std::size_t>(seg)];
    at = (key(s.a) == at) ? key(s.b) : key(s.a);
    if (at == start)
    {
      line.closed = true;
      break;
    }
    line.pts.push_back(Point{at.first, at.second});
    seg = nextUnused(cx.adj, at, cx.used);
  }
  return line;
}

void chainContour(const Contour &c, std::size_t contour, std::vector<Line> &out)
{
  const Adjacency adj = buildAdjacency(c);
  std::vector<char> used(c.segments.size(), 0);
  ChainCtx cx{c, adj, used, contour};
  for (int pass = 0; pass < 2; ++pass) // ends and branch points first, then the remaining cycles
  {
    for (const auto &[k, segs] : adj)
    {
      if ((pass == 0) == (segs.size() == 2))
      {
        continue;
      }
      for (const int s : segs)
      {
        if (used[static_cast<std::size_t>(s)] == 0)
        {
          out.push_back(walkFrom(cx, k, s));
        }
      }
    }
  }
}

// --- exact segment and point tests on the grid ------------------------------------------------
bool onSegment(const Point &p, const Point &a, const Point &b)
{
  return orient2d(a, b, p) == 0 && std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) &&
         std::min(a.y, b.y) <= p.y && p.y <= std::max(a.y, b.y);
}

// Same direction from the shared end e: collinear segments (e,p) and (e,q) overlap beyond e.
bool overlapFrom(const Point &e, const Point &p, const Point &q)
{
  const __int128 dx1 = p.x - e.x;
  const __int128 dy1 = p.y - e.y;
  const __int128 dx2 = q.x - e.x;
  const __int128 dy2 = q.y - e.y;
  return orient2d(e, p, q) == 0 && dx1 * dx2 + dy1 * dy2 > 0;
}

// Segments sharing the end e (other ends p and q) overlap along a common ray from e.
bool sharedEndOverlaps(const Point &e, const Point &p, const Point &q) { return overlapFrom(e, p, q); }

// Segments (p,q) and (r,t) that share an endpoint conflict only if they overlap beyond it.
bool sharedEndConflict(const Point &p, const Point &q, const Point &r, const Point &t)
{
  if (p == r)
  {
    return sharedEndOverlaps(p, q, t);
  }
  if (p == t)
  {
    return sharedEndOverlaps(p, q, r);
  }
  if (q == r)
  {
    return sharedEndOverlaps(q, p, t);
  }
  return sharedEndOverlaps(q, p, r); // q == t
}

// Segments (p,q) and (r,t) meet anywhere except at one shared endpoint where they part ways.
bool conflicts(const Point &p, const Point &q, const Point &r, const Point &t)
{
  if (segProperlyCross(p, q, r, t))
  {
    return true;
  }
  if (p == r || p == t || q == r || q == t)
  {
    return sharedEndConflict(p, q, r, t);
  }
  return onSegment(p, r, t) || onSegment(q, r, t) || onSegment(r, p, q) || onSegment(t, p, q);
}

// Even-odd point in polygon (closed ring, last vertex joins the first); boundary counts as inside.
bool insideOrOn(const std::vector<Point> &ring, const Point &s)
{
  bool in = false;
  const std::size_t n = ring.size();
  for (std::size_t i = 0, j = n - 1; i < n; j = i++)
  {
    const Point &u = ring[j];
    const Point &v = ring[i];
    if (onSegment(s, u, v))
    {
      return true;
    }
    if ((u.y > s.y) != (v.y > s.y))
    {
      const int o = orient2d(u, v, s);
      if ((v.y > u.y && o > 0) || (v.y < u.y && o < 0))
      {
        in = !in;
      }
    }
  }
  return in;
}

// --- spatial hash of obstacle segments and soundings on the grid --------------------------------
struct Obstacle
{
  Point a;
  Point b;
  bool alive = true;
};

struct Hash
{
  std::int64_t cell = 1;
  std::vector<Obstacle> segs;
  std::unordered_map<std::uint64_t, std::vector<int>> segCells;
  std::unordered_map<std::uint64_t, std::vector<Point>> sndCells;
  std::map<std::pair<Key, Key>, int> byChord;
};

std::uint64_t cellKey(std::int64_t i, std::int64_t j)
{
  return (static_cast<std::uint64_t>(i) << 32) ^ (static_cast<std::uint64_t>(j) & 0xffffffffULL);
}

std::int64_t cellOf(const Hash &h, std::int64_t v) { return v >= 0 ? v / h.cell : -((-v + h.cell - 1) / h.cell); }

std::pair<Key, Key> chordKey(const Point &a, const Point &b) { return std::minmax(key(a), key(b)); }

template <typename F> void forCells(const Hash &h, const Point &a, const Point &b, F f)
{
  for (std::int64_t i = cellOf(h, std::min(a.x, b.x)); i <= cellOf(h, std::max(a.x, b.x)); ++i)
  {
    for (std::int64_t j = cellOf(h, std::min(a.y, b.y)); j <= cellOf(h, std::max(a.y, b.y)); ++j)
    {
      f(cellKey(i, j));
    }
  }
}

int addObstacle(Hash &h, const Point &a, const Point &b)
{
  const int id = static_cast<int>(h.segs.size());
  h.segs.push_back(Obstacle{a, b, true});
  forCells(h, a, b, [&h, id](std::uint64_t k) { h.segCells[k].push_back(id); });
  return id;
}

bool hitsObstacle(const Hash &h, const Point &p, const Point &q)
{
  bool hit = false;
  forCells(h, p, q,
           [&](std::uint64_t k)
           {
             const auto it = h.segCells.find(k);
             for (std::size_t i = 0; !hit && it != h.segCells.end() && i < it->second.size(); ++i)
             {
               const Obstacle &o = h.segs[static_cast<std::size_t>(it->second[i])];
               hit = o.alive && conflicts(p, q, o.a, o.b);
             }
           });
  return hit;
}

bool soundingInLens(const Hash &h, const std::vector<Point> &ring)
{
  Point lo = ring.front();
  Point hi = ring.front();
  for (const Point &p : ring)
  {
    lo = Point{std::min(lo.x, p.x), std::min(lo.y, p.y)};
    hi = Point{std::max(hi.x, p.x), std::max(hi.y, p.y)};
  }
  bool found = false;
  forCells(h, lo, hi,
           [&](std::uint64_t k)
           {
             const auto it = h.sndCells.find(k);
             for (std::size_t i = 0; !found && it != h.sndCells.end() && i < it->second.size(); ++i)
             {
               found = insideOrOn(ring, it->second[i]);
             }
           });
  return found;
}

std::int64_t cellSize(const std::vector<Line> &lines)
{
  std::vector<std::int64_t> len;
  for (const Line &l : lines)
  {
    for (std::size_t i = 0; i + 1 < l.pts.size(); ++i)
    {
      len.push_back(std::max(std::llabs(l.pts[i + 1].x - l.pts[i].x), std::llabs(l.pts[i + 1].y - l.pts[i].y)));
    }
  }
  if (len.empty())
  {
    return 1;
  }
  std::nth_element(len.begin(), len.begin() + static_cast<std::ptrdiff_t>(len.size() / 2), len.end());
  return std::max<std::int64_t>(16, 2 * len[len.size() / 2]);
}

void hashChart(Hash &h, const SparseChart &chart)
{
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      h.byChord[chordKey(s.a, s.b)] = addObstacle(h, s.a, s.b);
    }
  }
  for (const LandArea &land : chart.land)
  {
    for (const Segment &s : land.boundary)
    {
      addObstacle(h, s.a, s.b);
    }
  }
  for (const Wall &w : chart.walls)
  {
    for (std::size_t i = 0; i + 1 < w.line.size(); ++i)
    {
      addObstacle(h, w.line[i], w.line[i + 1]);
    }
  }
  for (const Sounding &s : chart.soundings)
  {
    h.sndCells[cellKey(cellOf(h, s.pos.x), cellOf(h, s.pos.y))].push_back(s.pos);
  }
}

// --- curve geometry in world metres ---------------------------------------------------------------
W2 lerpAt(const W2 &a, const W2 &b, double ta, double tb, double u)
{
  const double w = (u - ta) / (tb - ta);
  return {a[0] + (b[0] - a[0]) * w, a[1] + (b[1] - a[1]) * w};
}

double wdist(const W2 &a, const W2 &b) { return std::hypot(a[0] - b[0], a[1] - b[1]); }

// Centripetal Catmull-Rom between p1 and p2 at s in [0,1] (Barry-Goldman pyramid, alpha = 0.5).
W2 catmullRom(const std::array<W2, 4> &p, double s)
{
  const double t1 = std::sqrt(std::max(wdist(p[0], p[1]), 1e-9));
  const double t2 = t1 + std::sqrt(std::max(wdist(p[1], p[2]), 1e-9));
  const double t3 = t2 + std::sqrt(std::max(wdist(p[2], p[3]), 1e-9));
  const double u = t1 + (t2 - t1) * s;
  const W2 a1 = lerpAt(p[0], p[1], 0.0, t1, u);
  const W2 a2 = lerpAt(p[1], p[2], t1, t2, u);
  const W2 a3 = lerpAt(p[2], p[3], t2, t3, u);
  return lerpAt(lerpAt(a1, a2, 0.0, t2, u), lerpAt(a2, a3, t1, t3, u), t1, t2, u);
}

double distSeg(const W2 &p, const W2 &a, const W2 &b)
{
  const double dx = b[0] - a[0];
  const double dy = b[1] - a[1];
  const double len2 = dx * dx + dy * dy;
  const double t = len2 == 0.0 ? 0.0 : std::clamp(((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / len2, 0.0, 1.0);
  return std::hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dy);
}

double segSegDist(const W2 &a, const W2 &b, const W2 &c, const W2 &d)
{
  return std::min({distSeg(a, c, d), distSeg(b, c, d), distSeg(c, a, b), distSeg(d, a, b)});
}

// --- one span ----------------------------------------------------------------------------------------
struct Ctx
{
  const Quantizer &q;
  Hash &h;
  std::vector<std::array<W2, 2>> quays;
  CurveSourceStats st;
  std::map<std::pair<Key, Key>, std::vector<Point>> replaced; // chord -> a, new points..., b
  bool chordControl = false;                                  // CurveOptions::chordControl
};

W2 world(const Ctx &cx, const Point &p) { return {cx.q.toWorldX(p.x), cx.q.toWorldY(p.y)}; }

const Point &at(const Line &l, int i)
{
  const int n = static_cast<int>(l.pts.size());
  return l.pts[static_cast<std::size_t>(((i % n) + n) % n)];
}

bool nearQuay(const Ctx &cx, const W2 &a, const W2 &b)
{
  const double span = wdist(a, b);
  return std::any_of(cx.quays.begin(), cx.quays.end(),
                     [&](const std::array<W2, 2> &qs) { return segSegDist(a, b, qs[0], qs[1]) < span; });
}

bool pathIsFree(const Ctx &cx, const std::vector<Point> &path)
{
  for (std::size_t i = 0; i + 1 < path.size(); ++i)
  {
    for (std::size_t j = i + 2; j + 1 < path.size(); ++j)
    {
      if (conflicts(path[i], path[i + 1], path[j], path[j + 1]))
      {
        return false; // the curve must not cross itself
      }
    }
    if (hitsObstacle(cx.h, path[i], path[i + 1]))
    {
      return false;
    }
  }
  return true;
}

void acceptPath(Ctx &cx, const std::vector<Point> &path)
{
  const auto chord = chordKey(path.front(), path.back());
  cx.h.segs[static_cast<std::size_t>(cx.h.byChord.at(chord))].alive = false;
  for (std::size_t i = 0; i + 1 < path.size(); ++i)
  {
    addObstacle(cx.h, path[i], path[i + 1]);
  }
  cx.replaced[chord] = path;
  ++cx.st.curved;
  cx.st.pointsAdded += static_cast<int>(path.size()) - 2;
}

// Median length of the five source spans centred on span i (clamped to the line when open).
double localStep(const Ctx &cx, const Line &l, int i)
{
  const int n = static_cast<int>(l.pts.size());
  std::vector<double> len;
  for (int k = i - 2; k <= i + 2; ++k)
  {
    const int j = l.closed ? k : std::clamp(k, 0, n - 2);
    len.push_back(wdist(world(cx, at(l, j)), world(cx, at(l, j + 1))));
  }
  std::nth_element(len.begin(), len.begin() + 2, len.end());
  return len[2];
}

// Adaptive flattening (as vector graphics flattens a curve to a flatness tolerance): split the parameter
// interval [s0,s1] at its middle only while the curve there departs from the sub-chord by more than
// `tol`, and only while both halves stay at least `minSub` long (the density guard). Points go where the
// curve bends; a nearly straight span gets none.
struct Flatten
{
  const std::array<W2, 4> &w;
  double tol;
  double minSub;
  std::vector<double> params; // interior parameters, ascending
  bool capped = false;
};

void flatten(Flatten &f, double s0, double s1, int depth)
{
  const W2 a = catmullRom(f.w, s0);
  const W2 b = catmullRom(f.w, s1);
  const double sm = 0.5 * (s0 + s1);
  const W2 m = catmullRom(f.w, sm);
  if (distSeg(m, a, b) <= f.tol || depth >= kMaxDepth)
  {
    return;
  }
  if (wdist(a, m) < f.minSub || wdist(m, b) < f.minSub)
  {
    f.capped = true;
    return;
  }
  flatten(f, s0, sm, depth + 1);
  f.params.push_back(sm);
  flatten(f, sm, s1, depth + 1);
}

// The span as a grid path a, new vertices..., b; just {a, b} when the curve stays within tolerance.
std::vector<Point> curvePoints(Ctx &cx, const Line &l, int i, const std::array<W2, 4> &w)
{
  const double step = localStep(cx, l, i);
  Flatten f{w, kFlatness * step, kMinSubFraction * step, {}, false};
  flatten(f, 0.0, 1.0, 0);
  if (f.capped)
  {
    ++cx.st.densityCapped;
  }
  const Point &b = at(l, i + 1);
  std::vector<Point> out{at(l, i)};
  for (const double sp : f.params)
  {
    const W2 c = cx.chordControl ? W2{w[1][0] + sp * (w[2][0] - w[1][0]), w[1][1] + sp * (w[2][1] - w[1][1])}
                                 : catmullRom(w, sp);
    const Point g = cx.q.toGrid(c[0], c[1]);
    if (g != out.back() && g != b)
    {
      out.push_back(g);
    }
  }
  out.push_back(b);
  return out;
}

// The path may replace its span: it touches no other chart line (its own chord excluded).
bool pathReplacesChord(Ctx &cx, const std::vector<Point> &path)
{
  Obstacle &chord = cx.h.segs[static_cast<std::size_t>(cx.h.byChord.at(chordKey(path.front(), path.back())))];
  chord.alive = false; // the span's own chord is what the curve replaces
  const bool free = pathIsFree(cx, path);
  chord.alive = true;
  return free;
}

void curveSpan(Ctx &cx, const Line &l, int i)
{
  const std::array<W2, 4> w = {world(cx, at(l, i - 1)), world(cx, at(l, i)), world(cx, at(l, i + 1)),
                               world(cx, at(l, i + 2))};
  if (nearQuay(cx, w[1], w[2]))
  {
    ++cx.st.nearQuay;
    return;
  }
  const std::vector<Point> path = curvePoints(cx, l, i, w);
  if (path.size() <= 2)
  {
    ++cx.st.flat;
    return;
  }
  if (!pathReplacesChord(cx, path))
  {
    ++cx.st.conflict;
  }
  else if (soundingInLens(cx.h, path))
  {
    ++cx.st.sounding;
  }
  else
  {
    acceptPath(cx, path);
  }
}

void curveLine(Ctx &cx, const Line &l)
{
  const int n = static_cast<int>(l.pts.size());
  const int spans = l.closed ? n : n - 1;
  cx.st.spans += spans;
  cx.st.sourceVertices += n;
  if (n < (l.closed ? 3 : 4))
  {
    cx.st.endSpan += spans;
    return;
  }
  const int first = l.closed ? 0 : 1;
  const int last = l.closed ? n : n - 2;
  cx.st.endSpan += spans - (last - first);
  for (int i = first; i < last; ++i)
  {
    curveSpan(cx, l, i);
  }
}

// --- rebuilding the chart ---------------------------------------------------------------------------
std::vector<Segment> rebuild(const std::vector<Segment> &segs, const Ctx &cx)
{
  std::vector<Segment> out;
  out.reserve(segs.size());
  for (const Segment &s : segs)
  {
    const auto it = cx.replaced.find(chordKey(s.a, s.b));
    if (it == cx.replaced.end())
    {
      out.push_back(s);
      continue;
    }
    std::vector<Point> path = it->second;
    if (path.front() != s.a)
    {
      std::reverse(path.begin(), path.end());
    }
    for (std::size_t i = 0; i + 1 < path.size(); ++i)
    {
      out.push_back(Segment{path[i], path[i + 1]});
    }
  }
  return out;
}

std::vector<std::array<W2, 2>> quaySegments(const SparseChart &chart, const Quantizer &q)
{
  std::vector<std::array<W2, 2>> out;
  for (const Wall &w : chart.walls)
  {
    for (std::size_t i = 0; w.type == WallType::Quay && i + 1 < w.line.size(); ++i)
    {
      out.push_back({W2{q.toWorldX(w.line[i].x), q.toWorldY(w.line[i].y)},
                     W2{q.toWorldX(w.line[i + 1].x), q.toWorldY(w.line[i + 1].y)}});
    }
  }
  return out;
}

std::vector<Line> positiveLevelLines(const SparseChart &chart)
{
  std::vector<Line> lines;
  for (std::size_t c = 0; c < chart.contours.size(); ++c)
  {
    if (chart.contours[c].level > 0.0)
    {
      chainContour(chart.contours[c], c, lines);
    }
  }
  return lines;
}

} // namespace

SparseChart curveSourceIsobaths(const SparseChart &chart, CurveSourceStats *stats, const CurveOptions &options)
{
  const std::vector<Line> lines = positiveLevelLines(chart);
  const Quantizer q = quantizerFromChart(chart);
  Hash h;
  h.cell = cellSize(lines);
  hashChart(h, chart);
  Ctx cx{q, h, quaySegments(chart, q), {}, {}, options.chordControl};
  for (const Line &l : lines)
  {
    curveLine(cx, l);
  }
  SparseChart out = chart;
  for (Contour &c : out.contours)
  {
    c.segments = rebuild(c.segments, cx);
  }
  for (DeparePolygon &d : out.depare)
  {
    d.boundary = rebuild(d.boundary, cx);
  }
  if (stats != nullptr)
  {
    *stats = cx.st;
  }
  return out;
}

} // namespace leadline
