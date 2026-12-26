#include "geomorph/landform_objects.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <numeric>
#include <tuple>
#include <utility>
#include <vector>

#include "chart_quantizer.h"
#include "dcel_ops.h"
#include "geomorph/bank_pit.h"
#include "geomorph/contour_loop.h"
#include "geomorph/flat_correct.h"
#include "geomorph/merge_tree.h"
#include "geomorph/skeleton.h"
#include "interpolate/depare_index.h"
#include "land_mask.h"
#include "predicates.h"

namespace leadline
{
namespace
{

constexpr int kNoId = -1;
// Merge-tree significance: a branch must span this fraction of the scene depth range
// (same bar as feature_support.h, so a persistent extremum means the same thing everywhere).
constexpr double kPersistenceFrac = 0.05;
// Sounding search cap around a support region, in units of the region scale (matches bank_pit).
constexpr double kLocalRadius = 3.0;
constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

// Internal sign convention: +1 bank (shallow), -1 pit (deep), 0 unknown.
LandformKind kindOfSign(int sign)
{
  return sign > 0 ? LandformKind::Bank : (sign < 0 ? LandformKind::Pit : LandformKind::Unknown);
}

Point faceCentroid(const TinField &tin, int f)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return Point{
      (v[static_cast<std::size_t>(t.a)].x + v[static_cast<std::size_t>(t.b)].x + v[static_cast<std::size_t>(t.c)].x) /
          3,
      (v[static_cast<std::size_t>(t.a)].y + v[static_cast<std::size_t>(t.b)].y + v[static_cast<std::size_t>(t.c)].y) /
          3};
}

double faceMaxEdge2(const TinField &tin, int f)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  return std::max({dist2(a, b), dist2(b, c), dist2(c, a)});
}

// --- flat pockets -----------------------------------------------------------------------------

// One connected flat-face pocket with its boundary verdict from floodFlatClass (1 pit, 2 bank).
struct Pocket
{
  int id = kNoId;
  std::vector<int> faces;
  double level = 0.0;
  int verdict = 0;
  bool wallAdjacent = false;
  Point seed{0, 0};
  double scale = 1.0;
};

void floodVerdictPocket(const Dcel &dcel, const std::vector<int> &cls, int f0, std::vector<char> &seen,
                        std::vector<int> &faces)
{
  faces.assign(1, f0);
  seen[static_cast<std::size_t>(f0)] = 1;
  for (std::size_t k = 0; k < faces.size(); ++k)
  {
    for (int e = 0; e < 3; ++e)
    {
      const int he = 3 * faces[k] + e;
      if (dcel.halfEdges[static_cast<std::size_t>(he)].constrained)
      {
        continue; // isobath or wall: pocket boundary
      }
      const int g = neighborFace(dcel, he);
      if (g >= 0 && seen[static_cast<std::size_t>(g)] == 0 &&
          cls[static_cast<std::size_t>(g)] == cls[static_cast<std::size_t>(f0)])
      {
        seen[static_cast<std::size_t>(g)] = 1;
        faces.push_back(g);
      }
    }
  }
}

bool touchesWall(const Dcel &dcel, const std::vector<int> &faces)
{
  for (const int f : faces)
  {
    for (int e = 0; e < 3; ++e)
    {
      if (dcel.halfEdges[static_cast<std::size_t>(3 * f + e)].wall)
      {
        return true;
      }
    }
  }
  return false;
}

double regionScale(const TinField &tin, const std::vector<int> &faces)
{
  double m2 = 0.0;
  for (const int f : faces)
  {
    m2 = std::max(m2, faceMaxEdge2(tin, f));
  }
  return std::sqrt(m2);
}

Pocket makePocket(const TinField &tin, const Dcel &dcel, const std::vector<int> &cls, int f0, std::vector<char> &seen)
{
  Pocket p;
  p.verdict = cls[static_cast<std::size_t>(f0)];
  floodVerdictPocket(dcel, cls, f0, seen, p.faces);
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(p.faces[0])];
  p.level = tin.depth[static_cast<std::size_t>(t.a)];
  p.wallAdjacent = touchesWall(dcel, p.faces);
  p.seed = faceCentroid(tin, p.faces[0]);
  p.scale = regionScale(tin, p.faces);
  return p;
}

// The component-level verdict already exists in skeleton.h; this recovers the pocket components
// behind the per-face array so they can become objects instead of a third parallel detector.
std::vector<Pocket> collectPockets(const TinField &tin, const Dcel &dcel)
{
  const std::vector<int> cls = floodFlatClass(tin, dcel);
  std::vector<char> seen(cls.size(), 0);
  std::vector<Pocket> out;
  for (int f = 0; f < static_cast<int>(cls.size()); ++f)
  {
    if (cls[static_cast<std::size_t>(f)] == 0 || seen[static_cast<std::size_t>(f)] != 0)
    {
      continue;
    }
    Pocket p = makePocket(tin, dcel, cls, f, seen);
    p.id = static_cast<int>(out.size());
    out.push_back(std::move(p));
  }
  return out;
}

// --- closed contour loops ---------------------------------------------------------------------

struct LoopRec
{
  int id = kNoId;
  double level = 0.0;
  std::vector<Point> ring;
  double area2 = 0.0;
  std::int64_t x0 = 0;
  std::int64_t y0 = 0;
  std::int64_t x1 = 0;
  std::int64_t y1 = 0;
  int parent = kNoId;
  std::vector<int> children;
  std::vector<int> soundings;
  int minSounding = kNoId;
  int maxSounding = kNoId;
  int signParent = 0;
  int signSounding = 0;
  bool soundConflict = false;
};

void setBbox(LoopRec &l)
{
  if (l.ring.empty())
  {
    return;
  }
  l.x0 = l.x1 = l.ring[0].x;
  l.y0 = l.y1 = l.ring[0].y;
  for (const Point &p : l.ring)
  {
    l.x0 = std::min(l.x0, p.x);
    l.x1 = std::max(l.x1, p.x);
    l.y0 = std::min(l.y0, p.y);
    l.y1 = std::max(l.y1, p.y);
  }
}

bool inBbox(const LoopRec &l, Point p) { return p.x >= l.x0 && p.x <= l.x1 && p.y >= l.y0 && p.y <= l.y1; }

double ringArea2(const std::vector<Point> &ring)
{
  if (ring.size() < 3)
  {
    return 0.0;
  }
  long double sum = 0.0;
  for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++)
  {
    sum += static_cast<long double>(ring[j].x) * static_cast<long double>(ring[i].y) -
           static_cast<long double>(ring[i].x) * static_cast<long double>(ring[j].y);
  }
  return static_cast<double>(std::fabs(sum));
}

std::vector<int> loopsByArea(const std::vector<LoopRec> &loops, bool descending)
{
  std::vector<int> order(loops.size());
  std::iota(order.begin(), order.end(), 0);
  std::sort(order.begin(), order.end(),
            [&](int a, int b)
            {
              const double aa = loops[static_cast<std::size_t>(a)].area2;
              const double ab = loops[static_cast<std::size_t>(b)].area2;
              return aa != ab ? (descending ? aa > ab : aa < ab) : a < b;
            });
  return order;
}

