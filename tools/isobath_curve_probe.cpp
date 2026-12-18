// #231 step 1: would a source isobath be better rebuilt between its vertices by a curve than by straight
// segments? Measured inside one chart, so both forms face the same generalization:
//   1. vertex decimation — keep every k-th vertex, rebuild each span as a straight segment and as a
//      centripetal Catmull-Rom curve (Barry & Goldman 1988; Yuksel, Schaefer & Keyser 2011, CAD 43(7)),
//      measure the distance of the dropped original vertices to each; binned by the turn at the span ends;
//   2. turn angles at the source vertices, polyline vs the densified curve;
//   3. spans whose curve crosses another chart line (any contour, land, wall) while the straight span does not.
// Lab measurement only: floating geometry, nothing feeds the pipeline. Usage: isobath_curve_probe a.chart ...
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "chart.h"
#include "chart_quantizer.h"
#include "chart_reader.h"

using namespace leadline;

namespace
{

using V2 = std::array<double, 2>;
constexpr double kPi = 3.14159265358979323846;
constexpr int kCurveSub = 16;   // sub-segments per curved span
constexpr double kCell = 250.0; // spatial hash cell (m)

struct Line
{
  double level = 0.0;
  std::vector<V2> pts;
  bool closed = false;
};

using Key = std::pair<std::int64_t, std::int64_t>;

Key key(const Point &p) { return {p.x, p.y}; }

V2 world(const Quantizer &q, const Point &p) { return {q.toWorldX(p.x), q.toWorldY(p.y)}; }

double dist(const V2 &a, const V2 &b) { return std::hypot(a[0] - b[0], a[1] - b[1]); }

double distSeg(const V2 &p, const V2 &a, const V2 &b)
{
  const double dx = b[0] - a[0];
  const double dy = b[1] - a[1];
  const double len2 = dx * dx + dy * dy;
  const double t = len2 == 0.0 ? 0.0 : std::clamp(((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / len2, 0.0, 1.0);
  return std::hypot(p[0] - a[0] - t * dx, p[1] - a[1] - t * dy);
}

double distPoly(const V2 &p, const std::vector<V2> &poly)
{
  double best = 1e300;
  for (std::size_t i = 0; i + 1 < poly.size(); ++i)
  {
    best = std::min(best, distSeg(p, poly[i], poly[i + 1]));
  }
  return best;
}

// Turn angle (degrees, 0 = straight on) at b on the path a -> b -> c.
double turnDeg(const V2 &a, const V2 &b, const V2 &c)
{
  const double h1 = std::atan2(b[1] - a[1], b[0] - a[0]);
  const double h2 = std::atan2(c[1] - b[1], c[0] - b[0]);
  double d = std::fabs(h2 - h1);
  if (d > kPi)
  {
    d = 2.0 * kPi - d;
  }
  return d * 180.0 / kPi;
}

V2 lerpAt(const V2 &a, const V2 &b, double ta, double tb, double u)
{
  const double w = (u - ta) / (tb - ta);
  return {a[0] + (b[0] - a[0]) * w, a[1] + (b[1] - a[1]) * w};
}

// Centripetal Catmull-Rom between p1 and p2 at s in [0,1] (Barry-Goldman pyramid, alpha = 0.5).
V2 catmullRom(const std::array<V2, 4> &p, double s)
{
  const double t0 = 0.0;
  const double t1 = t0 + std::sqrt(std::max(dist(p[0], p[1]), 1e-9));
  const double t2 = t1 + std::sqrt(std::max(dist(p[1], p[2]), 1e-9));
  const double t3 = t2 + std::sqrt(std::max(dist(p[2], p[3]), 1e-9));
  const double u = t1 + (t2 - t1) * s;
  const V2 a1 = lerpAt(p[0], p[1], t0, t1, u);
  const V2 a2 = lerpAt(p[1], p[2], t1, t2, u);
  const V2 a3 = lerpAt(p[2], p[3], t2, t3, u);
  return lerpAt(lerpAt(a1, a2, t0, t2, u), lerpAt(a2, a3, t1, t3, u), t1, t2, u);
}

std::vector<V2> curveSpan(const std::array<V2, 4> &p)
{
  std::vector<V2> out;
  out.reserve(kCurveSub + 1);
  for (int i = 0; i <= kCurveSub; ++i)
  {
    out.push_back(catmullRom(p, static_cast<double>(i) / kCurveSub));
  }
  return out;
}

// --- chaining the unordered contour segments into lines ----------------------------------------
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

Line walkFrom(const Contour &c, const Adjacency &adj, const Quantizer &q, Key start, int seg, std::vector<char> &used)
{
  Line line;
  line.level = c.level;
  Key at = start;
  line.pts.push_back(world(q, Point{start.first, start.second}));
  while (seg >= 0)
  {
    used[static_cast<std::size_t>(seg)] = 1;
    const Segment &s = c.segments[static_cast<std::size_t>(seg)];
    at = (key(s.a) == at) ? key(s.b) : key(s.a);
    if (at == start)
    {
      line.closed = true;
      break;
    }
    line.pts.push_back(world(q, Point{at.first, at.second}));
    seg = nextUnused(adj, at, used);
  }
  return line;
}

void chainContour(const Contour &c, const Quantizer &q, std::vector<Line> &out)
{
  const Adjacency adj = buildAdjacency(c);
  std::vector<char> used(c.segments.size(), 0);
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
          out.push_back(walkFrom(c, adj, q, k, s, used));
        }
      }
    }
  }
}

