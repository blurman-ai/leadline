#include "geomorph/bank_pit.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>

#include "dcel_ops.h"
#include "geomorph/flat_correct.h"
#include "predicates.h"

namespace leadline
{

namespace
{

// Third vertex of face, not equal to o and d.
int thirdVertex(const Triangle &t, int o, int d)
{
  return (t.a != o && t.a != d) ? t.a : ((t.b != o && t.b != d) ? t.b : t.c);
}

// Mean depth of apexes of neighbor faces (via non-wall/non-constrained edges), different from level.
// Returns {sum, count}.
std::pair<double, int> neighborApexDepth(const TinField &tin, const Dcel &dcel, int face, double level)
{
  const std::vector<HalfEdge> &he = dcel.halfEdges;
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  double sum = 0.0;
  int n = 0;
  for (int e = 0; e < 3; ++e)
  {
    const int h = 3 * face + e;
    const HalfEdge &edge = he[static_cast<std::size_t>(h)];
    if (edge.twin < 0 || edge.constrained || edge.wall)
    {
      continue; // wall/contour environment not counted
    }
    const int nf = he[static_cast<std::size_t>(edge.twin)].face;
    const int o = edge.origin;
    const int d = halfEdgeDest(dcel, h);
    const int apex = thirdVertex(tris[static_cast<std::size_t>(nf)], o, d);
    const double z = tin.depth[static_cast<std::size_t>(apex)];
    if (z != level)
    {
      sum += z;
      ++n;
    }
  }
  return {sum, n};
}

} // namespace

std::vector<FlatFeature> detectFlatFeatures(const TinField &tin, const Dcel &dcel)
{
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  std::vector<FlatFeature> out;
  for (int f = 0; f < static_cast<int>(tris.size()); ++f)
  {
    const Triangle &t = tris[static_cast<std::size_t>(f)];
    if (!isFlatFace(tin, f))
    {
      continue;
    }
    const double level = tin.depth[static_cast<std::size_t>(t.a)];
    const std::pair<double, int> nbr = neighborApexDepth(tin, dcel, f, level);
    if (nbr.second == 0)
    {
      continue; // environment all same level — don't classify
    }
    const double mean = nbr.first / nbr.second;
    out.push_back(FlatFeature{f, level, mean > level, mean - level > 0 ? mean - level : level - mean});
  }
  return out;
}

namespace
{

// Exact "proper" segment intersection p1p2 × p3p4 (tangency/collinearity — NOT intersection).
// Edges incident to shared endpoint (face vertex) give orient2d=0 and don't block — that's intended.
bool segmentsCross(const Point &p1, const Point &p2, const Point &p3, const Point &p4)
{
  const int d1 = orient2d(p3, p4, p1);
  const int d2 = orient2d(p3, p4, p2);
  const int d3 = orient2d(p1, p2, p3);
  const int d4 = orient2d(p1, p2, p4);
  return d1 != 0 && d2 != 0 && d3 != 0 && d4 != 0 && (d1 > 0) != (d2 > 0) && (d3 > 0) != (d4 > 0);
}

// Spatial grid: contour segments and soundings by cell — O(local) search instead of O(all)
// (banks on real charts: thousands of segments × thousands of soundings = hang). Conservative binning
// (segment into each cell of its bbox) → result IDENTICAL to brute-force, but few candidates.
struct Grid
{
  double cell = 1.0;
  std::int64_t ox = 0;
  std::int64_t oy = 0;
  int nx = 1;
  int ny = 1;
  std::vector<Segment> segs;
  std::vector<std::vector<int>> segBin;
  std::vector<std::vector<int>> sndBin; // indices into chart.soundings
};

int cellOf(double v, double org, double cell, int n)
{
  const long c = static_cast<long>((v - org) / cell);
  return c < 0 ? 0 : (c >= n ? n - 1 : static_cast<int>(c));
}

void binBbox(std::vector<std::vector<int>> &bin, const Grid &g, const Point &a, const Point &b, int idx)
{
  for (int cy = cellOf(static_cast<double>(std::min(a.y, b.y)), static_cast<double>(g.oy), g.cell, g.ny);
       cy <= cellOf(static_cast<double>(std::max(a.y, b.y)), static_cast<double>(g.oy), g.cell, g.ny); ++cy)
  {
    for (int cx = cellOf(static_cast<double>(std::min(a.x, b.x)), static_cast<double>(g.ox), g.cell, g.nx);
         cx <= cellOf(static_cast<double>(std::max(a.x, b.x)), static_cast<double>(g.ox), g.cell, g.nx); ++cx)
    {
      bin[static_cast<std::size_t>(cy * g.nx + cx)].push_back(idx);
    }
  }
}

struct Bounds
{
  double lo[2] = {1e18, 1e18};
  double hi[2] = {-1e18, -1e18};
};

// Collect contour segments into g.segs and bounds of all points (segments + soundings).
Bounds collectSegs(const SparseChart &chart, Grid &g)
{
  Bounds b;
  const auto upd = [&](const Point &p)
  {
    b.lo[0] = std::min(b.lo[0], static_cast<double>(p.x));
    b.lo[1] = std::min(b.lo[1], static_cast<double>(p.y));
    b.hi[0] = std::max(b.hi[0], static_cast<double>(p.x));
    b.hi[1] = std::max(b.hi[1], static_cast<double>(p.y));
  };
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      g.segs.push_back(s);
      upd(s.a);
      upd(s.b);
    }
  }
  for (const Sounding &s : chart.soundings)
  {
    upd(s.pos);
  }
  return b;
}