// Smallest-area ring strictly containing ring i; equal-area duplicates are never parents.
void assignLoopParents(std::vector<LoopRec> &loops)
{
  const std::vector<int> order = loopsByArea(loops, true);
  for (std::size_t oi = 0; oi < order.size(); ++oi)
  {
    LoopRec &l = loops[static_cast<std::size_t>(order[oi])];
    if (l.ring.empty())
    {
      continue;
    }
    for (std::size_t oj = 0; oj < oi; ++oj)
    {
      const LoopRec &cand = loops[static_cast<std::size_t>(order[oj])];
      if (cand.ring.empty() || cand.area2 <= l.area2 || !inBbox(cand, l.ring[0]) || !pointInLoop(cand.ring, l.ring[0]))
      {
        continue;
      }
      if (l.parent == kNoId || cand.area2 < loops[static_cast<std::size_t>(l.parent)].area2)
      {
        l.parent = cand.id;
      }
    }
    if (l.parent != kNoId)
    {
      loops[static_cast<std::size_t>(l.parent)].children.push_back(l.id);
    }
  }
}

void updateSoundingExtrema(LoopRec &l, const SparseChart &chart)
{
  for (const int si : l.soundings)
  {
    const double d = chart.soundings[static_cast<std::size_t>(si)].depth;
    if (l.minSounding == kNoId || d < chart.soundings[static_cast<std::size_t>(l.minSounding)].depth)
    {
      l.minSounding = si;
    }
    if (l.maxSounding == kNoId || d > chart.soundings[static_cast<std::size_t>(l.maxSounding)].depth)
    {
      l.maxSounding = si;
    }
  }
}

// Each observation sounding belongs to its innermost containing loop only, so a nested pit's
// deep mark is not counted as evidence for the enclosing bank ring.
void assignLoopSoundings(std::vector<LoopRec> &loops, const SparseChart &chart)
{
  const std::vector<int> order = loopsByArea(loops, false);
  for (int si = 0; si < static_cast<int>(chart.soundings.size()); ++si)
  {
    const Sounding &s = chart.soundings[static_cast<std::size_t>(si)];
    if (s.role == SoundingRole::NeatlineSupport)
    {
      continue; // triangulation support, not an observation
    }
    for (const int li : order)
    {
      if (inBbox(loops[static_cast<std::size_t>(li)], s.pos) &&
          pointInLoop(loops[static_cast<std::size_t>(li)].ring, s.pos))
      {
        loops[static_cast<std::size_t>(li)].soundings.push_back(si);
        break;
      }
    }
  }
  for (LoopRec &l : loops)
  {
    updateSoundingExtrema(l, chart);
  }
}

void assignLoopSigns(std::vector<LoopRec> &loops, const SparseChart &chart)
{
  for (LoopRec &l : loops)
  {
    if (l.parent != kNoId)
    {
      const double pl = loops[static_cast<std::size_t>(l.parent)].level;
      l.signParent = pl > l.level ? 1 : (pl < l.level ? -1 : 0);
    }
    const bool shallow =
        l.minSounding != kNoId && chart.soundings[static_cast<std::size_t>(l.minSounding)].depth < l.level;
    const bool deep =
        l.maxSounding != kNoId && chart.soundings[static_cast<std::size_t>(l.maxSounding)].depth > l.level;
    l.soundConflict = shallow && deep;
    l.signSounding = l.soundConflict ? 0 : (shallow ? 1 : (deep ? -1 : 0));
  }
}

std::vector<LoopRec> collectLoops(const SparseChart &chart)
{
  const std::vector<ContourLoop> rings = stitchLoops(chart);
  std::vector<LoopRec> loops(rings.size());
  for (std::size_t i = 0; i < rings.size(); ++i)
  {
    loops[i].id = static_cast<int>(i);
    loops[i].level = rings[i].level;
    loops[i].ring = rings[i].ring;
    loops[i].area2 = ringArea2(rings[i].ring);
    setBbox(loops[i]);
  }
  assignLoopParents(loops);
  assignLoopSoundings(loops, chart);
  assignLoopSigns(loops, chart);
  return loops;
}

int leafSign(const LoopRec &l) { return l.signSounding != 0 ? l.signSounding : (l.soundConflict ? 0 : l.signParent); }

// The ring's own soundings straddle its level, or they contradict the enclosing ring: the sign of
// the extremum is not decidable, and no extremum may be claimed from one side alone.
bool loopSignConflict(const LoopRec &l)
{
  if (l.soundConflict)
  {
    return true;
  }
  return l.signSounding != 0 && l.signParent != 0 && l.signSounding != l.signParent;
}

// Every leaf ring is an extremum hypothesis. An enclosing ring that owns soundings in its annulus
// is one too: dropping it loses the shoal between it and its children (review of #251).
bool loopWantsObject(const LoopRec &l) { return l.children.empty() || !l.soundings.empty(); }

std::vector<int> loopObjectOrder(const std::vector<LoopRec> &loops)
{
  std::vector<int> order;
  for (int i = 0; i < static_cast<int>(loops.size()); ++i)
  {
    if (loopWantsObject(loops[static_cast<std::size_t>(i)]))
    {
      order.push_back(i);
    }
  }
  std::sort(order.begin(), order.end(),
            [&](int a, int b)
            {
              const double aa = loops[static_cast<std::size_t>(a)].area2;
              const double ab = loops[static_cast<std::size_t>(b)].area2;
              return aa != ab ? aa < ab : a < b; // innermost ring claims its pocket first
            });
  return order;
}

Point edgeInteriorPoint(const std::vector<Point> &ring)
{
  for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++)
  {
    const Point mid{(ring[j].x + ring[i].x) / 2, (ring[j].y + ring[i].y) / 2};
    for (const Point off : {Point{0, 0}, Point{1, 0}, Point{-1, 0}, Point{0, 1}, Point{0, -1}})
    {
      const Point q{mid.x + off.x, mid.y + off.y};
      if (pointInLoop(ring, q))
      {
        return q;
      }
    }
  }
  return ring[0];
}

Point ringSeed(const std::vector<Point> &ring)
{
  if (ring.empty())
  {
    return Point{0, 0};
  }
  std::int64_t sx = 0;
  std::int64_t sy = 0;
  for (const Point &p : ring)
  {
    sx += p.x;
    sy += p.y;
  }
  const auto n = static_cast<std::int64_t>(ring.size());
  const Point c{sx / n, sy / n};
  return pointInLoop(ring, c) ? c : edgeInteriorPoint(ring);
}

double ringScale(const std::vector<Point> &ring, Point seed)
{
  double m2 = 0.0;
  for (const Point &p : ring)
  {
    m2 = std::max(m2, dist2(seed, p));
  }
  return std::sqrt(m2);
}

// --- consolidated objects ---------------------------------------------------------------------

struct Obj
{
  std::vector<int> faces;
  Point seed{0, 0};
  double level = 0.0;
  double scale = 1.0;

  int pocketId = kNoId;
  int loopId = kNoId;
  int mergeId = kNoId;
  int soundingId = kNoId;
  bool depare = false;

  bool hasRing = false;
  double ringLevel = 0.0;
  std::vector<Point> ring;
  double ringArea2 = 0.0;

  bool wallAdjacent = false;
  int kindPocket = 0;
  int kindLoop = 0;
  int kindMerge = 0;
  int kindSound = 0;
  bool conflictMerge = false;
  bool conflictSound = false;

  bool hasExtremum = false;
  Point extremum{0, 0};
  double extremumDepth = 0.0;
  double ampMax = kNaN;

