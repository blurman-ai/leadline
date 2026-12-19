#include "interpolate/ddt.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "dcel_ops.h"
#include "geomorph/anisotropy.h"
#include "geomorph/slope.h"
#include "predicates.h"

namespace leadline
{

namespace
{

double depthOf(const TinField &tin, int v) { return tin.depth[static_cast<std::size_t>(v)]; }

struct Vec3
{
  double x, y, z;
};

// Normal of P1-plane of face (a,b,c): XY integer (grid-units), z=depth·zs scaled to THE SAME units
// (zs=units/meter), otherwise normals are nearly vertical and ABN artificially tiny/scale-dependent.
// Triple taken CCW → normal sign consistent across faces (nz>0). Not normalized.
Vec3 faceNormal(const TinField &tin, int a, int b, int c, double zs)
{
  const std::vector<Point> &vs = tin.ct.mesh.vertices;
  const Triangle t = ccwTriangle(vs, a, b, c);
  const Point &A = vs[static_cast<std::size_t>(t.a)];
  const Point &B = vs[static_cast<std::size_t>(t.b)];
  const Point &C = vs[static_cast<std::size_t>(t.c)];
  const double e1x = static_cast<double>(B.x - A.x), e1y = static_cast<double>(B.y - A.y);
  const double e1z = (depthOf(tin, t.b) - depthOf(tin, t.a)) * zs;
  const double e2x = static_cast<double>(C.x - A.x), e2y = static_cast<double>(C.y - A.y);
  const double e2z = (depthOf(tin, t.c) - depthOf(tin, t.a)) * zs;
  return Vec3{e1y * e2z - e1z * e2y, e1z * e2x - e1x * e2z, e1x * e2y - e1y * e2x};
}

// ABN of two faces: 1 − cos(angle between normals) ∈ [0,2]; 0 — coplanar.
double abnPair(const Vec3 &m, const Vec3 &n)
{
  const double dot = m.x * n.x + m.y * n.y + m.z * n.z;
  const double mm = std::sqrt(m.x * m.x + m.y * m.y + m.z * m.z);
  const double nn = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
  return (mm == 0.0 || nn == 0.0) ? 0.0 : 1.0 - dot / (mm * nn);
}

// Quad around an interior edge: p,q — diagonal; r,s — apexes of faces f,g. ho[4] — four outer
// halfedges (OUTSIDE the quad, for evaluating their ABN before/after flip); inFace[4] — quad faces behind these edges.
struct Quad
{
  int p, q, r, s;
  int f, g;
  int ho[4];                  // outer halfedges of faces f,g (q→r, r→p, p→s, s→q)
  int oldApex[4], newApex[4]; // third vertex of interior face of this edge before/after flip
};

// Convexity of quad (exact orient2d): p,q on opposite sides of new diagonal (r,s).
bool convex(const TinField &tin, const Quad &c)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const int o1 =
      orient2d(v[static_cast<std::size_t>(c.r)], v[static_cast<std::size_t>(c.s)], v[static_cast<std::size_t>(c.p)]);
  const int o2 =
      orient2d(v[static_cast<std::size_t>(c.r)], v[static_cast<std::size_t>(c.s)], v[static_cast<std::size_t>(c.q)]);
  return o1 != 0 && o2 != 0 && (o1 > 0) != (o2 > 0);
}

// Is halfedge free (has outer face, not constrained/wall).
bool freeEdge(const Dcel &dcel, int he)
{
  const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
  return e.twin >= 0 && !e.constrained && !e.wall;
}

// Build quad for diagonal halfedge he (its face f, twin-face g).
Quad makeQuad(const Dcel &dcel, int he)
{
  const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
  const int tw = e.twin;
  const int p = e.origin, q = halfEdgeDest(dcel, he), r = apexOf(dcel, he), s = apexOf(dcel, tw);
  const int ha = e.next, hb = dcel.halfEdges[static_cast<std::size_t>(ha)].next; // q→r, r→p
  const int ta = dcel.halfEdges[static_cast<std::size_t>(tw)].next;              // p→s
  const int tb = dcel.halfEdges[static_cast<std::size_t>(ta)].next;              // s→q
  Quad c{
      p,           q, r, s, e.face, dcel.halfEdges[static_cast<std::size_t>(tw)].face, {ha, hb, ta, tb}, {p, q, q, p},
      {s, s, r, r}};
  return c;
}

// Change in ABN contribution of outer edge ho when third vertex of its interior face changes oldApex→newApex.
// Outer face (behind ho) doesn't change; 0 if ho is not free (constrained/wall/boundary — not in functional).
double outerDelta(const TinField &tin, const Dcel &dcel, const Quad &c, int k, double zs)
{
  const int ho = c.ho[k];
  const int oldApex = c.oldApex[k];
  const int newApex = c.newApex[k];
  if (!freeEdge(dcel, ho))
  {
    return 0.0;
  }
  const int u = dcel.halfEdges[static_cast<std::size_t>(ho)].origin;
  const int w = halfEdgeDest(dcel, ho);
  const Vec3 out = faceNormal(tin, u, w, apexOf(dcel, dcel.halfEdges[static_cast<std::size_t>(ho)].twin), zs);
  return abnPair(faceNormal(tin, u, w, newApex, zs), out) - abnPair(faceNormal(tin, u, w, oldApex, zs), out);
}

struct WorldMetric
{
  double invX = 1.0;
  double invY = 1.0;
};

// Cosine of SMALLEST angle of face (a,b,c) = MAXIMUM of cosines of three angles. The thinner the face (smaller
// min-angle), the LARGER this value → comparisons of min-angles go as cosine comparisons in reverse. The default
// metric keeps grid-unit angles (legacy guard); the restricted guard passes world per-axis scales.
double triMaxCos(const std::vector<Point> &v, int a, int b, int c, const WorldMetric &m = {})
{
  const Point &A = v[static_cast<std::size_t>(a)], &B = v[static_cast<std::size_t>(b)],
              &C = v[static_cast<std::size_t>(c)];
  const double abx = static_cast<double>(B.x - A.x) * m.invX, aby = static_cast<double>(B.y - A.y) * m.invY;
  const double bcx = static_cast<double>(C.x - B.x) * m.invX, bcy = static_cast<double>(C.y - B.y) * m.invY;
  const double cax = static_cast<double>(A.x - C.x) * m.invX, cay = static_cast<double>(A.y - C.y) * m.invY;
  const double la = std::sqrt(abx * abx + aby * aby), lb = std::sqrt(bcx * bcx + bcy * bcy);
  const double lc = std::sqrt(cax * cax + cay * cay);
  if (la == 0.0 || lb == 0.0 || lc == 0.0)
  {
    return 1.0; // degenerate — maximally "sliver"
  }
  const double cosA = -(abx * cax + aby * cay) / (la * lc); // angle at A: edges AB and AC = −CA
  const double cosB = -(bcx * abx + bcy * aby) / (lb * la); // at B: BA=−AB and BC
  const double cosC = -(cax * bcx + cay * bcy) / (lc * lb); // at C
  return std::max({cosA, cosB, cosC});
}

// GUARD: does flip create a WORSE sliver than threshold. Min-angle of new face pair must be ≥ floor, or
// not worse than old pair (thin face ALONG feature — OK as long as not worsening). cosFloor=cos(minAngleDeg).
bool guardOk(const TinField &tin, const Quad &c, double cosFloor)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const double newMaxCos = std::max(triMaxCos(v, c.r, c.s, c.q), triMaxCos(v, c.r, c.s, c.p));
  if (newMaxCos <= cosFloor)
  {
    return true; // new faces not thinner than floor
  }
  const double oldMaxCos = std::max(triMaxCos(v, c.p, c.q, c.r), triMaxCos(v, c.p, c.q, c.s));
  return newMaxCos <= oldMaxCos; // doesn't worsen min-angle (along-feature thinness allowed)
}