// Bounds + cell size (~extent/256) + empty bins. Filling — buildGrid.
Grid initGrid(const SparseChart &chart)
{
  Grid g;
  const Bounds b = collectSegs(chart, g);
  if (b.hi[0] >= b.lo[0])
  {
    g.cell = std::max(1.0, std::max(b.hi[0] - b.lo[0], b.hi[1] - b.lo[1]) / 256.0);
    g.ox = static_cast<std::int64_t>(b.lo[0]);
    g.oy = static_cast<std::int64_t>(b.lo[1]);
    g.nx = cellOf(b.hi[0], b.lo[0], g.cell, 1 << 30) + 1;
    g.ny = cellOf(b.hi[1], b.lo[1], g.cell, 1 << 30) + 1;
  }
  g.segBin.assign(static_cast<std::size_t>(g.nx * g.ny), {});
  g.sndBin.assign(static_cast<std::size_t>(g.nx * g.ny), {});
  return g;
}

Grid buildGrid(const SparseChart &chart)
{
  Grid g = initGrid(chart);
  for (int i = 0; i < static_cast<int>(g.segs.size()); ++i)
  {
    binBbox(g.segBin, g, g.segs[static_cast<std::size_t>(i)].a, g.segs[static_cast<std::size_t>(i)].b, i);
  }
  for (int i = 0; i < static_cast<int>(chart.soundings.size()); ++i)
  {
    const Point &p = chart.soundings[static_cast<std::size_t>(i)].pos;
    binBbox(g.sndBin, g, p, p, i);
  }
  return g;
}

// Visibility via grid: segment from→to doesn't cross contour edges. Candidates — segments from cells of bbox
// of segment (conservative). Duplicate tests of one segment allowed (correctness preserved).
bool visibleTo(const Grid &g, const Point &from, const Point &to)
{
  const int cx0 = cellOf(static_cast<double>(std::min(from.x, to.x)), static_cast<double>(g.ox), g.cell, g.nx);
  const int cx1 = cellOf(static_cast<double>(std::max(from.x, to.x)), static_cast<double>(g.ox), g.cell, g.nx);
  const int cy0 = cellOf(static_cast<double>(std::min(from.y, to.y)), static_cast<double>(g.oy), g.cell, g.ny);
  const int cy1 = cellOf(static_cast<double>(std::max(from.y, to.y)), static_cast<double>(g.oy), g.cell, g.ny);
  for (int cy = cy0; cy <= cy1; ++cy)
  {
    for (int cx = cx0; cx <= cx1; ++cx)
    {
      for (const int si : g.segBin[static_cast<std::size_t>(cy * g.nx + cx)])
      {
        const Segment &s = g.segs[static_cast<std::size_t>(si)];
        if (segmentsCross(from, to, s.a, s.b))
        {
          return false;
        }
      }
    }
  }
  return true;
}

// Is target visible from at least ONE face vertex (incident contour edges don't block — shared endpoint).
bool visibleFromFace(const Grid &g, const TinField &tin, int face, const Point &target)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  for (const int vi : {t.a, t.b, t.c})
  {
    if (visibleTo(g, v[static_cast<std::size_t>(vi)], target))
    {
      return true;
    }
  }
  return false;
}