  bool drying = false;
  bool island = false;
};

std::vector<Obj> objectsFromPockets(const std::vector<Pocket> &pockets)
{
  std::vector<Obj> out;
  for (const Pocket &p : pockets)
  {
    Obj o;
    o.faces = p.faces;
    o.seed = p.seed;
    o.level = p.level;
    o.scale = p.scale;
    o.pocketId = p.id;
    o.wallAdjacent = p.wallAdjacent;
    o.kindPocket = p.verdict == 2 ? 1 : -1;
    out.push_back(std::move(o));
  }
  return out;
}

// Nearest charted isobath on the extremum side of level bounds how far the interior can go before
// a contour would have to appear inside the ring. Distant enclosing levels bound nothing: a bank
// can always be shallower. No such level -> unknown (NaN), never a borrowed number.
double ampBoundFromLevels(const SparseChart &chart, double level, int sign)
{
  if (sign == 0)
  {
    return kNaN;
  }
  double best = std::numeric_limits<double>::infinity();
  for (const Contour &c : chart.contours)
  {
    if (sign > 0 ? c.level < level : c.level > level)
    {
      best = std::min(best, std::fabs(c.level - level));
    }
  }
  return best == std::numeric_limits<double>::infinity() ? kNaN : best;
}

void setRing(Obj &o, const LoopRec &l, int sign, bool conflict, const SparseChart &chart)
{
  o.hasRing = true;
  o.ring = l.ring;
  o.ringLevel = l.level;
  o.ringArea2 = l.area2;
  o.loopId = l.id;
  o.kindLoop = sign;
  o.conflictSound = o.conflictSound || conflict;
  o.ampMax = ampBoundFromLevels(chart, l.level, sign != 0 ? sign : o.kindPocket);
}

// A ring and a flat pocket at the same level describe one object: the pocket supplies the support
// region, the ring the containment. Only the dominant pocket takes the ring; other pockets stay
// separate objects rather than duplicating the same landform.
int pocketForNest(const std::vector<Obj> &objs, const LoopRec &l)
{
  int best = kNoId;
  for (int oi = 0; oi < static_cast<int>(objs.size()); ++oi)
  {
    const Obj &o = objs[static_cast<std::size_t>(oi)];
    if (o.pocketId < 0 || o.hasRing || o.level != l.level || !pointInLoop(l.ring, o.seed))
    {
      continue;
    }
    if (best < 0 || objs[static_cast<std::size_t>(best)].faces.size() < o.faces.size())
    {
      best = oi;
    }
  }
  return best;
}

void addRingObject(std::vector<Obj> &objs, const LoopRec &l, int sign, bool conflict, const SparseChart &chart)
{
  Obj o;
  o.seed = ringSeed(l.ring);
  o.level = l.level;
  o.scale = ringScale(l.ring, o.seed);
  setRing(o, l, sign, conflict, chart);
  objs.push_back(std::move(o));
}

// Charted land inside the ring makes a drying-line ring an island; coastline walls count as land.
void markDrying(Obj &o, const LoopRec &l, const SparseChart &chart)
{
  o.drying = true;
  o.island = pointInLand(chart.land, o.seed);
  for (const Wall &w : chart.walls)
  {
    if (w.type != WallType::Coastline)
    {
      continue;
    }
    for (const Point &p : w.line)
    {
      if (pointInLoop(l.ring, p))
      {
        o.island = true;
        return;
      }
    }
  }
}

// A ring at or above the drying line is not automatically a shoal (GEOMORPH_PRINCIPLES P-ba2):
// the sign evidence decides first. Shallow evidence keeps the island/drying-shoal verdict; deep
// evidence means the ring encloses a pool, so it stays a submerged depression; conflicting
// evidence leaves the sign undecided and claims neither. A bare ring at the line is not evidence
// of a shoal either: without a sounding or an enclosing level it stays an unknown ring candidate.
void classifyDryingLine(Obj &o, const LoopRec &l, int sign, bool conflict, const SparseChart &chart)
{
  if (l.level > 0.0 || sign < 0 || conflict)
  {
    return;
  }
  markDrying(o, l, chart);
  if (sign == 0 && !o.island)
  {
    o.drying = false;
  }
}

void attachLoops(std::vector<Obj> &objs, const std::vector<LoopRec> &loops, const SparseChart &chart)
{
  for (const int li : loopObjectOrder(loops))
  {
    const LoopRec &l = loops[static_cast<std::size_t>(li)];
    const bool conflict = loopSignConflict(l);
    const int sign = conflict ? 0 : leafSign(l);
    int oi = pocketForNest(objs, l);
    if (oi >= 0)
    {
      setRing(objs[static_cast<std::size_t>(oi)], l, sign, conflict, chart);
    }
    else
    {
      addRingObject(objs, l, sign, conflict, chart);
      oi = static_cast<int>(objs.size()) - 1;
    }
    if (l.level <= 0.0)
    {
      classifyDryingLine(objs[static_cast<std::size_t>(oi)], l, sign, conflict, chart);
    }
  }
}

std::vector<double> faceValues(const TinField &tin)
{
  std::vector<double> out(tin.ct.mesh.triangles.size(), 0.0);
  for (int f = 0; f < static_cast<int>(out.size()); ++f)
  {
    const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    out[static_cast<std::size_t>(f)] =
        (tin.depth[static_cast<std::size_t>(t.a)] + tin.depth[static_cast<std::size_t>(t.b)] +
         tin.depth[static_cast<std::size_t>(t.c)]) /
        3.0;
  }
  return out;
}

std::vector<int> coreFaces(const FloodFeature &b, const std::vector<double> &faceValue, int sign)
{
  const double mid = 0.5 * (b.birth + b.death);
  std::vector<int> out;
  for (const int f : b.faces)
  {
    const double v = faceValue[static_cast<std::size_t>(f)];
    if (sign > 0 ? v <= mid : v >= mid)
    {
      out.push_back(f);
    }
  }
  return out.empty() ? b.faces : out;
}

// Merge-tree persistence ranks branches but is not an amplitude bound: it says nothing about how
// far the extremum can be from the isobath. Only the branch provenance and its kind vote attach.
void attachMerge(Obj &o, int branch, int sign)
{
  if (o.mergeId < 0)
  {
    o.mergeId = branch;
  }
  if (o.kindMerge == 0)
  {
    o.kindMerge = sign;
  }
  else if (o.kindMerge != sign)
  {
    o.conflictMerge = true;
  }
}

int ringObjectAt(const std::vector<Obj> &objs, Point p)
{
  int best = kNoId;
  for (int oi = 0; oi < static_cast<int>(objs.size()); ++oi)
  {
    const Obj &o = objs[static_cast<std::size_t>(oi)];
    if (!o.hasRing || !pointInLoop(o.ring, p))
    {
      continue;
    }
    if (best < 0 || o.ringArea2 < objs[static_cast<std::size_t>(best)].ringArea2)
    {
      best = oi;
    }
  }
  return best;
}

bool touchesBoundary(const Dcel &dcel, const std::vector<int> &faces)
{
  for (const int f : faces)
  {
    for (int e = 0; e < 3; ++e)
    {
      const HalfEdge &h = dcel.halfEdges[static_cast<std::size_t>(3 * f + e)];
      if (h.twin < 0 || h.wall)
      {
        return true; // hull or wall: a boundary artifact, not a bounded landform
      }
    }
  }
  return false;
}