struct RestrictedGuard
{
  double cosFloor = 2.0; // > 1 disables the restricted criterion (legacy guard only)
  double stressGain = 0.0;
  WorldMetric metric{};
};

// #232 restricted shape guard: new pair world min-angle >= floor, or a high-stress ABN gain exception.
bool restrictedGuardOk(const TinField &tin, const Quad &c, const RestrictedGuard &guard, double gain)
{
  if (guard.cosFloor > 1.0)
  {
    return true;
  }
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const double newMaxCos =
      std::max(triMaxCos(v, c.r, c.s, c.q, guard.metric), triMaxCos(v, c.r, c.s, c.p, guard.metric));
  return newMaxCos <= guard.cosFloor || (guard.stressGain > 0.0 && gain >= guard.stressGain);
}

// Total local change in functional on flip (diagonal p,q → r,s) + 4 outer edges.
double flipDelta(const TinField &tin, const Dcel &dcel, const Quad &c, double zs)
{
  const double oldDiag = abnPair(faceNormal(tin, c.p, c.q, c.r, zs), faceNormal(tin, c.p, c.q, c.s, zs));
  const double newDiag = abnPair(faceNormal(tin, c.r, c.s, c.q, zs), faceNormal(tin, c.r, c.s, c.p, zs));
  double d = newDiag - oldDiag;
  for (int k = 0; k < 4; ++k)
  {
    d += outerDelta(tin, dcel, c, k, zs);
  }
  return d;
}