double centroidDist2(const TinField &tin, int face, Point p)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const double cx = static_cast<double>(v[static_cast<std::size_t>(t.a)].x + v[static_cast<std::size_t>(t.b)].x +
                                        v[static_cast<std::size_t>(t.c)].x) /
                    3;
  const double cy = static_cast<double>(v[static_cast<std::size_t>(t.a)].y + v[static_cast<std::size_t>(t.b)].y +
                                        v[static_cast<std::size_t>(t.c)].y) /
                    3;
  const double dx = cx - static_cast<double>(p.x);
  const double dy = cy - static_cast<double>(p.y);
  return dx * dx + dy * dy;
}

double faceMaxEdge2(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const auto d2 = [](const Point &a, const Point &b)
  {
    const double dx = static_cast<double>(a.x - b.x);
    const double dy = static_cast<double>(a.y - b.y);
    return dx * dx + dy * dy;
  };
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  return std::max({d2(a, b), d2(b, c), d2(c, a)});
}

// "Sounding must be nearby": within kLocalRadius of face's own edges (scale-relative, not
// absolute threshold). Without local sounding, flat face is NOT bank (042: nothing to lift).
constexpr double kLocalRadius = 3.0;

double faceCx(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return static_cast<double>(v[static_cast<std::size_t>(t.a)].x + v[static_cast<std::size_t>(t.b)].x +
                             v[static_cast<std::size_t>(t.c)].x) /
         3.0;
}
double faceCy(const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return static_cast<double>(v[static_cast<std::size_t>(t.a)].y + v[static_cast<std::size_t>(t.b)].y +
                             v[static_cast<std::size_t>(t.c)].y) /
         3.0;
}

// SHOAL-BIAS extreme VISIBLE LOCAL sounding on right side: for bank — SHALLOWEST (min
// depth), for pit — DEEPEST (max depth), not nearest — can't average/cut safe shoal
// (Calder & Mayer 2003 CUBE; IHO S-44; see DECISIONS 2026-06-21). Locality (cap by radius) and visibility
// (one monotone strip, 059 B4) remain filters "which sounding legitimately links"; among those that pass,
// take extremum by depth. Candidates — from cells of cap-bbox (grid), visibility (expensive) — last.
// Result identical to brute-force. No such sounding → nullopt (not bank, don't invent).
std::optional<double> shoalVisible(const Grid &g, const SparseChart &chart, const TinField &tin, const FlatFeature &f)
{
  const double cap = kLocalRadius * kLocalRadius * faceMaxEdge2(tin, f.face);
  const double r = kLocalRadius * std::sqrt(faceMaxEdge2(tin, f.face));
  const double cx = faceCx(tin, f.face);
  const double cy = faceCy(tin, f.face);
  std::optional<double> best;
  for (int cyi = cellOf(cy - r, static_cast<double>(g.oy), g.cell, g.ny);
       cyi <= cellOf(cy + r, static_cast<double>(g.oy), g.cell, g.ny); ++cyi)
  {
    for (int cxi = cellOf(cx - r, static_cast<double>(g.ox), g.cell, g.nx);
         cxi <= cellOf(cx + r, static_cast<double>(g.ox), g.cell, g.nx); ++cxi)
    {
      for (const int si : g.sndBin[static_cast<std::size_t>(cyi * g.nx + cxi)])
      {
        const Sounding &s = chart.soundings[static_cast<std::size_t>(si)];
        // edge support — not observation (095); shoal-bias: bank → shallowest, pit → deepest
        const bool side = f.isBank ? (s.depth < f.level) : (s.depth > f.level);
        const bool moreExtreme = !best || (f.isBank ? (s.depth < *best) : (s.depth > *best));
        if (s.role == SoundingRole::NeatlineSupport || !side || !moreExtreme ||
            centroidDist2(tin, f.face, s.pos) > cap || !visibleFromFace(g, tin, f.face, s.pos))
        {
          continue;
        }
        best = s.depth;
      }
    }
  }
  return best;
}