Obj standaloneMerge(const TinField &tin, const FloodFeature &b, const std::vector<int> &core, int branch, int sign)
{
  Obj o;
  o.faces = core;
  o.seed = faceCentroid(tin, b.seedFace);
  o.level = b.death;
  o.scale = regionScale(tin, o.faces);
  o.mergeId = branch;
  o.kindMerge = sign;
  return o;
}

std::vector<int> indexObjectFaces(const std::vector<Obj> &objs, std::size_t nFaces)
{
  std::vector<int> out(nFaces, kNoId);
  for (int oi = 0; oi < static_cast<int>(objs.size()); ++oi)
  {
    for (const int f : objs[static_cast<std::size_t>(oi)].faces)
    {
      if (out[static_cast<std::size_t>(f)] < 0)
      {
        out[static_cast<std::size_t>(f)] = oi;
      }
    }
  }
  return out;
}

// A merge branch whose saddle is only a contour chord, kept instead of dropped: a bank can still
// be measured by the soundings around its crest, and the sounding stays recoverable for channel
// consumers (#118/#252) when it is not.
struct RejectedBranch
{
  std::vector<int> faces; // branch core
  double level = 0.0;     // saddle (death) value
  int sign = 0;           // +1 bank, -1 pit
  int branch = kNoId;     // index in the polarity's merge-tree output
};

struct MergeCtx
{
  std::vector<Obj> &objs;
  const TinField &tin;
  const Dcel &dcel;
  const std::vector<double> &faceValue;
  const std::vector<int> &objOfFace;
  const std::vector<char> &contourVertex; // vertex incident to a constrained non-wall edge
  std::vector<RejectedBranch> &rejected;  // branches closed only by contour chords
  double threshold = 0.0;
  int sign = 0;
};

// One outgoing half-edge per vertex: the start of a walk around the vertex by twins.
std::vector<int> outgoingHalfEdge(const Dcel &dcel)
{
  std::vector<int> out(dcel.vertices.size(), -1);
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const int v = dcel.halfEdges[static_cast<std::size_t>(he)].origin;
    if (out[static_cast<std::size_t>(v)] < 0)
    {
      out[static_cast<std::size_t>(v)] = he;
    }
  }
  return out;
}

// Chart sounding at every TIN vertex position (-1 for a contour, wall or support vertex).
std::vector<int> soundingsOfVertices(const TinField &tin, const SparseChart &chart)
{
  std::map<std::pair<std::int64_t, std::int64_t>, int> at;
  for (int si = 0; si < static_cast<int>(chart.soundings.size()); ++si)
  {
    at[{chart.soundings[static_cast<std::size_t>(si)].pos.x, chart.soundings[static_cast<std::size_t>(si)].pos.y}] = si;
  }
  std::vector<int> out(tin.ct.mesh.vertices.size(), -1);
  for (int v = 0; v < static_cast<int>(tin.ct.mesh.vertices.size()); ++v)
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(v)];
    const auto it = at.find({p.x, p.y});
    if (it != at.end())
    {
      out[static_cast<std::size_t>(v)] = it->second;
    }
  }
  return out;
}

// The TIN graph a star test walks, built once per detection.
struct StarGraph
{
  const TinField &tin;
  const Dcel &dcel;
  const std::vector<int> &soundingOfVertex;
  const std::vector<int> &outgoing;
};

void addNeighbour(std::vector<int> &nb, int u)
{
  if (std::find(nb.begin(), nb.end(), u) == nb.end())
  {
    nb.push_back(u);
  }
}

// One direction around v: the next outgoing edge is next(twin(h)).
void walkCcw(const Dcel &dcel, int start, std::vector<int> &nb)
{
  for (int h = start; h >= 0;)
  {
    addNeighbour(nb, halfEdgeDest(dcel, h));
    const int tw = dcel.halfEdges[static_cast<std::size_t>(h)].twin;
    if (tw < 0)
    {
      return;
    }
    const int nx = dcel.halfEdges[static_cast<std::size_t>(tw)].next;
    if (nx == start)
    {
      return;
    }
    h = nx;
  }
}

// The other direction: the next outgoing edge is twin(prev(h)).
void walkCw(const Dcel &dcel, int start, std::vector<int> &nb)
{
  for (int h = start; h >= 0;)
  {
    const int nx = dcel.halfEdges[static_cast<std::size_t>(h)].next;
    const int prev = dcel.halfEdges[static_cast<std::size_t>(nx)].next;
    const int tw = dcel.halfEdges[static_cast<std::size_t>(prev)].twin;
    if (tw < 0 || tw == start)
    {
      return;
    }
    h = tw;
    addNeighbour(nb, halfEdgeDest(dcel, h));
  }
}

// Vertices joined to v by a TIN edge, walked both ways around v (a hull edge ends the walk).
std::vector<int> vertexNeighbours(const StarGraph &g, int v)
{
  std::vector<int> nb;
  const int start = g.outgoing[static_cast<std::size_t>(v)];
  if (start < 0)
  {
    return nb;
  }
  walkCcw(g.dcel, start, nb);
  walkCw(g.dcel, start, nb);
  return nb;
}

// Whether a vertex is surrounded on every side by water of the other kind: for a bank no neighbour
// is shallower, for a pit no neighbour is deeper. The TIN star is the measure, so there is no radius
// and no depth threshold. The sounding-only variant ignores contour and wall vertices.
struct StarVerdict
{
  bool closedAll = true;       // no neighbour more extreme than v
  bool closedSoundings = true; // same, chart sounding neighbours only
};

StarVerdict starVerdict(const StarGraph &g, int v, int sign)
{
  StarVerdict r;
  const double z = g.tin.depth[static_cast<std::size_t>(v)];
  for (const int u : vertexNeighbours(g, v))
  {
    const double zu = g.tin.depth[static_cast<std::size_t>(u)];
    const bool moreExtreme = sign > 0 ? zu < z : zu > z;
    if (!moreExtreme)
    {
      continue;
    }
    r.closedAll = false;
    if (g.soundingOfVertex[static_cast<std::size_t>(u)] >= 0)
    {
      r.closedSoundings = false;
    }
  }
  return r;
}

// A flat face whose three vertices all lie on charted isobaths is a chord of the triangulated
// contour: the isobath is drawn on both sides of it, so it carries no bed depth. A flat face made
// of soundings (a uniform floor, a flat shelf) is a real flat and not a chord.
bool isContourChord(const MergeCtx &ctx, int f)
{
  if (!isFlatFace(ctx.tin, f))
  {
    return false;
  }
  const Triangle &t = ctx.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  return ctx.contourVertex[static_cast<std::size_t>(t.a)] != 0 &&
         ctx.contourVertex[static_cast<std::size_t>(t.b)] != 0 && ctx.contourVertex[static_cast<std::size_t>(t.c)] != 0;
}