// --- statistics ----------------------------------------------------------------------------------
struct Sample
{
  double straight;
  double curve;
};

struct Stats
{
  std::vector<Sample> s;
  Sample worst{0.0, 0.0};
  V2 worstAt{0.0, 0.0};
  double worstLevel = 0.0;
};

double pct(std::vector<double> v, double f)
{
  if (v.empty())
  {
    return 0.0;
  }
  std::sort(v.begin(), v.end());
  return v[static_cast<std::size_t>(f * static_cast<double>(v.size() - 1))];
}

double mean(const std::vector<double> &v)
{
  double sum = 0.0;
  for (const double x : v)
  {
    sum += x;
  }
  return v.empty() ? 0.0 : sum / static_cast<double>(v.size());
}

void printStats(const char *chart, const std::string &tag, const Stats &st)
{
  std::vector<double> a;
  std::vector<double> b;
  int worse = 0;
  for (const Sample &x : st.s)
  {
    a.push_back(x.straight);
    b.push_back(x.curve);
    worse += x.curve > x.straight ? 1 : 0;
  }
  std::printf("DECIM %s %s n=%zu straight=%.2f/%.2f/%.2f curve=%.2f/%.2f/%.2f curve_worse=%.3f "
              "worst_curve=%.1f(straight %.1f) at=(%.1f,%.1f) level=%g\n",
              chart, tag.c_str(), st.s.size(), mean(a), pct(a, 0.9), pct(a, 1.0), mean(b), pct(b, 0.9), pct(b, 1.0),
              st.s.empty() ? 0.0 : static_cast<double>(worse) / static_cast<double>(st.s.size()), st.worst.curve,
              st.worst.straight, st.worstAt[0], st.worstAt[1], st.worstLevel);
}

void addSample(Stats &st, const Sample &x, const V2 &at, double level)
{
  st.s.push_back(x);
  if (x.curve > st.worst.curve)
  {
    st.worst = x;
    st.worstAt = at;
    st.worstLevel = level;
  }
}

// --- 1. vertex decimation -----------------------------------------------------------------------
int turnBin(double deg) { return deg < 30.0 ? 0 : deg < 60.0 ? 1 : deg < 90.0 ? 2 : 3; }

const std::array<const char *, 4> kBinName = {"turn<30", "turn30-60", "turn60-90", "turn>=90"};

struct DecimCtx
{
  std::map<int, Stats> byK;
  std::map<std::pair<int, int>, Stats> byKBin;
};