constexpr double kHalfPi = 1.5707963267948966;

// Axis "along feature" of quad (double-angle, unit) + coherence-trust, by structure tensor of 4 vertices.
// dirs[v].theta — dominant eigenvector = GRADIENT; along-feature = perp = theta+90°.
struct Axis
{
  double c2, s2, coh;
};
Axis quadAxis(const std::vector<DirectionField> &dirs, const Quad &c)
{
  const int vs[4] = {c.p, c.q, c.r, c.s};
  double sx = 0.0, sy = 0.0, sumc = 0.0;
  for (int v : vs)
  {
    const DirectionField &d = dirs[static_cast<std::size_t>(v)];
    const double phi = d.theta + kHalfPi;
    sx += d.coherence * std::cos(2.0 * phi);
    sy += d.coherence * std::sin(2.0 * phi);
    sumc += d.coherence;
  }
  const double mag = std::sqrt(sx * sx + sy * sy);
  return (mag == 0.0 || sumc == 0.0) ? Axis{1.0, 0.0, 0.0} : Axis{sx / mag, sy / mag, mag / sumc};
}

// Axial alignment of diagonal a→b with axis ax: cos²(δ) ∈ [0,1], 1 — along axis, 0 — across.
double alignAxis(const std::vector<Point> &v, int a, int b, const Axis &ax)
{
  const double dx = static_cast<double>(v[static_cast<std::size_t>(b)].x - v[static_cast<std::size_t>(a)].x);
  const double dy = static_cast<double>(v[static_cast<std::size_t>(b)].y - v[static_cast<std::size_t>(a)].y);
  const double l2 = dx * dx + dy * dy;
  if (l2 == 0.0)
  {
    return 0.0;
  }
  const double c2 = (dx * dx - dy * dy) / l2, s2 = 2.0 * dx * dy / l2;
  return 0.5 * (1.0 + c2 * ax.c2 + s2 * ax.s2);
}

// Δ of directional term on flip (p,q)→(r,s): w·coh·(align_old − align_new). <0 — new diagonal
// better aligns along feature (encourages flip). 0 if w=0 (term disabled; dirs may be empty).
double alignDelta(const TinField &tin, const std::vector<DirectionField> &dirs, const Quad &c, double w)
{
  if (w == 0.0)
  {
    return 0.0;
  }
  const Axis ax = quadAxis(dirs, c);
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return w * ax.coh * (alignAxis(v, c.p, c.q, ax) - alignAxis(v, c.r, c.s, ax));
}

// Outer face behind free edge ho (−1 if ho is not free).
int outFace(const Dcel &dcel, int ho)
{
  return freeEdge(dcel, ho)
             ? dcel.halfEdges[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(ho)].twin)].face
             : -1;
}

// Faces whose shape/adjacency enter Δ flip: f, g and outer faces of four edges. If any already
// touched in this pass — Δ would use stale geometry, defer flip (touched-guard).
bool quadFree(const Dcel &dcel, const Quad &c, const std::vector<bool> &touched)
{
  if (touched[static_cast<std::size_t>(c.f)] || touched[static_cast<std::size_t>(c.g)])
  {
    return false;
  }
  for (int k = 0; k < 4; ++k)
  {
    const int of = outFace(dcel, c.ho[k]);
    if (of >= 0 && touched[static_cast<std::size_t>(of)])
    {
      return false;
    }
  }
  return true;
}