// The saddle is the branch's only evidence of closure. A rim with no face at all, or with a
// contour chord among its faces, does not measure a sill: the branch is closed by the isobath
// itself (the deeper side of a slope) or by a triangulated bend, not by the bed.
bool saddleSupported(const MergeCtx &ctx, const FloodFeature &b, std::vector<char> &inBranch)
{
  for (const int f : b.faces)
  {
    inBranch[static_cast<std::size_t>(f)] = 1;
  }
  bool found = false;
  bool chord = false;
  for (const int f : b.faces)
  {
    for (int k = 0; k < 3; ++k)
    {
      const int g = neighborFace(ctx.dcel, 3 * f + k);
      if (g < 0 || inBranch[static_cast<std::size_t>(g)] != 0 || ctx.faceValue[static_cast<std::size_t>(g)] != b.death)
      {
        continue;
      }
      found = true;
      chord = chord || isContourChord(ctx, g);
    }
  }
  for (const int f : b.faces)
  {
    inBranch[static_cast<std::size_t>(f)] = 0;
  }
  return found && !chord;
}

// Most extreme vertex of a support region (bank: shallowest, pit: deepest); ties by vertex index.
// With soundingsOnly it considers chart sounding vertices only, so the caller can ask whether the
// region's extremum is a measured one.
int extremeVertex(const TinField &tin, const std::vector<int> &faces, int sign, bool soundingsOnly,
                  const std::vector<int> &soundingOfVertex)
{
  int best = -1;
  double bestZ = 0.0;
  for (const int f : faces)
  {
    const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
    for (const int v : {t.a, t.b, t.c})
    {
      if (soundingsOnly && soundingOfVertex[static_cast<std::size_t>(v)] < 0)
      {
        continue;
      }
      const double z = tin.depth[static_cast<std::size_t>(v)];
      if (best < 0 || (sign > 0 ? z < bestZ : z > bestZ) || (z == bestZ && v < best))
      {
        best = v;
        bestZ = z;
      }
    }
  }
  return best;
}

void considerBranch(MergeCtx &ctx, int bi, const FloodFeature &b)
{
  // A root branch spans its whole connected domain; its persistence is not a local landform range.
  if (b.root || b.persistence <= 0.0 || b.persistence < ctx.threshold)
  {
    return;
  }
  const std::vector<int> core = coreFaces(b, ctx.faceValue, ctx.sign);
  if (touchesBoundary(ctx.dcel, core))
  {
    return; // hull or wall artifact, not a bounded landform: never attach it either
  }
  int oi = ctx.objOfFace[static_cast<std::size_t>(b.seedFace)];
  if (oi < 0)
  {
    oi = ringObjectAt(ctx.objs, faceCentroid(ctx.tin, b.seedFace));
  }
  if (oi >= 0)
  {
    attachMerge(ctx.objs[static_cast<std::size_t>(oi)], bi, ctx.sign);
    return;
  }
  ctx.objs.push_back(standaloneMerge(ctx.tin, b, core, bi, ctx.sign));
}

void attachPolarity(MergeCtx &ctx, FloodPolarity pol)
{
  ctx.sign = pol == FloodPolarity::Shallow ? 1 : -1;
  const std::vector<FloodFeature> branches = floodMergeTree(ctx.faceValue, ctx.dcel, pol);
  std::vector<char> inBranch(ctx.faceValue.size(), 0);
  for (int bi = 0; bi < static_cast<int>(branches.size()); ++bi)
  {
    const FloodFeature &b = branches[static_cast<std::size_t>(bi)];
    const bool supported = saddleSupported(ctx, b, inBranch);
    // A drying-ground branch (birth at or above the drying line) is kept: the drying rule labels
    // it as drying ground, not as a submerged bank or pit. A submerged one needs a measured saddle;
    // otherwise it is only rejected (the bank rescue reads the soundings around it later).
    if (!b.root && b.persistence > 0.0 && b.persistence >= ctx.threshold && b.birth > 0.0 && !supported)
    {
      ctx.rejected.push_back(RejectedBranch{coreFaces(b, ctx.faceValue, ctx.sign), b.death, ctx.sign, bi});
      continue;
    }
    considerBranch(ctx, bi, b);
  }
}

std::vector<char> contourVertices(const Dcel &dcel)
{
  std::vector<char> isContour(dcel.vertices.size(), 0);
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    if (!e.constrained || e.wall)
    {
      continue;
    }
    isContour[static_cast<std::size_t>(e.origin)] = 1;
    isContour[static_cast<std::size_t>(halfEdgeDest(dcel, he))] = 1;
  }
  return isContour;
}

void attachMergeBranches(std::vector<Obj> &objs, const StarGraph &g, const std::vector<double> &faceValue,
                         std::vector<RejectedBranch> &rejected)
{
  const std::vector<int> objOfFace = indexObjectFaces(objs, faceValue.size());
  const auto mm = std::minmax_element(faceValue.begin(), faceValue.end());
  const std::vector<char> isContour = contourVertices(g.dcel);
  MergeCtx ctx{
      objs, g.tin, g.dcel, faceValue, objOfFace, isContour, rejected, kPersistenceFrac * (*mm.second - *mm.first), 0};
  attachPolarity(ctx, FloodPolarity::Deep);
  attachPolarity(ctx, FloodPolarity::Shallow);
}

struct QueryRef
{
  int obj = kNoId;
  bool isBank = true;
};

// Ring-less objects only: a ring object takes its soundings from the loop assignment below.
void addQuery(const Obj &o, bool isBank, std::vector<ExtremumQuery> &queries, std::vector<QueryRef> &refs, int oi)
{
  ExtremumQuery q;
  q.seed = o.seed;
  q.level = o.level;
  q.isBank = isBank;
  q.radius = kLocalRadius * o.scale;
  queries.push_back(q);
  refs.push_back(QueryRef{oi, isBank});
}

int primaryKind(const Obj &o)
{
  for (const int k : {o.kindSound, o.kindLoop, o.kindPocket, o.kindMerge})
  {
    if (k != 0)
    {
      return k;
    }
  }
  return 0;
}

bool kindConflict(const Obj &o)
{
  if (o.conflictMerge || o.conflictSound)
  {
    return true;
  }
  int first = 0;
  for (const int k : {o.kindSound, o.kindLoop, o.kindPocket, o.kindMerge})
  {
    if (k == 0)
    {
      continue;
    }
    if (first == 0)
    {
      first = k;
    }
    else if (k != first)
    {
      return true;
    }
  }
  return false;
}

bool signDisagrees(const Obj &o, int sign)
{
  for (const int k : {o.kindLoop, o.kindPocket, o.kindMerge})
  {
    if (k != 0 && k != sign)
    {
      return true;
    }
  }
  return false;
}

// At most one sounding per side and object. Both sides visible = ambiguity, not an extremum.
void applyOneObject(Obj &o, int bankIdx, int pitIdx, const SparseChart &chart)
{
  if (o.conflictSound || o.conflictMerge)
  {
    return; // contradictory evidence already recorded: no extremum is claimed
  }
  if (bankIdx >= 0 && pitIdx >= 0)
  {
    o.conflictSound = true; // both sides: the extremum is not claimed
    return;
  }
  const int idx = bankIdx >= 0 ? bankIdx : pitIdx;
  if (idx < 0)
  {
    return;
  }
  const int sign = bankIdx >= 0 ? 1 : -1;
  if (signDisagrees(o, sign))
  {
    o.conflictSound = true;
    return;
  }
  const Sounding &s = chart.soundings[static_cast<std::size_t>(idx)];
  o.kindSound = sign;
  o.hasExtremum = true;
  o.extremum = s.pos;
  o.extremumDepth = s.depth;
  o.soundingId = idx;
  o.ampMax = std::fabs(s.depth - o.level);
}