// Kept vertex j of a decimated line (cyclic for a closed line).
const V2 &kept(const Line &l, const std::vector<int> &idx, int j)
{
  const int n = static_cast<int>(idx.size());
  return l.pts[static_cast<std::size_t>(idx[static_cast<std::size_t>(((j % n) + n) % n)])];
}

void decimateSpan(const Line &l, const std::vector<int> &idx, int j, int k, DecimCtx &ctx)
{
  const std::array<V2, 4> p = {kept(l, idx, j - 1), kept(l, idx, j), kept(l, idx, j + 1), kept(l, idx, j + 2)};
  const std::vector<V2> curve = curveSpan(p);
  const double endTurn = std::max(turnDeg(p[0], p[1], p[2]), turnDeg(p[1], p[2], p[3]));
  const int a = idx[static_cast<std::size_t>(j)];
  const int n = static_cast<int>(l.pts.size());
  for (int d = 1; d < k; ++d)
  {
    const V2 &v = l.pts[static_cast<std::size_t>((a + d) % n)];
    const Sample x{distSeg(v, p[1], p[2]), distPoly(v, curve)};
    addSample(ctx.byK[k], x, v, l.level);
    addSample(ctx.byKBin[{k, turnBin(endTurn)}], x, v, l.level);
  }
}

void decimateLine(const Line &l, int k, DecimCtx &ctx)
{
  const int n = static_cast<int>(l.pts.size());
  if (l.closed && n % k != 0)
  {
    return; // keep the cyclic spacing exact: every span drops k-1 vertices
  }
  std::vector<int> idx;
  for (int i = 0; i < n; i += k)
  {
    idx.push_back(i);
  }
  const int m = static_cast<int>(idx.size());
  if (m < 4)
  {
    return;
  }
  const int first = l.closed ? 0 : 1;
  const int last = l.closed ? m : m - 2; // open line: interior spans only (both neighbours kept)
  for (int j = first; j < last; ++j)
  {
    decimateSpan(l, idx, j, k, ctx);
  }
}

// --- 2. turn angles at the source vertices --------------------------------------------------------
struct TurnCtx
{
  std::vector<double> polyline;      // turn at each source vertex, straight segments
  std::vector<double> curveVertex;   // turn at each source vertex, densified curve
  std::vector<double> curveAnywhere; // largest turn at any vertex of the densified curve around it
  V2 worstAt{0.0, 0.0};              // source vertex with the largest curve turn
  double worstLevel = 0.0;
  double worstStep = 0.0; // shorter of its two source segments (m)
};

const V2 &at(const Line &l, int i)
{
  const int n = static_cast<int>(l.pts.size());
  return l.pts[static_cast<std::size_t>(((i % n) + n) % n)];
}

std::vector<V2> fullSpan(const Line &l, int i)
{
  return curveSpan({at(l, i - 1), at(l, i), at(l, i + 1), at(l, i + 2)});
}

double maxInnerTurn(const std::vector<V2> &c)
{
  double m = 0.0;
  for (std::size_t i = 1; i + 1 < c.size(); ++i)
  {
    m = std::max(m, turnDeg(c[i - 1], c[i], c[i + 1]));
  }
  return m;
}

void turnsOfLine(const Line &l, TurnCtx &ctx)
{
  const int n = static_cast<int>(l.pts.size());
  if (n < 4)
  {
    return;
  }
  const int first = l.closed ? 0 : 2;
  const int last = l.closed ? n : n - 2;
  for (int i = first; i < last; ++i)
  {
    const std::vector<V2> before = fullSpan(l, i - 1);
    const std::vector<V2> after = fullSpan(l, i);
    ctx.polyline.push_back(turnDeg(at(l, i - 1), at(l, i), at(l, i + 1)));
    const double v = turnDeg(before[before.size() - 2], at(l, i), after[1]);
    ctx.curveVertex.push_back(v);
    const double w = std::max({v, maxInnerTurn(before), maxInnerTurn(after)});
    if (ctx.curveAnywhere.empty() || w > *std::max_element(ctx.curveAnywhere.begin(), ctx.curveAnywhere.end()))
    {
      ctx.worstAt = at(l, i);
      ctx.worstLevel = l.level;
      ctx.worstStep = std::min(dist(at(l, i - 1), at(l, i)), dist(at(l, i), at(l, i + 1)));
    }
    ctx.curveAnywhere.push_back(w);
  }
}