// Shoal-bias extremum among visible soundings around a seed point: bank -> shallowest, pit ->
// deepest. Neatline support is not an observation; the distance cap keeps the search local.
// Collect all admissible soundings, then order them by extremeness: a support restriction applied
// by the caller must see the next candidate, not only the global winner.
void collectAdmissible(const Grid &g, const SparseChart &chart, const ExtremumQuery &q, std::vector<int> &out)
{
  if (q.radius < 0.0)
  {
    return;
  }
  const double cap = q.radius * q.radius;
  for (int cy = cellOf(static_cast<double>(q.seed.y) - q.radius, static_cast<double>(g.oy), g.cell, g.ny);
       cy <= cellOf(static_cast<double>(q.seed.y) + q.radius, static_cast<double>(g.oy), g.cell, g.ny); ++cy)
  {
    for (int cx = cellOf(static_cast<double>(q.seed.x) - q.radius, static_cast<double>(g.ox), g.cell, g.nx);
         cx <= cellOf(static_cast<double>(q.seed.x) + q.radius, static_cast<double>(g.ox), g.cell, g.nx); ++cx)
    {
      for (const int si : g.sndBin[static_cast<std::size_t>(cy * g.nx + cx)])
      {
        const Sounding &s = chart.soundings[static_cast<std::size_t>(si)];
        const bool side = q.isBank ? (s.depth < q.level) : (s.depth > q.level);
        if (s.role == SoundingRole::NeatlineSupport || !side || (q.ring != nullptr && !pointInLoop(*q.ring, s.pos)) ||
            dist2(q.seed, s.pos) > cap || !visibleTo(g, q.seed, s.pos))
        {
          continue;
        }
        out.push_back(si);
      }
    }
  }
}

void sortByExtremeness(std::vector<int> &hits, const SparseChart &chart, bool isBank)
{
  std::sort(hits.begin(), hits.end(),
            [&](int a, int b)
            {
              const double da = chart.soundings[static_cast<std::size_t>(a)].depth;
              const double db = chart.soundings[static_cast<std::size_t>(b)].depth;
              if (da != db)
              {
                return isBank ? da < db : da > db;
              }
              return a < b;
            });
}

std::array<double, 3> baryW(const TinField &tin, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  const auto det = [](const Point &p, const Point &x, const Point &y)
  {
    return static_cast<double>(x.x - p.x) * static_cast<double>(y.y - p.y) -
           static_cast<double>(x.y - p.y) * static_cast<double>(y.x - p.x);
  };
  const double d = det(a, b, c);
  return {det(q, b, c) / d, det(a, q, c) / d, det(a, b, q) / d};
}

// Does flat face level match a chart contour level? Only such a plane is a PST artifact (vertices
// ON isobath, Ware 1998). Plane from 3 soundings (level not multiple of interval) — measured bottom, not bank.
bool onContourLevel(const SparseChart &chart, double level)
{
  for (const Contour &c : chart.contours)
  {
    if (c.level == level)
    {
      return true;
    }
  }
  return false;
}

} // namespace

std::vector<BankLift> detectBankLifts(const TinField &tin, const Dcel &dcel, const SparseChart &chart)
{
  const Grid grid = buildGrid(chart);
  std::vector<BankLift> out;
  for (const FlatFeature &f : detectFlatFeatures(tin, dcel))
  {
    if (!onContourLevel(chart, f.level))
    {
      continue; // plane not on isobath (soundings) → not PST artifact, leave untouched
    }
    const std::optional<double> tgt = shoalVisible(grid, chart, tin, f);
    if (tgt)
    {
      out.push_back(BankLift{f.face, f.level, *tgt, f.isBank});
    }
  }
  return out;
}

std::vector<std::vector<int>> visibleSoundingsByExtremeness(const SparseChart &chart,
                                                            const std::vector<ExtremumQuery> &queries)
{
  const Grid grid = buildGrid(chart);
  std::vector<std::vector<int>> out;
  out.reserve(queries.size());
  for (const ExtremumQuery &q : queries)
  {
    out.emplace_back();
    collectAdmissible(grid, chart, q, out.back());
    sortByExtremeness(out.back(), chart, q.isBank);
  }
  return out;
}

std::vector<int> visibleExtremumSoundings(const SparseChart &chart, const std::vector<ExtremumQuery> &queries)
{
  const std::vector<std::vector<int>> all = visibleSoundingsByExtremeness(chart, queries);
  std::vector<int> out;
  out.reserve(all.size());
  for (const std::vector<int> &hits : all)
  {
    out.push_back(hits.empty() ? -1 : hits.front());
  }
  return out;
}

