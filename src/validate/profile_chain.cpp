#include "validate/profile_chain.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <optional>

#include "interpolate/sample.h"

namespace leadline
{

namespace
{

constexpr double kDegPerRad = 180.0 / M_PI;
constexpr double kBankWinM = 30.0;      // bounded rim window beyond each spill crossing (v2)
constexpr double kRimMarginM = 0.3;     // rim-isobath depth-window margin for the iso filter (v2)
constexpr double kBoundingEdgeR = 50.0; // radius for bounding-edge direction (task §2)
constexpr int kFailStop = 2;            // consecutive predicate failures that end a chain walk
constexpr int kScanDirs = 12;           // axial direction scan at seeds: 0..165 deg by 15

// Transect sampled every 1 m: signed offsets s, depths d (nullopt = outside hull), deepest sample.
struct Transect
{
  std::vector<double> s;
  std::vector<std::optional<double>> d;
  int deepIdx = -1;
  double deepVal = 0.0;
};

Transect sampleTransect(const TinField &tin, const Dcel &dcel, const Quantizer &quant, double cx, double cy, double nx,
                        double ny, double H)
{
  Transect t;
  const int n = static_cast<int>(H);
  for (int i = -n; i <= n; ++i)
  {
    const double si = static_cast<double>(i);
    t.s.push_back(si);
    t.d.push_back(sampleDepth(tin, dcel, quant.toGrid(cx + si * nx, cy + si * ny)));
  }
  for (std::size_t i = 0; i < t.d.size(); ++i)
  {
    if (t.d[i] && (t.deepIdx < 0 || *t.d[i] > t.deepVal))
    {
      t.deepVal = *t.d[i];
      t.deepIdx = static_cast<int>(i);
    }
  }
  return t;
}

struct HydxsPick
{
  double z = 0.0, D = 0.0;
  int lo = -1, hi = -1;
};

// HydXS argmax hydraulic depth (Garber et al. 2024 WRR, DOI:10.1029/2023WR035269; depth is
// positive DOWN here, so "submerged below trial level z" means depth_i > z): sweep z downward from
// the deepest sample in 0.05 m steps; wet span = contiguous samples deeper than z around the
// deepest; D = area/width. The sweep stops when the span reaches the transect end or a hull gap —
// beyond that D is edge-truncated, not a channel measure. The argmax level IS the rim level.
std::optional<HydxsPick> hydxsArgmax(const Transect &t)
{
  const int n = static_cast<int>(t.d.size());
  HydxsPick best;
  int lo = t.deepIdx, hi = t.deepIdx;
  for (double z = t.deepVal - 0.05;; z -= 0.05)
  {
    while (lo > 0 && t.d[static_cast<std::size_t>(lo - 1)] && *t.d[static_cast<std::size_t>(lo - 1)] > z)
    {
      --lo;
    }
    while (hi < n - 1 && t.d[static_cast<std::size_t>(hi + 1)] && *t.d[static_cast<std::size_t>(hi + 1)] > z)
    {
      ++hi;
    }
    if (lo == 0 || hi == n - 1 || !t.d[static_cast<std::size_t>(lo - 1)] || !t.d[static_cast<std::size_t>(hi + 1)])
    {
      break;
    }
    const double width = t.s[static_cast<std::size_t>(hi)] - t.s[static_cast<std::size_t>(lo)];
    if (width <= 0.0)
    {
      continue;
    }
    double area = 0.0;
    for (int i = lo; i < hi; ++i)
    {
      area += 0.5 * (std::max(0.0, *t.d[static_cast<std::size_t>(i)] - z) +
                     std::max(0.0, *t.d[static_cast<std::size_t>(i + 1)] - z));
    }
    const double dz = area / width;
    if (dz > best.D)
    {
      best = {z, dz, lo, hi};
    }
  }
  if (best.lo < 0)
  {
    return std::nullopt;
  }
  return best;
}

// Linear-interpolated s of the crossing of level z between samples i and j (both non-null).
double interpCross(const Transect &t, int i, int j, double z)
{
  const double di = *t.d[static_cast<std::size_t>(i)];
  const double dj = *t.d[static_cast<std::size_t>(j)];
  if (di == dj)
  {
    return t.s[static_cast<std::size_t>(i)];
  }
  const double f = (z - di) / (dj - di);
  return t.s[static_cast<std::size_t>(i)] + f * (t.s[static_cast<std::size_t>(j)] - t.s[static_cast<std::size_t>(i)]);
}

struct Bank
{
  double level = 0.0;
  bool clipped = true;
};

// Per-arm rim level: the shallowest depth within kBankWinM beyond the spill crossing — a BOUNDED
// window (v2). The v1 whole-arm minimum was unsatisfiable by construction on a levee-less
// trapezoid cut into a monotone shelf. Clipped when the window leaves the transect or the hull.
Bank bankBeyond(const Transect &t, double crossS, int dirSign)
{
  Bank b;
  const double s0 = crossS;
  const double s1 = crossS + dirSign * kBankWinM;
  const double lo = std::min(s0, s1);
  const double hi = std::max(s0, s1);
  if (lo < t.s.front() || hi > t.s.back())
  {
    return b;
  }
  double level = 1e18;
  for (std::size_t i = 0; i < t.s.size(); ++i)
  {
    if (t.s[i] < lo || t.s[i] > hi)
    {
      continue;
    }
    if (!t.d[i])
    {
      return b;
    }
    level = std::min(level, *t.d[i]);
  }
  b.level = level;
  b.clipped = false;
  return b;
}

} // namespace

ProfileResult evalProfile(const TinField &tin, const Dcel &dcel, const Quantizer &quant, double cx, double cy,
                          double nx, double ny, double H)
{
  ProfileResult r;
  const Transect t = sampleTransect(tin, dcel, quant, cx, cy, nx, ny, H);
  const int n = static_cast<int>(t.d.size());
  if (t.deepIdx <= 0 || t.deepIdx >= n - 1)
  {
    return r;
  }
  r.deepestDepth = t.deepVal;
  const std::optional<HydxsPick> hx = hydxsArgmax(t);
  if (!hx)
  {
    return r;
  }
  r.hydxsZ = hx->z;
  r.hydxsD = hx->D;
  const double crossL = interpCross(t, hx->lo - 1, hx->lo, hx->z);
  const double crossR = interpCross(t, hx->hi, hx->hi + 1, hx->z);
  r.width = crossR - crossL;
  r.centerOffSigned = 0.5 * (crossL + crossR);
  const Bank bl = bankBeyond(t, crossL, -1);
  const Bank br = bankBeyond(t, crossR, +1);
  r.clippedL = bl.clipped;
  r.clippedR = br.clipped;
  r.shoulderL = bl.level;
  r.shoulderR = br.level;
  if (!bl.clipped && !br.clipped)
  {
    r.rimDelta = std::fabs(bl.level - br.level);
    r.cutDepth = t.deepVal - std::max(bl.level, br.level);
  }
  r.ok = true;
  return r;
}

bool passesPredicate(const ProfileResult &r, double rimTol, double minCut)
{
  return r.ok && !r.clippedL && !r.clippedR && r.rimDelta <= rimTol && r.cutDepth >= minCut;
}

namespace
{

// Length-weighted axial mean (angles mod pi via the doubled-angle vector, Mardia & Jupp 2000).
struct AxialMean
{
  double sumCos = 0.0, sumSin = 0.0;
  void add(double ex, double ey, double w)
  {
    const double th = std::atan2(ey, ex);
    sumCos += w * std::cos(2.0 * th);
    sumSin += w * std::sin(2.0 * th);
  }
  [[nodiscard]] bool empty() const { return sumCos == 0.0 && sumSin == 0.0; }
  [[nodiscard]] double rad() const { return 0.5 * std::atan2(sumSin, sumCos); }
};

// Bounding-edge direction at (wx, wy): axial mean over constrained non-wall edges with midpoint
// within R. When a rim depth window (winLo, winHi) is given, keep only edges whose mean endpoint
// depth lies inside it — the deepening's OWN bounding isobaths, excluding the coastline and
// ambient-level contours (v1's unfiltered mean was hijacked by the coastline at the harbour mouth).
// Falls back to the unfiltered mean when no rim edge is in range.
double boundingEdgeDirectionRad(const Stage4Mesh &mesh, double wx, double wy, double R, bool useWin, double winLo,
                                double winHi)
{
  AxialMean filt, all;
  const Dcel &dcel = mesh.dcel;
  for (std::size_t he = 0; he < dcel.halfEdges.size(); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[he];
    if (!e.constrained || e.wall)
    {
      continue;
    }
    const int dst = halfEdgeDest(dcel, static_cast<int>(he));
    const Point &ov = dcel.vertices[static_cast<std::size_t>(e.origin)];
    const Point &dv = dcel.vertices[static_cast<std::size_t>(dst)];
    const double ox = mesh.quant.toWorldX(ov.x), oy = mesh.quant.toWorldY(ov.y);
    const double dx = mesh.quant.toWorldX(dv.x), dy = mesh.quant.toWorldY(dv.y);
    if (std::hypot(0.5 * (ox + dx) - wx, 0.5 * (oy + dy) - wy) > R)
    {
      continue;
    }
    const double ex = dx - ox, ey = dy - oy;
    const double length = std::hypot(ex, ey);
    if (length <= 0.0)
    {
      continue;
    }
    all.add(ex, ey, length);
    const double dm =
        0.5 * (mesh.tin.depth[static_cast<std::size_t>(e.origin)] + mesh.tin.depth[static_cast<std::size_t>(dst)]);
    if (useWin && dm > winLo && dm < winHi)
    {
      filt.add(ex, ey, length);
    }
  }
  const AxialMean &use = (useWin && !filt.empty()) ? filt : all;
  return use.empty() ? 0.0 : use.rad();
}

// Pick the axial representative (theta or theta+pi) closest to ref — axial data has no forward/
// backward, but the chain walk does; without this the iso update could silently reverse the walk.
double alignAxial(double axialRad, double refRad)
{
  return std::cos(axialRad - refRad) < 0.0 ? axialRad + M_PI : axialRad;
}

// Iso-refined direction at an accepted center, filtered to the profile's own rim depth window.
double isoDirAt(const Stage4Mesh &mesh, double wx, double wy, const ProfileResult &prof)
{
  const double lo = prof.hydxsZ + kRimMarginM;
  const double hi = prof.deepestDepth - kRimMarginM;
  return boundingEdgeDirectionRad(mesh, wx, wy, kBoundingEdgeR, hi > lo, lo, hi);
}

// Deterministic axial direction scan: orientation FROM the proven profile (author's design); among
// directions whose profile passes the predicate, pick the largest cutDepth; if none passes, report
// the best unclipped profile with pass=false (numbers, not a detection).
ScanPick directionScan(const Stage4Mesh &mesh, double cx, double cy, double H, double rimTol, double minCut)
{
  ScanPick best, bestAny;
  for (int k = 0; k < kScanDirs; ++k)
  {
    const double th = M_PI * k / kScanDirs;
    const ProfileResult r = evalProfile(mesh.tin, mesh.dcel, mesh.quant, cx, cy, std::cos(th), std::sin(th), H);
    if (passesPredicate(r, rimTol, minCut) && (!best.pass || r.cutDepth > best.prof.cutDepth))
    {
      best = {true, th, r};
    }
    if (r.ok && !r.clippedL && !r.clippedR && r.cutDepth > bestAny.prof.cutDepth)
    {
      bestAny = {false, th, r};
    }
  }
  return best.pass ? best : bestAny;
}

double faceAreaWorld(const Stage4Mesh &mesh, int face)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const double ax = mesh.quant.toWorldX(v[static_cast<std::size_t>(t.a)].x);
  const double ay = mesh.quant.toWorldY(v[static_cast<std::size_t>(t.a)].y);
  const double bx = mesh.quant.toWorldX(v[static_cast<std::size_t>(t.b)].x);
  const double by = mesh.quant.toWorldY(v[static_cast<std::size_t>(t.b)].y);
  const double cx = mesh.quant.toWorldX(v[static_cast<std::size_t>(t.c)].x);
  const double cy = mesh.quant.toWorldY(v[static_cast<std::size_t>(t.c)].y);
  return 0.5 * std::fabs((bx - ax) * (cy - ay) - (cx - ax) * (by - ay));
}

std::array<double, 2> worldFaceCentroid(const Stage4Mesh &mesh, int face)
{
  const Point c = faceCentroid(mesh.tin, face);
  return {mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y)};
}