// The sounding is the extremum of at most one object: the tightest support keeps it, ties go to
// the lower object index (deterministic).
struct Claim
{
  int sounding = kNoId;
  int obj = kNoId;
  bool bank = true;
};

void resolveDuplicateClaims(std::vector<Claim> &claims, const std::vector<Obj> &objs, std::vector<int> &bank,
                            std::vector<int> &pit)
{
  std::sort(claims.begin(), claims.end(),
            [&](const Claim &a, const Claim &b)
            {
              if (a.sounding != b.sounding)
              {
                return a.sounding < b.sounding;
              }
              const double sa = objs[static_cast<std::size_t>(a.obj)].scale;
              const double sb = objs[static_cast<std::size_t>(b.obj)].scale;
              return sa != sb ? sa < sb : a.obj < b.obj;
            });
  for (std::size_t i = 0; i < claims.size(); ++i)
  {
    const bool loser = i > 0 && claims[i - 1].sounding == claims[i].sounding;
    if (loser)
    {
      (claims[i].bank ? bank : pit)[static_cast<std::size_t>(claims[i].obj)] = kNoId;
    }
  }
}

bool pointInFace(const TinField &tin, int f, Point p)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  const int d1 = orient2d(a, b, p);
  const int d2 = orient2d(b, c, p);
  const int d3 = orient2d(c, a, p);
  return (d1 >= 0 && d2 >= 0 && d3 >= 0) || (d1 <= 0 && d2 <= 0 && d3 <= 0);
}

// An anchor must belong to the object's own support: inside its ring, or inside one of its faces.
bool soundingInSupport(const Obj &o, const TinField &tin, Point p)
{
  if (o.hasRing)
  {
    return pointInLoop(o.ring, p);
  }
  for (const int f : o.faces)
  {
    if (pointInFace(tin, f, p))
    {
      return true;
    }
  }
  return false;
}

// The ordered admissible list is filtered by the object's own support BEFORE the extremum is
// taken: rejecting the global winner afterwards would lose the peak inside the support.
int firstInSupport(const std::vector<int> &hits, const Obj &o, const TinField &tin, const SparseChart &chart)
{
  for (const int si : hits)
  {
    if (soundingInSupport(o, tin, chart.soundings[static_cast<std::size_t>(si)].pos))
    {
      return si;
    }
  }
  return kNoId;
}

// The loop already assigned each sounding to its innermost containing ring. Containment is
// membership, so seed visibility must not discard an interior mark (review of #251).
void loopClaims(const LoopRec &l, const SparseChart &chart, int &bank, int &pit)
{
  if (l.minSounding != kNoId && chart.soundings[static_cast<std::size_t>(l.minSounding)].depth < l.level)
  {
    bank = l.minSounding;
  }
  if (l.maxSounding != kNoId && chart.soundings[static_cast<std::size_t>(l.maxSounding)].depth > l.level)
  {
    pit = l.maxSounding;
  }
}

void buildQueries(const std::vector<Obj> &objs, std::vector<ExtremumQuery> &queries, std::vector<QueryRef> &refs)
{
  for (int oi = 0; oi < static_cast<int>(objs.size()); ++oi)
  {
    const Obj &o = objs[static_cast<std::size_t>(oi)];
    if (o.hasRing && o.loopId >= 0)
    {
      continue; // ring objects take their soundings from the loop assignment
    }
    const int k = primaryKind(o);
    if (k >= 0)
    {
      addQuery(o, true, queries, refs, oi);
    }
    if (k <= 0)
    {
      addQuery(o, false, queries, refs, oi);
    }
  }
}

void ringClaims(const std::vector<Obj> &objs, const std::vector<LoopRec> &loops, const SparseChart &chart,
                std::vector<int> &bank, std::vector<int> &pit)
{
  for (std::size_t oi = 0; oi < objs.size(); ++oi)
  {
    const Obj &o = objs[oi];
    if (!o.hasRing || o.loopId < 0)
    {
      continue;
    }
    const LoopRec &l = loops[static_cast<std::size_t>(o.loopId)];
    if (!o.drying) // drying rings are classified as island / drying shoal, not as extrema
    {
      loopClaims(l, chart, bank[oi], pit[oi]);
    }
  }
}

void addClaims(int oi, int bankIdx, int pitIdx, std::vector<Claim> &claims)
{
  if (bankIdx >= 0)
  {
    claims.push_back(Claim{bankIdx, oi, true});
  }
  if (pitIdx >= 0)
  {
    claims.push_back(Claim{pitIdx, oi, false});
  }
}

void attachExtrema(std::vector<Obj> &objs, const std::vector<LoopRec> &loops, const TinField &tin,
                   const SparseChart &chart)
{
  std::vector<int> bank(objs.size(), kNoId);
  std::vector<int> pit(objs.size(), kNoId);
  std::vector<ExtremumQuery> queries;
  std::vector<QueryRef> refs;
  buildQueries(objs, queries, refs);
  ringClaims(objs, loops, chart, bank, pit);
  const std::vector<std::vector<int>> visible = visibleSoundingsByExtremeness(chart, queries);
  for (std::size_t qi = 0; qi < refs.size(); ++qi)
  {
    const QueryRef &r = refs[qi];
    const int si = firstInSupport(visible[qi], objs[static_cast<std::size_t>(r.obj)], tin, chart);
    if (si >= 0)
    {
      (r.isBank ? bank : pit)[static_cast<std::size_t>(r.obj)] = si;
    }
  }
  std::vector<Claim> claims;
  for (int oi = 0; oi < static_cast<int>(objs.size()); ++oi)
  {
    addClaims(oi, bank[static_cast<std::size_t>(oi)], pit[static_cast<std::size_t>(oi)], claims);
  }
  resolveDuplicateClaims(claims, objs, bank, pit);
  for (std::size_t oi = 0; oi < objs.size(); ++oi)
  {
    applyOneObject(objs[oi], bank[oi], pit[oi], chart);
  }
}

// Common base of a record made from a rejected branch: the core is the support and the branch is
// the provenance. The caller decides whether it is a rescued bank or a weak record.
Obj fromRejectedBranch(const RejectedBranch &rb, const TinField &tin)
{
  Obj o;
  o.faces = rb.faces;
  o.level = rb.level;
  o.scale = regionScale(tin, o.faces);
  o.mergeId = rb.branch;
  o.kindMerge = rb.sign;
  return o;
}

// A bank is safety-critical and preferentially preserved (ticket #251, GEOMORPH_PRINCIPLES P-ba1):
// when the merge saddle is the isobath itself, the soundings around the crest can still measure the
// closure. The crest is the most extreme chart sounding vertex of the branch core and its TIN star -
// every edge-adjacent vertex - is the neighbourhood, so no radius and no depth threshold enter.
// A star-closed crest is a bank. A crest that stands out among the soundings only (some contour
// vertex is more extreme) becomes an explicit weak record carrying its sounding. Anything else
// leaves the sounding in weakSoundings for #118/#252.
//
// Pits are not rescued this way. On AU5HIN01 every pool of the river chain is a star maximum, so
// star closure cannot separate a pool from the next undulation of a channel; a pit still needs a
// measured saddle. Its rejected soundings are listed in weakSoundings instead.
struct RejectedVerdict
{
  int vertex = kNoId;
  int sounding = kNoId;
  StarVerdict star;
  bool hull = false;
};