void printTurns(const char *chart, const char *tag, const std::vector<double> &v)
{
  const auto over = [&v](double t) { return std::count_if(v.begin(), v.end(), [t](double x) { return x > t; }); };
  std::printf("TURN %s %s n=%zu p50=%.1f p90=%.1f p99=%.1f max=%.1f over30=%ld over50=%ld over90=%ld\n", chart, tag,
              v.size(), pct(v, 0.5), pct(v, 0.9), pct(v, 0.99), pct(v, 1.0), static_cast<long>(over(30.0)),
              static_cast<long>(over(50.0)), static_cast<long>(over(90.0)));
}

// --- 3. crossings of the curve with other chart lines ----------------------------------------------
struct HashSeg
{
  V2 a;
  V2 b;
  int line; // contour line id, -1 for land / wall
  int span;
  int kind; // 0 other level, 1 same level other line, 2 same line, 3 land or wall
};

struct SegHash
{
  std::vector<HashSeg> segs;
  std::unordered_map<std::int64_t, std::vector<int>> cells;
};

std::int64_t cellKey(std::int64_t i, std::int64_t j) { return (i << 32) ^ (j & 0xffffffffLL); }

void hashInsert(SegHash &h, const HashSeg &s)
{
  const int id = static_cast<int>(h.segs.size());
  h.segs.push_back(s);
  const auto lo = [](double a, double b) { return static_cast<std::int64_t>(std::floor(std::min(a, b) / kCell)); };
  const auto hi = [](double a, double b) { return static_cast<std::int64_t>(std::floor(std::max(a, b) / kCell)); };
  for (std::int64_t i = lo(s.a[0], s.b[0]); i <= hi(s.a[0], s.b[0]); ++i)
  {
    for (std::int64_t j = lo(s.a[1], s.b[1]); j <= hi(s.a[1], s.b[1]); ++j)
    {
      h.cells[cellKey(i, j)].push_back(id);
    }
  }
}

void hashChartLines(SegHash &h, const std::vector<Line> &lines, const SparseChart &chart, const Quantizer &q)
{
  for (int li = 0; li < static_cast<int>(lines.size()); ++li)
  {
    const Line &l = lines[static_cast<std::size_t>(li)];
    const int n = static_cast<int>(l.pts.size());
    for (int i = 0; i + (l.closed ? 0 : 1) < n; ++i)
    {
      hashInsert(h, HashSeg{at(l, i), at(l, i + 1), li, i, 0});
    }
  }
  for (const LandArea &land : chart.land)
  {
    for (const Segment &s : land.boundary)
    {
      hashInsert(h, HashSeg{world(q, s.a), world(q, s.b), -1, 0, 3});
    }
  }
  for (const Wall &w : chart.walls)
  {
    for (std::size_t i = 0; i + 1 < w.line.size(); ++i)
    {
      hashInsert(h, HashSeg{world(q, w.line[i]), world(q, w.line[i + 1]), -1, 0, 3});
    }
  }
}

double orient(const V2 &a, const V2 &b, const V2 &c)
{
  return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
}

bool properCross(const V2 &a, const V2 &b, const V2 &c, const V2 &d)
{
  const double o1 = orient(a, b, c);
  const double o2 = orient(a, b, d);
  const double o3 = orient(c, d, a);
  const double o4 = orient(c, d, b);
  return ((o1 > 0 && o2 < 0) || (o1 < 0 && o2 > 0)) && ((o3 > 0 && o4 < 0) || (o3 < 0 && o4 > 0));
}

struct CrossCtx
{
  const std::vector<Line> &lines;
  const SegHash &hash;
  std::array<long, 4> curveOnly{};
  long spans = 0;
  long straightCrossing = 0;
  std::vector<double> bulge;
  std::vector<double> crossTurn;
  std::vector<V2> crossAt;
};