// Area-weighted centroid of a pocket's faces (task #142 §3 Block C seeding).
std::array<double, 2> pocketCentroid(const Stage4Mesh &mesh, const std::vector<int> &pocket)
{
  double sumX = 0.0, sumY = 0.0, sumA = 0.0;
  for (int f : pocket)
  {
    const double a = faceAreaWorld(mesh, f);
    const std::array<double, 2> c = worldFaceCentroid(mesh, f);
    sumX += a * c[0];
    sumY += a * c[1];
    sumA += a;
  }
  return sumA > 0.0 ? std::array<double, 2>{sumX / sumA, sumY / sumA} : std::array<double, 2>{0.0, 0.0};
}

// Greedy walk in ONE direction (dirSign = +1 forward / -1 backward) from an accepted seed. Advances
// by stepM every iteration regardless of pass/fail (a transect may fail once and resume); re-centers
// on the detected deepening center at each pass; direction updates on a PASS per orient; the iso
// candidate is sign-aligned to the walk (alignAxial). Stops after kFailStop consecutive failures or
// when the walk exits the hull.
std::vector<ChainPoint> walkChain(const Stage4Mesh &mesh, double seedX, double seedY, double initialDirRad, double H,
                                  double rimTol, double minCut, double stepM, ChainOrient orient, int dirSign)
{
  std::vector<ChainPoint> out;
  double curX = seedX, curY = seedY;
  double curDir = initialDirRad;
  int consecFail = 0;
  while (true)
  {
    curX += dirSign * stepM * std::cos(curDir);
    curY += dirSign * stepM * std::sin(curDir);
    if (!sampleDepth(mesh.tin, mesh.dcel, mesh.quant.toGrid(curX, curY)))
    {
      break;
    }
    const double pd = curDir + M_PI / 2.0;
    const ProfileResult r = evalProfile(mesh.tin, mesh.dcel, mesh.quant, curX, curY, std::cos(pd), std::sin(pd), H);
    if (!passesPredicate(r, rimTol, minCut))
    {
      ++consecFail;
      if (consecFail >= kFailStop)
      {
        break;
      }
      continue;
    }
    consecFail = 0;
    const double detX = curX + r.centerOffSigned * std::cos(pd);
    const double detY = curY + r.centerOffSigned * std::sin(pd);
    const double iso = alignAxial(isoDirAt(mesh, detX, detY, r), curDir);
    out.push_back({detX, detY, curDir * kDegPerRad, iso * kDegPerRad, r.cutDepth, r.rimDelta});
    curX = detX;
    curY = detY;
    if (orient == ChainOrient::Iso)
    {
      curDir = iso;
    }
  }
  return out;
}

} // namespace