std::vector<Point> bankFootprint(const TinField &tin, const SparseChart &chart, int face, double level)
{
  const Grid grid = buildGrid(chart);
  std::set<std::pair<std::int64_t, std::int64_t>> seen;
  std::vector<Point> out;
  for (const Contour &c : chart.contours)
  {
    if (c.level != level)
    {
      continue;
    }
    for (const Segment &s : c.segments)
    {
      for (const Point &v : {s.a, s.b})
      {
        if (seen.insert({v.x, v.y}).second && visibleFromFace(grid, tin, face, v))
        {
          out.push_back(v);
        }
      }
    }
  }
  return out;
}

double bankDomeAt(const TinField &tin, const BankLift &lift, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(lift.face)];
  const std::array<double, 3> w = baryW(tin, lift.face, q);
  const double baseline = w[0] * tin.depth[static_cast<std::size_t>(t.a)] +
                          w[1] * tin.depth[static_cast<std::size_t>(t.b)] +
                          w[2] * tin.depth[static_cast<std::size_t>(t.c)];
  const double dome = 27.0 * w[0] * w[1] * w[2]; // peak 1 at centroid, 0 at edges
  return baseline + (lift.target - baseline) * dome;
}

namespace
{

// Parameter s of ray P(s)=center+s·dir (dir=q−center) intersection with edge ring[j]→ring[i], or 0 if no
// valid intersection (s≤0 / off edge / parallel). Ray·edge via 2×2 system.
double rayEdgeParam(Point center, double dx, double dy, const Point &pj, const Point &pi)
{
  const double ex = static_cast<double>(pi.x - pj.x);
  const double ey = static_cast<double>(pi.y - pj.y);
  const double denom = dx * ey - dy * ex; // crossproduct of ray and edge
  if (denom == 0.0)
  {
    return 0.0; // parallel
  }
  const double wx = static_cast<double>(pj.x - center.x);
  const double wy = static_cast<double>(pj.y - center.y);
  const double s = (wx * ey - wy * ex) / denom; // parameter along ray
  const double u = (wx * dy - wy * dx) / denom; // parameter along edge [0,1]
  return (s > 0.0 && u >= 0.0 && u <= 1.0) ? s : 0.0;
}

// Maximum parameter s of ray center→q (dir=q−center) exiting through ring boundary; 0 if no hit.
// Normalization: q corresponds to s=1, boundary — s=sMax ⇒ normalized radius t = 1/sMax.
double maxBoundaryParam(const std::vector<Point> &ring, Point center, double dx, double dy)
{
  double best = 0.0;
  const std::size_t m = ring.size();
  for (std::size_t i = 0, j = m - 1; i < m; j = i++)
  {
    best = std::max(best, rayEdgeParam(center, dx, dy, ring[j], ring[i]));
  }
  return best;
}

} // namespace

RegionDome buildRegionDome(const ContourLoop &loop, double amp)
{
  std::int64_t sx = 0;
  std::int64_t sy = 0;
  for (const Point &p : loop.ring)
  {
    sx += p.x;
    sy += p.y;
  }
  const auto n = static_cast<std::int64_t>(loop.ring.size());
  const Point center{n > 0 ? sx / n : 0, n > 0 ? sy / n : 0};
  return RegionDome{center, loop.level, amp > 0.0 ? amp : 0.0};
}

double regionDomeAt(const RegionDome &dome, const std::vector<Point> &ring, Point q)
{
  if (dome.amp <= 0.0 || !pointInLoop(ring, q))
  {
    return dome.level; // outside region / no lift — flat, untouched
  }
  const double dx = static_cast<double>(q.x - dome.center.x);
  const double dy = static_cast<double>(q.y - dome.center.y);
  double t = 0.0; // q==center → peak (t=0)
  if (dx != 0.0 || dy != 0.0)
  {
    const double sMax = maxBoundaryParam(ring, dome.center, dx, dy);
    if (sMax <= 0.0)
    {
      return dome.level; // ray found no boundary (degenerate) — untouched
    }
    t = 1.0 / sMax; // q at s=1, boundary at s=sMax ⇒ normalized radius
  }
  t = std::min(1.0, std::max(0.0, t));
  const double profile = (1.0 - t * t) * (1.0 - t * t); // flat peak, smooth to 0 at t=1
  return dome.level - dome.amp * profile;               // bank: shallower than level by amp·profile
}

} // namespace leadline