// Kind of chart line the segment (a,b) of line li, span si properly crosses; -1 if none.
int crossingKind(const CrossCtx &ctx, const V2 &a, const V2 &b, int li, int si)
{
  const Line &own = ctx.lines[static_cast<std::size_t>(li)];
  const int n = static_cast<int>(own.pts.size());
  const auto cell = [](double v) { return static_cast<std::int64_t>(std::floor(v / kCell)); };
  for (std::int64_t i = cell(std::min(a[0], b[0])); i <= cell(std::max(a[0], b[0])); ++i)
  {
    for (std::int64_t j = cell(std::min(a[1], b[1])); j <= cell(std::max(a[1], b[1])); ++j)
    {
      const auto it = ctx.hash.cells.find(cellKey(i, j));
      if (it == ctx.hash.cells.end())
      {
        continue;
      }
      for (const int id : it->second)
      {
        const HashSeg &s = ctx.hash.segs[static_cast<std::size_t>(id)];
        const int gap = std::abs(s.span - si);
        if (s.line == li && (gap <= 1 || (own.closed && gap >= n - 1)))
        {
          continue; // the span itself and its two neighbours share its end vertices
        }
        if (properCross(a, b, s.a, s.b))
        {
          return s.line < 0                                                       ? 3
                 : s.line == li                                                   ? 2
                 : ctx.lines[static_cast<std::size_t>(s.line)].level == own.level ? 1
                                                                                  : 0;
        }
      }
    }
  }
  return -1;
}

void crossSpan(CrossCtx &ctx, int li, int si)
{
  const Line &l = ctx.lines[static_cast<std::size_t>(li)];
  const std::vector<V2> c = fullSpan(l, si);
  ++ctx.spans;
  double bulge = 0.0;
  for (const V2 &p : c)
  {
    bulge = std::max(bulge, distSeg(p, c.front(), c.back()));
  }
  ctx.bulge.push_back(bulge);
  if (crossingKind(ctx, at(l, si), at(l, si + 1), li, si) >= 0)
  {
    ++ctx.straightCrossing;
    return; // the chart line itself already crosses here: not the curve's doing
  }
  for (std::size_t i = 0; i + 1 < c.size(); ++i)
  {
    const int kind = crossingKind(ctx, c[i], c[i + 1], li, si);
    if (kind >= 0)
    {
      ++ctx.curveOnly[static_cast<std::size_t>(kind)];
      ctx.crossAt.push_back(at(l, si));
      ctx.crossTurn.push_back(
          std::max(turnDeg(at(l, si - 1), at(l, si), at(l, si + 1)), turnDeg(at(l, si), at(l, si + 1), at(l, si + 2))));
      return;
    }
  }
}

void crossLines(CrossCtx &ctx)
{
  for (int li = 0; li < static_cast<int>(ctx.lines.size()); ++li)
  {
    const Line &l = ctx.lines[static_cast<std::size_t>(li)];
    const int n = static_cast<int>(l.pts.size());
    if (n < 4)
    {
      continue;
    }
    const int first = l.closed ? 0 : 1;
    const int last = l.closed ? n : n - 2;
    for (int si = first; si < last; ++si)
    {
      crossSpan(ctx, li, si);
    }
  }
}

// --- driver ------------------------------------------------------------------------------------
std::vector<Line> chartLines(const SparseChart &chart, const Quantizer &q)
{
  std::vector<Line> lines;
  for (const Contour &c : chart.contours)
  {
    if (c.level > 0.0)
    {
      chainContour(c, q, lines);
    }
  }
  return lines;
}

std::vector<double> spacing(const std::vector<Line> &lines)
{
  std::vector<double> step;
  for (const Line &l : lines)
  {
    for (std::size_t i = 0; i + 1 < l.pts.size(); ++i)
    {
      step.push_back(dist(l.pts[i], l.pts[i + 1]));
    }
  }
  return step;
}