// Per rejected branch: which sounding is its crest, whether the star around it is closed, and
// whether its core touches the domain boundary. Pits are judged for the sounding only.
std::vector<RejectedVerdict> judgeRejected(const std::vector<RejectedBranch> &rejected, const StarGraph &g)
{
  std::vector<RejectedVerdict> out(rejected.size());
  for (std::size_t i = 0; i < rejected.size(); ++i)
  {
    const RejectedBranch &rb = rejected[i];
    const int v = extremeVertex(g.tin, rb.faces, rb.sign, true, g.soundingOfVertex);
    if (v < 0)
    {
      continue;
    }
    out[i].vertex = v;
    out[i].sounding = g.soundingOfVertex[static_cast<std::size_t>(v)];
    if (rb.sign < 0)
    {
      continue; // pits are not rescued by the star; the sounding stays recoverable in weakSoundings
    }
    out[i].star = starVerdict(g, v, rb.sign);
    out[i].hull = touchesBoundary(g.dcel, rb.faces);
  }
  return out;
}

std::vector<char> claimedSoundings(const std::vector<Obj> &objs, std::size_t nSoundings)
{
  std::vector<char> claimed(nSoundings, 0);
  for (const Obj &o : objs)
  {
    if (o.hasExtremum && o.soundingId >= 0)
    {
      claimed[static_cast<std::size_t>(o.soundingId)] = 1;
    }
  }
  return claimed;
}

// Shared state of the two record emitters below.
struct BankEmit
{
  std::vector<Obj> &objs;
  const std::vector<RejectedBranch> &rejected;
  const std::vector<RejectedVerdict> &verdicts;
  const StarGraph &graph;
  const SparseChart &chart;
  std::vector<char> &claimed;
};

// A crest surrounded by deeper water on every side is a bank even when its saddle is a chord.
void emitRescuedBanks(BankEmit &e)
{
  for (std::size_t i = 0; i < e.rejected.size(); ++i)
  {
    const RejectedVerdict &vd = e.verdicts[i];
    if (e.rejected[i].sign < 0 || vd.sounding < 0 || !vd.star.closedAll || vd.hull ||
        e.claimed[static_cast<std::size_t>(vd.sounding)] != 0)
    {
      continue;
    }
    Obj o = fromRejectedBranch(e.rejected[i], e.graph.tin);
    o.seed = e.chart.soundings[static_cast<std::size_t>(vd.sounding)].pos;
    const double z = e.graph.tin.depth[static_cast<std::size_t>(vd.vertex)];
    o.hasExtremum = true;
    o.extremum = o.seed;
    o.extremumDepth = z;
    o.kindSound = e.rejected[i].sign;
    o.soundingId = vd.sounding;
    o.ampMax = std::fabs(z - e.rejected[i].level);
    e.claimed[static_cast<std::size_t>(vd.sounding)] = 1;
    e.objs.push_back(std::move(o));
  }
}

// A crest that only stands out among the soundings is an explicit weak record carrying its
// sounding: it claims no extremum. Pits never get one (a pool chain would return as records).
void emitWeakBankRecords(BankEmit &e)
{
  for (std::size_t i = 0; i < e.rejected.size(); ++i)
  {
    const RejectedVerdict &vd = e.verdicts[i];
    if (e.rejected[i].sign < 0 || vd.sounding < 0 || e.claimed[static_cast<std::size_t>(vd.sounding)] != 0 ||
        !vd.star.closedSoundings)
    {
      continue;
    }
    Obj o = fromRejectedBranch(e.rejected[i], e.graph.tin);
    o.seed = e.chart.soundings[static_cast<std::size_t>(vd.sounding)].pos;
    o.soundingId = vd.sounding;
    o.ampMax = ampBoundFromLevels(e.chart, o.level, e.rejected[i].sign);
    e.claimed[static_cast<std::size_t>(vd.sounding)] = 1;
    e.objs.push_back(std::move(o));
  }
}

// Soundings behind rejected branches that no record carries: channel/thalweg evidence for
// #118/#252. Sorted and unique, one entry per sounding.
void collectWeakSoundings(const std::vector<RejectedVerdict> &verdicts, std::vector<char> &claimed,
                          std::vector<int> &weakSoundings)
{
  for (const RejectedVerdict &vd : verdicts)
  {
    if (vd.sounding >= 0 && claimed[static_cast<std::size_t>(vd.sounding)] == 0)
    {
      weakSoundings.push_back(vd.sounding);
      claimed[static_cast<std::size_t>(vd.sounding)] = 1;
    }
  }
  std::sort(weakSoundings.begin(), weakSoundings.end());
}

// A bank is safety-critical and preferentially preserved (ticket #251, GEOMORPH_PRINCIPLES P-ba1):
// when the merge saddle is the isobath itself, the soundings around the crest can still measure the
// closure. The crest is the most extreme chart sounding vertex of the branch core and its TIN star -
// every edge-adjacent vertex - is the neighbourhood, so no radius and no depth threshold enter.
// Pits are not rescued this way. On AU5HIN01 every pool of the river chain is a star maximum, so
// star closure cannot separate a pool from the next undulation of a channel; a pit still needs a
// measured saddle. Its rejected soundings are listed in weakSoundings instead.
void rescueBanks(std::vector<Obj> &objs, const std::vector<RejectedBranch> &rejected, const StarGraph &g,
                 const SparseChart &chart, LandformObjectSet &set)
{
  const std::vector<RejectedVerdict> verdicts = judgeRejected(rejected, g);
  std::vector<char> claimed = claimedSoundings(objs, chart.soundings.size());
  BankEmit e{objs, rejected, verdicts, g, chart, claimed};
  const std::size_t before = objs.size();
  emitRescuedBanks(e);
  const int rescued = static_cast<int>(objs.size() - before);
  emitWeakBankRecords(e);
  set.weakBranches = static_cast<int>(rejected.size()) - rescued;
  collectWeakSoundings(verdicts, claimed, set.weakSoundings);
}

// A flat pocket alone is a bend triangle: an artefact of triangulating the isobath, not a bank or
// a pit. It supports an object, it does not create one. Kept only when a ring, a merge branch, a
// measured sounding or a wall already made the object more than a pocket.
bool pocketOnly(const Obj &o)
{
  return o.pocketId >= 0 && !o.hasRing && o.mergeId < 0 && o.soundingId < 0 && !o.wallAdjacent;
}

// Drying ground for a ring-less object, by the same rule the ring path applies (P-ba2): the sign
// evidence decides first. A deep object with a submerged extremum is a pool; a shallow object whose
// support sits at or above the drying line is intertidal ground. Only a ring can enclose charted
// land, so a ring-less drying record is a drying shoal, never an island. Pocket-only records are
// not classified here: they are weak evidence or the suppressed wall record, kept as they are.
void classifyDryingRingless(Obj &o, const SparseChart &chart)
{
  if (o.hasRing || o.level > 0.0 || o.conflictSound || o.conflictMerge)
  {
    return; // the ring path already classified this object
  }
  if (o.pocketId >= 0 && o.mergeId < 0 && o.soundingId < 0)
  {
    return;
  }
  const int kind = primaryKind(o);
  if (kind < 0 && (!o.hasExtremum || o.extremumDepth > 0.0))
  {
    return; // a pool whose floor is submerged, or a deep that is not measured
  }
  if (kind == 0 && !pointInLand(chart.land, o.seed))
  {
    return; // evidence for neither side
  }
  o.drying = true;
}