void markTouched(const Dcel &dcel, const Quad &c, std::vector<bool> &touched)
{
  touched[static_cast<std::size_t>(c.f)] = true;
  touched[static_cast<std::size_t>(c.g)] = true;
  for (int k = 0; k < 4; ++k)
  {
    const int of = outFace(dcel, c.ho[k]);
    if (of >= 0)
    {
      touched[static_cast<std::size_t>(of)] = true;
    }
  }
}

struct PassCfg
{
  double minGain;
  double alignWeight;
  double cosFloor;
  RestrictedGuard restricted;
};

// Apply flip of quad c: rewrite both faces with new diagonal (r,s) and mark touched faces.
void applyFlip(std::vector<Triangle> &tris, const std::vector<Point> &v, const Dcel &dcel, const Quad &c,
               std::vector<bool> &touched)
{
  tris[static_cast<std::size_t>(c.f)] = ccwTriangle(v, c.r, c.s, c.q);
  tris[static_cast<std::size_t>(c.g)] = ccwTriangle(v, c.s, c.r, c.p);
  markTouched(dcel, c, touched);
}

// One pass of edge-swap over all free edges; flips by criterion (convexity+significance+guard),
// touched-guard per pass → monotonic functional decrease. Returns number of flips in pass.
int ddtOnePass(TinField &tin, const std::vector<DirectionField> &dirs, double zs, const PassCfg &cfg)
{
  const Dcel dcel = buildDcel(tin.ct);
  std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  std::vector<bool> touched(tris.size(), false);
  int flips = 0;
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    if (e.twin < he || !freeEdge(dcel, he))
    {
      continue; // each edge once, only free ones
    }
    const Quad c = makeQuad(dcel, he);
    if (!quadFree(dcel, c, touched) || !convex(tin, c) || !guardOk(tin, c, cfg.cosFloor))
    {
      continue;
    }
    const double score = flipDelta(tin, dcel, c, zs) + alignDelta(tin, dirs, c, cfg.alignWeight);
    if (score > -cfg.minGain || !restrictedGuardOk(tin, c, cfg.restricted, -score))
    {
      continue; // insufficient gain, or #232 restricted shape guard / stress exception
    }
    applyFlip(tris, v, dcel, c, touched);
    ++flips;
  }
  return flips;
}

} // namespace

double abnCost(const TinField &tin, double unitsPerMeter)
{
  const Dcel dcel = buildDcel(tin.ct);
  double total = 0.0;
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    if (e.twin < he || !freeEdge(dcel, he))
    {
      continue;
    }
    const int p = e.origin, q = halfEdgeDest(dcel, he);
    total += abnPair(faceNormal(tin, p, q, apexOf(dcel, he), unitsPerMeter),
                     faceNormal(tin, p, q, apexOf(dcel, e.twin), unitsPerMeter));
  }
  return total;
}

DdtResult ddtSwap(const TinField &tin, double unitsPerMeter, double minGain, double alignWeight, DdtLimits limits)
{
  DdtResult res;
  res.tin = tin;
  res.abnBefore = abnCost(tin, unitsPerMeter);
  PassCfg cfg{minGain, alignWeight, std::cos(limits.minAngleDeg * 3.14159265358979323846 / 180.0), {}};
  if (limits.restrictedMinAngleDeg > 0.0)
  {
    const double sy = limits.unitsPerMeterY > 0.0 ? limits.unitsPerMeterY : unitsPerMeter;
    cfg.restricted = RestrictedGuard{std::cos(limits.restrictedMinAngleDeg * 3.14159265358979323846 / 180.0),
                                     limits.restrictedStressGain, WorldMetric{1.0 / unitsPerMeter, 1.0 / sy}};
  }
  // Feature-direction (perp gradient) computed ONCE from input TIN: vertices immutable → indices
  // valid for entire pass; field is data property, avoid drift from flips. Empty if alignWeight=0.
  std::vector<DirectionField> dirs;
  if (alignWeight != 0.0)
  {
    dirs = vertexDirections(tin, buildDcel(tin.ct), faceSlopes(tin));
  }
  for (int pass = 0; pass < limits.maxPasses; ++pass)
  {
    const int flipsThisPass = ddtOnePass(res.tin, dirs, unitsPerMeter, cfg);
    res.flips += flipsThisPass;
    if (flipsThisPass == 0)
    {
      break;
    }
  }
  res.abnAfter = abnCost(res.tin, unitsPerMeter);
  return res;
}

} // namespace leadline
