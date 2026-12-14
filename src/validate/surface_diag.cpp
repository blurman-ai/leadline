#include "validate/surface_diag.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>

#include "dcel_ops.h"
#include "geomorph/slope.h"
#include "interpolate/sample.h"
#include "stage4_sampler.h"

namespace leadline
{

namespace
{

constexpr double kDeg = 57.29577951308232; // 180/π

Point edgeMid(const Point &a, const Point &b) { return Point{(a.x + b.x) / 2, (a.y + b.y) / 2}; }

// Jump in geomorph surface gj across edge: constrained/wall -> expected (ok), wall -> also
// "wall height" (worstWallJump); free edge -> wrinkle (bad).
void classifyGeomorphFold(const HalfEdge &e, double gj, double foldEps, SurfaceDiag &d)
{
  if (gj <= foldEps)
  {
    return;
  }
  if (e.constrained || e.wall)
  {
    ++d.geomorphOkFolds;
    if (e.wall)
    {
      ++d.wallFaultFolds;
      d.worstWallJump = std::max(d.worstWallJump, gj);
    }
  }
  else
  {
    ++d.geomorphBadFolds;
    d.worstGeomorphBadFold = std::max(d.worstGeomorphBadFold, gj);
  }
}

// Surface jump between two faces of interior edge h at edge midpoint: classify
// (geomorph: free edge → bad/wrinkle, constrained/wall → ok; naive C0 → check).
void classifyEdge(const Stage4Mesh &mesh, const WallField &wf, int h, double foldEps, SurfaceDiag &d)
{
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const HalfEdge &e = mesh.dcel.halfEdges[static_cast<std::size_t>(h)];
  const int dst = halfEdgeDest(mesh.dcel, h);
  const int f2 = mesh.dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
  const Point mid = edgeMid(v[static_cast<std::size_t>(e.origin)], v[static_cast<std::size_t>(dst)]);
  const double gj = std::fabs(geomorphDepthAt(mesh, wf, e.face, mid) - geomorphDepthAt(mesh, wf, f2, mid));
  const double nj = std::fabs(baryDepth(mesh.tin, e.face, mid) - baryDepth(mesh.tin, f2, mid));
  if (nj > foldEps)
  {
    ++d.naiveBadFolds;
  }
  classifyGeomorphFold(e, gj, foldEps, d);
}

// --- C1-gauge: dihedral angle between surfaces of two faces on edge ---

struct Grad
{
  double gx;
  double gy;
};

Point lerpI(const Point &a, const Point &b, double k)
{
  return Point{a.x + static_cast<std::int64_t>(std::llround(k * static_cast<double>(b.x - a.x))),
               a.y + static_cast<std::int64_t>(std::llround(k * static_cast<double>(b.y - a.y)))};
}

int thirdVertex(const Triangle &t, int o, int dst)
{
  if (t.a != o && t.a != dst)
  {
    return t.a;
  }
  if (t.b != o && t.b != dst)
  {
    return t.b;
  }
  return t.c;
}

// Angle between normals (-gx,-gy,1) of two world gradients (degrees).
double dihedralDeg(const Grad &a, const Grad &b)
{
  const double dot = a.gx * b.gx + a.gy * b.gy + 1.0;
  const double na = std::sqrt(a.gx * a.gx + a.gy * a.gy + 1.0);
  const double nb = std::sqrt(b.gx * b.gx + b.gy * b.gy + 1.0);
  return std::acos(std::max(-1.0, std::min(1.0, dot / (na * nb)))) * kDeg;
}

// grad z is dz per GRID unit; dz per world metre is per-axis (135): x-slope scales by scaleX,
// y-slope by scaleY. On the isotropic grids that exist before 133 this equals the old *scale().
Grad gridGradToWorld(double dzdx, double dzdy, const Quantizer &quant)
{
  return Grad{dzdx * quant.scaleX(), dzdy * quant.scaleY()};
}

// Naive P1: constant face gradient in world units.
Grad faceGradWorld(const Stage4Mesh &mesh, int face)
{
  const FaceSlope fs = faceSlope(mesh.tin, face);
  return gridGradToWorld(fs.dzdx, fs.dzdy, mesh.quant);
}

// World plane gradient through 3 (position, z); nullopt if probe collinear (sliver).
std::optional<Grad> planeGrad(const std::array<Point, 3> &p, const std::array<double, 3> &z, const Quantizer &quant)
{
  const double x1 = static_cast<double>(p[1].x - p[0].x);
  const double y1 = static_cast<double>(p[1].y - p[0].y);
  const double x2 = static_cast<double>(p[2].x - p[0].x);
  const double y2 = static_cast<double>(p[2].y - p[0].y);
  const double det = x1 * y2 - y1 * x2;
  if (det == 0.0)
  {
    return std::nullopt;
  }
  const double d1 = z[1] - z[0];
  const double d2 = z[2] - z[0];
  return gridGradToWorld((d1 * y2 - d2 * y1) / det, (x1 * d2 - x2 * d1) / det, quant);
}

std::optional<Grad> geomorphSideGrad(const Stage4Mesh &mesh, const WallField &wf, int face,
                                     const std::array<Point, 3> &p)
{
  const std::array<double, 3> z = {geomorphDepthAt(mesh, wf, face, p[0]), geomorphDepthAt(mesh, wf, face, p[1]),
                                   geomorphDepthAt(mesh, wf, face, p[2])};
  return planeGrad(p, z, mesh.quant);
}

double faceMinAngleDeg(const Stage4Mesh &mesh, int face)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  return minTriAngleDeg(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                        v[static_cast<std::size_t>(t.c)]);
}

// Probe triangle at edge midpoint, pushed into face toward third vertex c (for side-gradient).
std::array<Point, 3> probePoints(const Point &a, const Point &b, const Point &m, const Point &c)
{
  return {lerpI(a, c, 0.25), lerpI(b, c, 0.25), lerpI(m, c, 0.5)};
}

// Mean/worst dihedral angle geomorph and mean naive-baseline over FREE interior edges.
void accumulateFreeDihedrals(const Stage4Mesh &mesh, const WallField &wf, double minAngle, SurfaceDiag &d)
{
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  double freeSum = 0.0;
  double naiveSum = 0.0;
  int freeN = 0;
  for (int h = 0; h < static_cast<int>(he.size()); ++h)
  {
    const HalfEdge &e = he[static_cast<std::size_t>(h)];
    if (e.twin < 0 || e.origin > halfEdgeDest(mesh.dcel, h) || e.constrained || e.wall)
    {
      continue; // free interior edge, count once
    }
    const std::optional<std::pair<double, double>> dih = edgeDihedral(mesh, wf, h, minAngle);
    if (dih)
    {
      freeSum += dih->first;
      naiveSum += dih->second;
      d.geomorphFreeDihedralWorstDeg = std::max(d.geomorphFreeDihedralWorstDeg, dih->first);
      ++freeN;
    }
  }
  if (freeN > 0)
  {
    d.geomorphFreeDihedralMeanDeg = freeSum / static_cast<double>(freeN);
    d.naiveFreeDihedralMeanDeg = naiveSum / static_cast<double>(freeN);
  }
}

} // namespace