void markDepare(std::vector<Obj> &objs, const SparseChart &chart)
{
  if (chart.depare.empty())
  {
    return;
  }
  const DepareIndex index(chart.depare, quantizerFromChart(chart), 100.0);
  for (Obj &o : objs)
  {
    o.depare = index.containing(o.seed).has_value();
  }
}

LandformEvidence evidenceOf(const Obj &o)
{
  if (o.hasExtremum)
  {
    return LandformEvidence::SourceExtremum;
  }
  if (o.hasRing)
  {
    return LandformEvidence::ClosedContourContainment;
  }
  if (o.pocketId >= 0 || o.loopId >= 0)
  {
    return LandformEvidence::PartialContourOrFlatPocket;
  }
  if (o.mergeId >= 0)
  {
    return LandformEvidence::GeometryOnly;
  }
  return LandformEvidence::Insufficient;
}

// State precedence, declared once: conflicting evidence > measured anchor > wall-severed support >
// plain candidate. A wall-adjacent object with an independent visible anchor stays Anchored but
// keeps wallAdjacent = true and a lower confidence.
LandformState stateOf(const Obj &o, bool conflict)
{
  if (conflict)
  {
    return LandformState::Ambiguous;
  }
  if (o.hasExtremum)
  {
    return LandformState::Anchored;
  }
  if (o.wallAdjacent)
  {
    return LandformState::Suppressed;
  }
  return LandformState::Candidate;
}

double evidenceBase(LandformEvidence e)
{
  switch (e)
  {
  case LandformEvidence::SourceExtremum:
    return 0.8;
  case LandformEvidence::ClosedContourContainment:
    return 0.5;
  case LandformEvidence::PartialContourOrFlatPocket:
    return 0.35;
  case LandformEvidence::GeometryOnly:
    return 0.2;
  case LandformEvidence::Insufficient:
    break;
  }
  return 0.05;
}

// Chart practice is asymmetric (HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST §B): banks are safety-critical
// and preserved, small pits may be generalized away. A pit therefore needs at least as much support
// as a bank: without closed containment its confidence is reduced.
constexpr double kPitWithoutRingPenalty = 0.1;

double confidenceOf(const Obj &o, LandformEvidence ev, bool conflict)
{
  double c = evidenceBase(ev);
  c += (o.hasRing && o.hasExtremum) ? 0.05 : 0.0;
  c += o.mergeId >= 0 ? 0.05 : 0.0;
  c -= o.wallAdjacent ? 0.25 : 0.0;
  c -= conflict ? 0.4 : 0.0;
  c -= primaryKind(o) == 0 ? 0.15 : 0.0;
  c -= (primaryKind(o) < 0 && !o.hasRing) ? kPitWithoutRingPenalty : 0.0;
  return std::clamp(c, 0.0, 1.0);
}

// Drying rings carry their own kind: a charted island or an intertidal shoal, never a bank.
LandformKind exportedKind(const Obj &o)
{
  if (o.drying)
  {
    return o.island ? LandformKind::Island : LandformKind::DryingShoal;
  }
  return kindOfSign(primaryKind(o));
}

LandformObject exportObj(const Obj &o)
{
  LandformObject r;
  const bool conflict = kindConflict(o);
  r.kind = exportedKind(o);
  r.evidence = evidenceOf(o);
  r.state = stateOf(o, conflict);
  r.faces = o.faces;
  r.seed = o.seed;
  r.hasExtremum = o.hasExtremum;
  r.extremum = o.extremum;
  r.extremumDepth = o.extremumDepth;
  r.hasRing = o.hasRing;
  r.ringLevel = o.ringLevel;
  r.ring = o.ring;
  r.level = o.level;
  r.amplitudeKnown = o.hasExtremum;
  r.ampMin = o.hasExtremum ? std::fabs(o.extremumDepth - o.level) : 0.0;
  r.ampMax = o.ampMax;
  r.wallAdjacent = o.wallAdjacent;
  r.confidence = confidenceOf(o, r.evidence, conflict);
  r.provenance.sounding = o.soundingId;
  r.provenance.contourLoop = o.loopId;
  r.provenance.flatPocket = o.pocketId;
  r.provenance.mergeBranch = o.mergeId;
  r.provenance.depareProposed = o.depare;
  return r;
}

void countInto(LandformObjectSet &set)
{
  for (const LandformObject &o : set.objects)
  {
    set.banks += o.kind == LandformKind::Bank ? 1 : 0;
    set.pits += o.kind == LandformKind::Pit ? 1 : 0;
    set.dryingShoals += o.kind == LandformKind::DryingShoal ? 1 : 0;
    set.islands += o.kind == LandformKind::Island ? 1 : 0;
    set.unknown += o.kind == LandformKind::Unknown ? 1 : 0;
    set.anchored += o.state == LandformState::Anchored ? 1 : 0;
    set.candidates += o.state == LandformState::Candidate ? 1 : 0;
    set.ambiguous += o.state == LandformState::Ambiguous ? 1 : 0;
    set.suppressed += o.state == LandformState::Suppressed ? 1 : 0;
  }
}

// Export the consolidated records: weak pocket-only evidence stays out of the list but is counted.
// Fill the exported records of a set that already carries the weak-evidence counters.
void exportInto(LandformObjectSet &set, const std::vector<Obj> &objs)
{
  for (const Obj &o : objs)
  {
    if (pocketOnly(o))
    {
      ++set.weakPockets;
      continue;
    }
    set.objects.push_back(exportObj(o));
  }
  std::stable_sort(
      set.objects.begin(), set.objects.end(), [](const LandformObject &a, const LandformObject &b)
      { return std::tie(a.seed.x, a.seed.y, a.kind, a.evidence) < std::tie(b.seed.x, b.seed.y, b.kind, b.evidence); });
  for (int i = 0; i < static_cast<int>(set.objects.size()); ++i)
  {
    set.objects[static_cast<std::size_t>(i)].id = i;
  }
  countInto(set);
}

} // namespace

LandformObjectSet detectLandformObjects(const TinField &tin, const Dcel &dcel, const SparseChart &chart)
{
  if (tin.ct.mesh.triangles.empty())
  {
    return {}; // no data, or too few soundings to span a triangle: no forms
  }
  std::vector<Obj> objs = objectsFromPockets(collectPockets(tin, dcel));
  const std::vector<LoopRec> loops = collectLoops(chart);
  attachLoops(objs, loops, chart);
  const std::vector<int> soundingOfVertex = soundingsOfVertices(tin, chart);
  const std::vector<int> outgoing = outgoingHalfEdge(dcel);
  const StarGraph graph{tin, dcel, soundingOfVertex, outgoing};
  std::vector<RejectedBranch> rejected;
  attachMergeBranches(objs, graph, faceValues(tin), rejected);
  attachExtrema(objs, loops, tin, chart);
  LandformObjectSet set;
  rescueBanks(objs, rejected, graph, chart, set);
  for (Obj &o : objs)
  {
    classifyDryingRingless(o, chart);
  }
  markDepare(objs, chart);
  exportInto(set, objs);
  return set;
}

} // namespace leadline