std::vector<std::vector<int>> pitPockets(const Dcel &dcel, const std::vector<int> &cls)
{
  std::vector<std::vector<int>> pockets;
  std::vector<char> seen(cls.size(), 0);
  for (int f = 0; f < static_cast<int>(cls.size()); ++f)
  {
    if (cls[static_cast<std::size_t>(f)] != 1 || seen[static_cast<std::size_t>(f)])
    {
      continue;
    }
    std::vector<int> pocket;
    std::vector<int> stack{f};
    seen[static_cast<std::size_t>(f)] = 1;
    while (!stack.empty())
    {
      const int cur = stack.back();
      stack.pop_back();
      pocket.push_back(cur);
      for (int k = 0; k < 3; ++k)
      {
        const int g = neighborFace(dcel, 3 * cur + k);
        if (g >= 0 && cls[static_cast<std::size_t>(g)] == 1 && !seen[static_cast<std::size_t>(g)])
        {
          seen[static_cast<std::size_t>(g)] = 1;
          stack.push_back(g);
        }
      }
    }
    std::sort(pocket.begin(), pocket.end());
    pockets.push_back(pocket);
  }
  return pockets;
}

SeedOutcome chainForPocket(const Stage4Mesh &mesh, int pocketId, const std::vector<int> &pocket, double H,
                           double rimTol, double minCut, double stepM, ChainOrient orient)
{
  SeedOutcome o;
  o.chain.seedPocket = pocketId;
  o.seed = pocketCentroid(mesh, pocket);
  o.scan = directionScan(mesh, o.seed[0], o.seed[1], H, rimTol, minCut);
  if (!o.scan.pass)
  {
    return o;
  }
  const double pd = o.scan.dirRad;
  o.chainDirRad = pd + M_PI / 2.0;
  const ProfileResult &r = o.scan.prof;
  const double sx = o.seed[0] + r.centerOffSigned * std::cos(pd);
  const double sy = o.seed[1] + r.centerOffSigned * std::sin(pd);
  const std::vector<ChainPoint> back = walkChain(mesh, sx, sy, o.chainDirRad, H, rimTol, minCut, stepM, orient, -1);
  const std::vector<ChainPoint> fwd = walkChain(mesh, sx, sy, o.chainDirRad, H, rimTol, minCut, stepM, orient, +1);
  o.chain.points.reserve(back.size() + fwd.size() + 1);
  for (auto it = back.rbegin(); it != back.rend(); ++it)
  {
    o.chain.points.push_back(*it);
  }
  const double seedIso = alignAxial(isoDirAt(mesh, sx, sy, r), o.chainDirRad);
  o.chain.points.push_back({sx, sy, o.chainDirRad * kDegPerRad, seedIso * kDegPerRad, r.cutDepth, r.rimDelta});
  for (const ChainPoint &pt : fwd)
  {
    o.chain.points.push_back(pt);
  }
  return o;
}

std::vector<std::vector<Point>> chainsToPolys(const Stage4Mesh &mesh, const std::vector<Chain> &chains)
{
  std::vector<std::vector<Point>> polys;
  for (const Chain &c : chains)
  {
    if (c.points.size() < 2)
    {
      continue;
    }
    std::vector<Point> poly;
    poly.reserve(c.points.size());
    for (const ChainPoint &pt : c.points)
    {
      poly.push_back(mesh.quant.toGrid(pt.wx, pt.wy));
    }
    polys.push_back(std::move(poly));
  }
  return polys;
}

} // namespace leadline