void probeDecimation(const char *name, const std::vector<Line> &lines)
{
  DecimCtx dc;
  for (const int k : {2, 3, 4})
  {
    for (const Line &l : lines)
    {
      decimateLine(l, k, dc);
    }
  }
  for (const auto &[k, st] : dc.byK)
  {
    printStats(name, "k=" + std::to_string(k), st);
  }
  for (const auto &[kb, st] : dc.byKBin)
  {
    printStats(name, "k=" + std::to_string(kb.first) + "," + kBinName[static_cast<std::size_t>(kb.second)], st);
  }
}

void probeTurns(const char *name, const std::vector<Line> &lines)
{
  TurnCtx tc;
  for (const Line &l : lines)
  {
    turnsOfLine(l, tc);
  }
  printTurns(name, "polyline_vertex", tc.polyline);
  printTurns(name, "curve_vertex", tc.curveVertex);
  printTurns(name, "curve_anywhere", tc.curveAnywhere);
  std::printf("TURN %s worst_curve_at=(%.1f,%.1f) level=%g min_step_m=%.2f\n", name, tc.worstAt[0], tc.worstAt[1],
              tc.worstLevel, tc.worstStep);
}

void probeCrossings(const char *name, const std::vector<Line> &lines, const SparseChart &chart, const Quantizer &q)
{
  SegHash hash;
  hashChartLines(hash, lines, chart, q);
  CrossCtx cc{lines, hash, {}, 0, 0, {}, {}, {}};
  crossLines(cc);
  const long total = cc.curveOnly[0] + cc.curveOnly[1] + cc.curveOnly[2] + cc.curveOnly[3];
  std::printf("CROSS %s spans=%ld straight_already=%ld curve_only=%ld (other_level=%ld same_level=%ld self=%ld "
              "land_wall=%ld) share=%.4f bulge_m p50=%.2f p90=%.2f p99=%.2f max=%.1f cross_turn p50=%.1f\n",
              name, cc.spans, cc.straightCrossing, total, cc.curveOnly[0], cc.curveOnly[1], cc.curveOnly[2],
              cc.curveOnly[3], cc.spans > 0 ? static_cast<double>(total) / static_cast<double>(cc.spans) : 0.0,
              pct(cc.bulge, 0.5), pct(cc.bulge, 0.9), pct(cc.bulge, 0.99), pct(cc.bulge, 1.0), pct(cc.crossTurn, 0.5));
  for (const V2 &c : cc.crossAt)
  {
    std::printf("SITE %s cross %.1f %.1f\n", name, c[0], c[1]);
  }
}

std::string baseName(const std::string &path)
{
  const std::size_t s = path.find_last_of('/');
  const std::string f = s == std::string::npos ? path : path.substr(s + 1);
  return f.substr(0, f.find('.'));
}

// --- review sites and window export (visual comparison for the author, #231) ---------------------
// Densest cell of source-vertex turns above 30 degrees: where the polyline corners are most visible.
void siteTurnDense(const char *name, const std::vector<Line> &lines, double cellM)
{
  std::map<Key, int> count;
  for (const Line &l : lines)
  {
    const int n = static_cast<int>(l.pts.size());
    for (int i = l.closed ? 0 : 1; i < (l.closed ? n : n - 1); ++i)
    {
      if (turnDeg(at(l, i - 1), at(l, i), at(l, i + 1)) > 30.0)
      {
        ++count[{static_cast<std::int64_t>(std::floor(at(l, i)[0] / cellM)),
                 static_cast<std::int64_t>(std::floor(at(l, i)[1] / cellM))}];
      }
    }
  }
  const auto best =
      std::max_element(count.begin(), count.end(), [](const auto &a, const auto &b) { return a.second < b.second; });
  if (best != count.end())
  {
    std::printf("SITE %s turns %.1f %.1f n=%d\n", name, (static_cast<double>(best->first.first) + 0.5) * cellM,
                (static_cast<double>(best->first.second) + 0.5) * cellM, best->second);
  }
}