// Dihedral angle {geomorph, naive} on edge h: one-sided gradients at midpoint (probe triangle
// pushed into face toward third vertex). nullopt on needle/degeneracy.
std::optional<std::pair<double, double>> edgeDihedral(const Stage4Mesh &mesh, const WallField &wf, int h,
                                                      double minAngle)
{
  const Dcel &dc = mesh.dcel;
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  const HalfEdge &e = dc.halfEdges[static_cast<std::size_t>(h)];
  const int f2 = dc.halfEdges[static_cast<std::size_t>(e.twin)].face;
  if (faceMinAngleDeg(mesh, e.face) < minAngle || faceMinAngleDeg(mesh, f2) < minAngle)
  {
    return std::nullopt; // finite difference on needle unreliable — don't measure
  }
  const int dst = halfEdgeDest(dc, h);
  const Point a = v[static_cast<std::size_t>(e.origin)];
  const Point b = v[static_cast<std::size_t>(dst)];
  const Point m = edgeMid(a, b);
  const Point c1 = v[static_cast<std::size_t>(thirdVertex(tris[static_cast<std::size_t>(e.face)], e.origin, dst))];
  const Point c2 = v[static_cast<std::size_t>(thirdVertex(tris[static_cast<std::size_t>(f2)], e.origin, dst))];
  const std::optional<Grad> g1 = geomorphSideGrad(mesh, wf, e.face, probePoints(a, b, m, c1));
  const std::optional<Grad> g2 = geomorphSideGrad(mesh, wf, f2, probePoints(a, b, m, c2));
  if (!g1 || !g2)
  {
    return std::nullopt;
  }
  return std::make_pair(dihedralDeg(*g1, *g2), dihedralDeg(faceGradWorld(mesh, e.face), faceGradWorld(mesh, f2)));
}

int countSlivers(const Stage4Mesh &mesh, double minAngle)
{
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  int n = 0;
  for (const Triangle &t : mesh.tin.ct.mesh.triangles)
  {
    n += minTriAngleDeg(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                        v[static_cast<std::size_t>(t.c)]) < minAngle
             ? 1
             : 0;
  }
  return n;
}

SurfaceDiag surfaceDiagnostics(const Stage4Mesh &mesh, const WallField &wf, double minAngle, double foldEps)
{
  SurfaceDiag d;
  const std::vector<Triangle> &tris = mesh.tin.ct.mesh.triangles;
  d.faces = static_cast<int>(tris.size());
  d.slivers = countSlivers(mesh, minAngle);
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  for (int h = 0; h < static_cast<int>(he.size()); ++h)
  {
    const HalfEdge &e = he[static_cast<std::size_t>(h)];
    if (e.twin < 0 || e.origin > halfEdgeDest(mesh.dcel, h))
    {
      continue; // interior edge, count once (by lesser origin)
    }
    ++d.interiorEdges;
    // On sliver face, C0 finite difference at (integer) edge midpoint slides off edge and catches
    // CT extrapolation, not discontinuity (as in edgeDihedral "needle unreliable"). CT C0 by design —
    // measure crease only on non-degenerate faces, else it's ruler artifact, not wrinkle (JOURNEY 35).
    const int f2 = he[static_cast<std::size_t>(e.twin)].face;
    if (faceMinAngleDeg(mesh, e.face) >= minAngle && faceMinAngleDeg(mesh, f2) >= minAngle)
    {
      ++d.measuredEdges;
      classifyEdge(mesh, wf, h, foldEps, d);
    }
  }
  accumulateFreeDihedrals(mesh, wf, minAngle, d);
  return d;
}

} // namespace leadline