void siteBulge(const char *name, const std::vector<Line> &lines)
{
  double best = -1.0;
  V2 where{0.0, 0.0};
  for (const Line &l : lines)
  {
    const int n = static_cast<int>(l.pts.size());
    for (int si = l.closed ? 0 : 1; n >= 4 && si < (l.closed ? n : n - 2); ++si)
    {
      const std::vector<V2> c = fullSpan(l, si);
      for (const V2 &p : c)
      {
        const double b = distSeg(p, c.front(), c.back());
        if (b > best)
        {
          best = b;
          where = p;
        }
      }
    }
  }
  std::printf("SITE %s bulge %.1f %.1f m=%.1f\n", name, where[0], where[1], best);
}

void siteQuays(const char *name, const SparseChart &chart, const Quantizer &q)
{
  int quays = 0;
  for (const Wall &w : chart.walls)
  {
    if (w.type == WallType::Quay && !w.line.empty())
    {
      if (quays == 0)
      {
        const V2 c = world(q, w.line[w.line.size() / 2]);
        std::printf("SITE %s quay %.1f %.1f\n", name, c[0], c[1]);
      }
      ++quays;
    }
  }
  std::printf("SITE %s quay_count %d walls=%zu land_rings=%zu\n", name, quays, chart.walls.size(), chart.land.size());
}

struct Window
{
  double x0;
  double y0;
  double x1;
  double y1;
};

bool inWindow(const Window &w, const V2 &a, const V2 &b)
{
  return std::max(a[0], b[0]) >= w.x0 && std::min(a[0], b[0]) <= w.x1 && std::max(a[1], b[1]) >= w.y0 &&
         std::min(a[1], b[1]) <= w.y1;
}

void emitSeg(std::FILE *out, const char *tag, double level, const V2 &a, const V2 &b)
{
  std::fprintf(out, "%s %g %.2f %.2f %.2f %.2f\n", tag, level, a[0], a[1], b[0], b[1]);
}

// One span of a source line in the window: the polyline segment, and the curve (or FALLBACK = the
// straight span where the curve would cross another chart line; end spans of open lines stay straight).
void emitSpan(std::FILE *out, const CrossCtx &ctx, int li, int si, const Window &w)
{
  const Line &l = ctx.lines[static_cast<std::size_t>(li)];
  const int n = static_cast<int>(l.pts.size());
  const V2 &a = at(l, si);
  const V2 &b = at(l, si + 1);
  if (!inWindow(w, a, b))
  {
    return;
  }
  emitSeg(out, "POLY", l.level, a, b);
  const bool curved = n >= 4 && (l.closed || (si >= 1 && si <= n - 3));
  const std::vector<V2> c = curved ? fullSpan(l, si) : std::vector<V2>{a, b};
  bool crosses = false;
  for (std::size_t i = 0; curved && !crosses && i + 1 < c.size(); ++i)
  {
    crosses = crossingKind(ctx, c[i], c[i + 1], li, si) >= 0;
  }
  if (crosses)
  {
    emitSeg(out, "FALLBACK", l.level, a, b);
    return;
  }
  for (std::size_t i = 0; i + 1 < c.size(); ++i)
  {
    emitSeg(out, "CURVE", l.level, c[i], c[i + 1]);
  }
}

void emitFixed(std::FILE *out, const SparseChart &chart, const Quantizer &q, const Window &w)
{
  for (const LandArea &land : chart.land)
  {
    for (const Segment &sg : land.boundary)
    {
      if (inWindow(w, world(q, sg.a), world(q, sg.b)))
      {
        emitSeg(out, "LAND", 0.0, world(q, sg.a), world(q, sg.b));
      }
    }
  }
  for (const Wall &wall : chart.walls)
  {
    for (std::size_t i = 0; i + 1 < wall.line.size(); ++i)
    {
      const V2 a = world(q, wall.line[i]);
      const V2 b = world(q, wall.line[i + 1]);
      if (inWindow(w, a, b))
      {
        emitSeg(out, wall.type == WallType::Quay ? "QUAY" : "COAST", 0.0, a, b);
      }
    }
  }
  for (const Sounding &sd : chart.soundings)
  {
    const V2 p = world(q, sd.pos);
    if (inWindow(w, p, p))
    {
      std::fprintf(out, "SND %g %.2f %.2f\n", sd.depth, p[0], p[1]);
    }
  }
}

// Zoom centre for the review: the source vertex in the window with the largest polyline turn, ignoring
// sub-2 m steps (digitizing micro-zigzags no curve through the vertices can remove).
void emitZoom(std::FILE *out, const std::vector<Line> &lines, const Window &w)
{
  double best = -1.0;
  V2 where{0.5 * (w.x0 + w.x1), 0.5 * (w.y0 + w.y1)};
  for (const Line &l : lines)
  {
    const int n = static_cast<int>(l.pts.size());
    for (int i = l.closed ? 0 : 1; n >= 3 && i < (l.closed ? n : n - 1); ++i)
    {
      const V2 &v = at(l, i);
      const bool steps = std::min(dist(at(l, i - 1), v), dist(v, at(l, i + 1))) >= 2.0;
      const double t = turnDeg(at(l, i - 1), v, at(l, i + 1));
      if (steps && inWindow(w, v, v) && t > best)
      {
        best = t;
        where = v;
      }
    }
  }
  std::fprintf(out, "ZOOM %.2f %.2f %.1f\n", where[0], where[1], best);
}

int emitWindow(const std::string &chartPath, const Window &w, const std::string &outPath)
{
  const SparseChart chart = readChart(chartPath);
  const Quantizer q = quantizerFromChart(chart);
  const std::vector<Line> lines = chartLines(chart, q);
  SegHash hash;
  hashChartLines(hash, lines, chart, q);
  const CrossCtx ctx{lines, hash, {}, 0, 0, {}, {}, {}};
  std::FILE *out = std::fopen(outPath.c_str(), "w");
  if (out == nullptr)
  {
    return 1;
  }
  std::fprintf(out, "WINDOW %s %.2f %.2f %.2f %.2f\n", baseName(chartPath).c_str(), w.x0, w.y0, w.x1, w.y1);
  for (int li = 0; li < static_cast<int>(lines.size()); ++li)
  {
    const Line &l = lines[static_cast<std::size_t>(li)];
    const int n = static_cast<int>(l.pts.size());
    for (int si = 0; si + (l.closed ? 0 : 1) < n; ++si)
    {
      emitSpan(out, ctx, li, si, w);
    }
  }
  emitFixed(out, chart, q, w);
  emitZoom(out, lines, w);
  std::fclose(out);
  return 0;
}

} // namespace

int main(int argc, char **argv)
{
  if (argc == 5 && std::string(argv[1]) == "--emit")
  {
    // --emit chart.chart x0,y0,x1,y1 out.tsv: one review window, polyline vs curve (+ land, walls, soundings)
    Window w{};
    if (std::sscanf(argv[3], "%lf,%lf,%lf,%lf", &w.x0, &w.y0, &w.x1, &w.y1) != 4)
    {
      return 2;
    }
    return emitWindow(argv[2], w, argv[4]);
  }
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: isobath_curve_probe chart.chart ...\n"
                         "       isobath_curve_probe --emit chart.chart x0,y0,x1,y1 out.tsv\n");
    return 2;
  }
  for (int i = 1; i < argc; ++i)
  {
    const SparseChart chart = readChart(argv[i]);
    const Quantizer q = quantizerFromChart(chart);
    const std::vector<Line> lines = chartLines(chart, q);
    const std::string name = baseName(argv[i]);
    const std::vector<double> step = spacing(lines);
    std::printf("CHART %s lines=%zu step_m p50=%.1f p90=%.1f\n", name.c_str(), lines.size(), pct(step, 0.5),
                pct(step, 0.9));
    probeDecimation(name.c_str(), lines);
    probeTurns(name.c_str(), lines);
    probeCrossings(name.c_str(), lines, chart, q);
    siteTurnDense(name.c_str(), lines, std::clamp(40.0 * pct(step, 0.5), 400.0, 4000.0));
    siteBulge(name.c_str(), lines);
    siteQuays(name.c_str(), chart, q);
  }
  return 0;
}
