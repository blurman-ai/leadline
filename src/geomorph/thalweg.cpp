#include "geomorph/thalweg.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

#include "dcel_ops.h"
#include "geomorph/curvature.h"
#include "geomorph/flow_direction.h"
#include "geomorph/merge_tree.h"
#include "predicates.h"
#include "tin_face.h"

namespace leadline
{

namespace
{

// Ordered 1-ring of vertex v (CCW, traversing spokes via next(twin)). Empty if v is on boundary
// (open fan — twin<0) or fan did not close.
std::vector<int> oneRing(const Dcel &d, int startHe)
{
  std::vector<int> ring;
  int h = startHe;
  do
  {
    ring.push_back(halfEdgeDest(d, h));
    const int t = d.halfEdges[static_cast<std::size_t>(h)].twin;
    if (t < 0)
    {
      return {}; // boundary
    }
    h = d.halfEdges[static_cast<std::size_t>(t)].next;
  } while (h != startHe);
  return ring;
}

CriticalKind classify(const TinField &tin, int v, const std::vector<int> &ring)
{
  if (ring.size() < 3)
  {
    return CriticalKind::Regular;
  }
  const double zv = -tin.depth[static_cast<std::size_t>(v)];
  const auto higher = [&](int u) // elevation higher; ties broken by index (simulation of simplicity)
  {
    const double zu = -tin.depth[static_cast<std::size_t>(u)];
    return zu > zv || (zu == zv && u > v);
  };
  int flips = 0;
  const int n = static_cast<int>(ring.size());
  for (int i = 0; i < n; ++i)
  {
    flips += higher(ring[static_cast<std::size_t>(i)]) != higher(ring[static_cast<std::size_t>((i + 1) % n)]) ? 1 : 0;
  }
  if (flips >= 4)
  {
    return CriticalKind::Saddle;
  }
  if (flips == 2)
  {
    return CriticalKind::Regular;
  }
  return higher(ring[0]) ? CriticalKind::Pit : CriticalKind::Peak;
}

// For each vertex — one outgoing half-edge (or -1). Starting spoke for 1-ring traversal.
std::vector<int> firstHalfEdgePerVertex(const Dcel &dcel)
{
  std::vector<int> vertOut(dcel.vertices.size(), -1);
  for (std::size_t h = 0; h < dcel.halfEdges.size(); ++h)
  {
    const std::size_t o = static_cast<std::size_t>(dcel.halfEdges[h].origin);
    if (vertOut[o] < 0)
    {
      vertOut[o] = static_cast<int>(h);
    }
  }
  return vertOut;
}

// Slope line by traversing EDGES from start: step to steepest neighbor down (descend) / up until extremum or
// boundary; seen breaks loops on flats.
std::vector<int> walkSlope(const TinField &tin, const Dcel &d, const std::vector<int> &vertOut, int start, bool descend)
{
  std::vector<int> path{start};
  std::vector<char> seen(tin.depth.size(), 0);
  seen[static_cast<std::size_t>(start)] = 1;
  int v = start;
  while (vertOut[static_cast<std::size_t>(v)] >= 0)
  {
    int best = -1;
    double bestZ = -tin.depth[static_cast<std::size_t>(v)];
    for (const int u : oneRing(d, vertOut[static_cast<std::size_t>(v)]))
    {
      const double zu = -tin.depth[static_cast<std::size_t>(u)];
      if ((descend ? zu < bestZ : zu > bestZ) && !seen[static_cast<std::size_t>(u)])
      {
        bestZ = zu;
        best = u;
      }
    }
    if (best < 0)
    {
      break; // extremum/boundary
    }
    seen[static_cast<std::size_t>(best)] = 1;
    path.push_back(best);
    v = best;
  }
  return path;
}

// Sign of plan curvature at vertex v (face = first incident half-edge / 3; point = vertex itself).
// <0 convergent (channel), >0 divergent (ridge), 0 transit/no incidence.
double curvatureSignAtVertex(const TinField &tin, const Dcel &d, const AnisoField &af, int v)
{
  if (af.incident[static_cast<std::size_t>(v)].empty())
  {
    return 0.0;
  }
  const int face = af.incident[static_cast<std::size_t>(v)][0] / 3;
  return planCurvatureAt(tin, d, af, face, tin.ct.mesh.vertices[static_cast<std::size_t>(v)]);
}

// Immutable view of mesh/field/start spokes — so type-gate doesn't drag 4 const-refs separately.
struct TraceView
{
  const TinField &tin;
  const Dcel &d;
  const AnisoField &af;
  const std::vector<int> &vertOut;
};

// Fraction of 1-ring neighbors BELOW vertex v (local convexity across line). −1 for boundary vertex.
// Proxy for dispersal/drainage-area (025 not yet): ridge vertex — local max across (>0.5
// neighbors below), channel — local min (<0.5). Source: Peucker & Douglas (1975), surface-specific.
double lowerFraction(const TraceView &tv, int v)
{
  const int he = tv.vertOut[static_cast<std::size_t>(v)];
  const std::vector<int> ring = (he < 0) ? std::vector<int>{} : oneRing(tv.d, he);
  if (ring.empty())
  {
    return -1.0;
  }
  const double zv = -tv.tin.depth[static_cast<std::size_t>(v)];
  int lower = 0;
  for (const int u : ring)
  {
    lower += (-tv.tin.depth[static_cast<std::size_t>(u)]) < zv ? 1 : 0;
  }
  return static_cast<double>(lower) / static_cast<double>(ring.size());
}

// Does vertex pass type-gate: ridge — local max across (lowerFrac>0.5) AND κc>0;
// channel — mirrored (lowerFrac<0.5 AND κc<0). Dual criterion prominence + plan-curvature (Peucker-Douglas
// 1975 + Hooshyar 2016). This catches spurious ascending separatrices of channel saddles (climbing walls).
bool vertexMatchesType(const TraceView &tv, int v, bool isChannel)
{
  const double lf = lowerFraction(tv, v);
  if (lf < 0.0)
  {
    return false; // shell boundary
  }
  const double kc = curvatureSignAtVertex(tv.tin, tv.d, tv.af, v);
  return isChannel ? (lf < 0.5 && kc < 0.0) : (lf > 0.5 && kc > 0.0);
}

// Trim ENDS of path to segment [lo..hi] where endpoint vertices pass type-gate (don't touch middle
// — slope line zigzags across line; cut stays continuous along edges). This removes channel tail
// of ridge (saddle-pass in streambed) and vice versa, leaving ridge/channel body.
SurfacePath trimToCore(const TraceView &tv, const SurfacePath &p)
{
  int lo = 0;
  int hi = static_cast<int>(p.vertices.size()) - 1;
  while (lo <= hi && !vertexMatchesType(tv, p.vertices[static_cast<std::size_t>(lo)], p.isChannel))
  {
    ++lo;
  }
  while (hi >= lo && !vertexMatchesType(tv, p.vertices[static_cast<std::size_t>(hi)], p.isChannel))
  {
    --hi;
  }
  SurfacePath out;
  out.isChannel = p.isChannel;
  for (int i = lo; i <= hi; ++i)
  {
    out.vertices.push_back(p.vertices[static_cast<std::size_t>(i)]);
  }
  return out;
}

// --- Smooth (non-dispersive) slope line trace over faces, Orlandini-Moretti 2014 (dossier §6.2) ----------

// Half-edge a→b in DCEL (for container face and neighbor). -1 if none.
int halfEdgeOf(const Dcel &d, int a, int b)
{
  for (std::size_t h = 0; h < d.halfEdges.size(); ++h)
  {
    if (d.halfEdges[h].origin == a && halfEdgeDest(d, static_cast<int>(h)) == b)
    {
      return static_cast<int>(h);
    }
  }
  return -1;
}

// Point q NOT outside face f by EXACT orient2d: for CCW-face orient2d(edge, q) ≥ 0 on all three edges
// (on edge = 0 allowed). Use for containment of new trace points (snap-round to grid ≤1 cell).
bool insideFace(const Dcel &d, int f, const Point &q)
{
  for (int k = 0; k < 3; ++k)
  {
    const int he = 3 * f + k;
    const Point &a = d.vertices[static_cast<std::size_t>(d.halfEdges[static_cast<std::size_t>(he)].origin)];
    const Point &b = d.vertices[static_cast<std::size_t>(halfEdgeDest(d, he))];
    if (orient2d(a, b, q) < 0)
    {
      return false;
    }
  }
  return true;
}

// Point on edge v→other at parameter t∈[0,1], snapped to grid.
Point onEdge(const Point &v, const Point &other, double t)
{
  return Point{static_cast<std::int64_t>(std::lround(static_cast<double>(v.x) + t * (other.x - v.x))),
               static_cast<std::int64_t>(std::lround(static_cast<double>(v.y) + t * (other.y - v.y)))};
}

// Context of one face-step of trace: face f, entry edge v→other, previous trace point prev.
struct CutStep
{
  const TinField &tin;
  const Dcel &d;
  int f;
  Point v;
  Point other;
  Point prev;
};

// Transverse deviation of point q from slope line ff through prev: signed |TD| when |dir|=1 (Orlandini-Moretti).
double signedTd(const Point &prev, const Point &q, const FaceFlow &ff)
{
  return static_cast<double>(q.x - prev.x) * ff.dirY - static_cast<double>(q.y - prev.y) * ff.dirX;
}

// Non-dispersive candidate on incoming edge v→other of face f: position t∈(0,1) minimizing accumulated
// transverse deviation |carry + TD(prev→q)| from face slope line (Orlandini-Moretti TD, dossier §6.2).
// carry compensates for drift of previous steps — trace returns to slope (D8-LTD). Point strictly inside f.
Point slopeCut(const CutStep &s, double &carry)
{
  const FaceFlow ff = faceFlowDirection(s.tin, s.f);
  if (ff.isFlat)
  {
    return onEdge(s.v, s.other, 0.5);
  }
  double bestT = 0.5;
  double bestCost = 1e300;
  for (int i = 1; i <= 7; ++i) // t∈(0,1) open: point STRICTLY on edge, not at node-vertex (no duplicates)
  {
    const double t = static_cast<double>(i) / 8.0;
    const Point q = onEdge(s.v, s.other, t);
    if (insideFace(s.d, s.f, q) && std::fabs(carry + signedTd(s.prev, q, ff)) < bestCost)
    {
      bestCost = std::fabs(carry + signedTd(s.prev, q, ff));
      bestT = t;
    }
  }
  const Point q = onEdge(s.v, s.other, bestT);
  carry += signedTd(s.prev, q, ff);
  return q;
}

// Smooth trace of one vertex-path: endpoints (saddle/extremum) immutable, EACH internal vertex replaced
// by point on incoming edge, shifted along face slope — vertex angle cut (non-dispersive). Points
// strictly inside face by orient2d.
SmoothPath smoothOne(const TinField &tin, const Dcel &d, const SurfacePath &p)
{
  SmoothPath out;
  out.isChannel = p.isChannel;
  const std::vector<Point> &V = tin.ct.mesh.vertices;
  const int n = static_cast<int>(p.vertices.size());
  const auto vp = [&](int k) -> const Point &
  { return V[static_cast<std::size_t>(p.vertices[static_cast<std::size_t>(k)])]; };
  out.pts.push_back(vp(0)); // original-start
  out.face.push_back(n >= 2 ? halfEdgeOf(d, p.vertices[0], p.vertices[1]) / 3 : -1);
  double carry = 0.0;
  for (int k = 1; k + 1 < n; ++k) // only interior: endpoints immutable
  {
    const int he = halfEdgeOf(d, p.vertices[static_cast<std::size_t>(k - 1)], p.vertices[static_cast<std::size_t>(k)]);
    const int f = he < 0 ? -1 : he / 3;
    const Point q = f < 0 ? vp(k) : slopeCut(CutStep{tin, d, f, vp(k), vp(k - 1), out.pts.back()}, carry);
    out.pts.push_back(q);
    out.face.push_back(f);
  }
  out.pts.push_back(vp(n - 1)); // original-end
  out.face.push_back(
      n >= 2
          ? halfEdgeOf(d, p.vertices[static_cast<std::size_t>(n - 2)], p.vertices[static_cast<std::size_t>(n - 1)]) / 3
          : -1);
  return out;
}

} // namespace

std::vector<SmoothPath> smoothNetwork(const TinField &tin, const Dcel &dcel, const std::vector<SurfacePath> &net)
{
  std::vector<SmoothPath> out;
  out.reserve(net.size());
  for (const SurfacePath &p : net)
  {
    out.push_back(smoothOne(tin, dcel, p));
  }
  return out;
}

std::vector<CriticalPoint> classifyCritical(const TinField &tin, const Dcel &dcel)
{
  const int nv = static_cast<int>(dcel.vertices.size());
  const std::vector<int> vertOut = firstHalfEdgePerVertex(dcel);
  std::vector<CriticalPoint> out(static_cast<std::size_t>(nv));
  for (int v = 0; v < nv; ++v)
  {
    const int he = vertOut[static_cast<std::size_t>(v)];
    const CriticalKind k = (he < 0) ? CriticalKind::Regular : classify(tin, v, oneRing(dcel, he));
    out[static_cast<std::size_t>(v)] = CriticalPoint{v, k};
  }
  return out;
}

std::vector<SurfacePath> traceNetwork(const TinField &tin, const Dcel &dcel)
{
  const std::vector<int> vertOut = firstHalfEdgePerVertex(dcel);
  std::vector<SurfacePath> out;
  for (const CriticalPoint &c : classifyCritical(tin, dcel))
  {
    if (c.kind != CriticalKind::Saddle)
    {
      continue;
    }
    out.push_back(SurfacePath{walkSlope(tin, dcel, vertOut, c.vertex, true), true});   // channel → pit
    out.push_back(SurfacePath{walkSlope(tin, dcel, vertOut, c.vertex, false), false}); // ridge → peak
  }
  return out;
}

std::vector<SurfacePath> traceNetworkPruned(const TinField &tin, const Dcel &dcel, const AnisoField &af,
                                            int minCoreVertices)
{
  const std::vector<int> vertOut = firstHalfEdgePerVertex(dcel);
  const TraceView tv{tin, dcel, af, vertOut};
  std::vector<SurfacePath> out;
  for (const SurfacePath &p : traceNetwork(tin, dcel))
  {
    SurfacePath core = trimToCore(tv, p);
    if (static_cast<int>(core.vertices.size()) >= minCoreVertices)
    {
      out.push_back(std::move(core));
    }
  }
  return out;
}

std::vector<double> vertexAccum(const FlowAccum &fa, const AnisoField &af)
{
  std::vector<double> out(af.incident.size(), 0.0);
  for (std::size_t v = 0; v < af.incident.size(); ++v)
  {
    double mx = 0.0;
    for (const int he : af.incident[v])
    {
      const std::size_t f = static_cast<std::size_t>(he / 3);
      if (f < fa.area.size())
      {
        mx = std::max(mx, fa.area[f]);
      }
    }
    out[v] = mx;
  }
  return out;
}

namespace
{

// Median of accumulation value over INTERIOR vertices of line (endpoints-saddle/extremum excluded). <3 vertices → 0.
double pathSignificance(const SurfacePath &p, const std::vector<double> &vertArea)
{
  const int n = static_cast<int>(p.vertices.size());
  if (n < 3)
  {
    return 0.0;
  }
  std::vector<double> vals;
  vals.reserve(static_cast<std::size_t>(n - 2));
  for (int i = 1; i < n - 1; ++i)
  {
    vals.push_back(vertArea[static_cast<std::size_t>(p.vertices[static_cast<std::size_t>(i)])]);
  }
  std::sort(vals.begin(), vals.end());
  return vals[vals.size() / 2];
}

} // namespace

std::vector<SurfacePath> pruneBySignificance(const std::vector<SurfacePath> &net,
                                             const std::vector<double> &drainageVert,
                                             const std::vector<double> &dispersalVert, double minArea)
{
  std::vector<SurfacePath> out;
  for (const SurfacePath &p : net)
  {
    const std::vector<double> &va = p.isChannel ? drainageVert : dispersalVert;
    if (pathSignificance(p, va) >= minArea)
    {
      out.push_back(p);
    }
  }
  return out;
}

namespace
{

// Per-face mean depth — the scalar the flooding merge tree sweeps (basins deep-first, crests shallow-first).
std::vector<double> faceMeanDepth(const TinField &tin)
{
  const std::size_t nf = tin.ct.mesh.triangles.size();
  std::vector<double> fv(nf, 0.0);
  for (std::size_t f = 0; f < nf; ++f)
  {
    const std::array<double, 3> z = faceDepths(tin, static_cast<int>(f));
    fv[f] = (z[0] + z[1] + z[2]) / 3.0;
  }
  return fv;
}

// Identity of the strongest flood branch touching each vertex: its persistence and stable id (seedFace).
// Branch->faces partition the faces, so each face carries one branch; a vertex takes the max-persistence one
// over its incident faces (the origin of half-edge h lies on face h/3).
struct VertexBranch
{
  std::vector<double> pers;
  std::vector<int> seed;
};

VertexBranch liftBranches(const Dcel &dcel, const std::vector<double> &faceValue, FloodPolarity polarity)
{
  std::vector<double> facePers(faceValue.size(), 0.0);
  std::vector<int> faceSeed(faceValue.size(), -1);
  for (const FloodFeature &b : floodMergeTree(faceValue, dcel, polarity))
  {
    for (const int f : b.faces)
    {
      facePers[static_cast<std::size_t>(f)] = b.persistence;
      faceSeed[static_cast<std::size_t>(f)] = b.seedFace;
    }
  }
  VertexBranch vb{std::vector<double>(dcel.vertices.size(), 0.0), std::vector<int>(dcel.vertices.size(), -1)};
  for (std::size_t h = 0; h < dcel.halfEdges.size(); ++h)
  {
    const std::size_t v = static_cast<std::size_t>(dcel.halfEdges[h].origin);
    if (facePers[h / 3] > vb.pers[v])
    {
      vb.pers[v] = facePers[h / 3];
      vb.seed[v] = faceSeed[h / 3];
    }
  }
  return vb;
}

// Depth relief of an arc: |depth(saddle) - depth(extremum)|; the main stem of a basin has the largest.
double arcSpan(const TinField &tin, const SurfacePath &p)
{
  return std::fabs(tin.depth[static_cast<std::size_t>(p.vertices.back())] -
                   tin.depth[static_cast<std::size_t>(p.vertices.front())]);
}

// One representative arc per significant branch: among arcs of the requested type sharing a terminal
// extremum branch (persistence >= minPersistence), keep the largest-span main stem. Deterministic: ties in
// span keep the earlier arc, output ordered by branch seed (std::map).
std::vector<SurfacePath> representativePerBranch(const std::vector<SurfacePath> &raw, const TinField &tin,
                                                 const VertexBranch &vb, double minPersistence, bool channel)
{
  std::map<int, std::size_t> best;
  for (std::size_t i = 0; i < raw.size(); ++i)
  {
    const SurfacePath &p = raw[i];
    if (p.isChannel != channel || p.vertices.size() < 2)
    {
      continue;
    }
    const std::size_t ext = static_cast<std::size_t>(p.vertices.back());
    if (vb.seed[ext] < 0 || vb.pers[ext] < minPersistence)
    {
      continue;
    }
    const auto it = best.find(vb.seed[ext]);
    if (it == best.end() || arcSpan(tin, p) > arcSpan(tin, raw[it->second]))
    {
      best[vb.seed[ext]] = i;
    }
  }
  std::vector<SurfacePath> out;
  for (const auto &kv : best)
  {
    out.push_back(raw[kv.second]);
  }
  return out;
}

} // namespace

std::vector<SurfacePath> persistentNetwork(const TinField &tin, const Dcel &dcel, double minPersistence)
{
  const std::vector<SurfacePath> raw = traceNetwork(tin, dcel);
  const std::vector<double> fv = faceMeanDepth(tin);
  std::vector<SurfacePath> out =
      representativePerBranch(raw, tin, liftBranches(dcel, fv, FloodPolarity::Deep), minPersistence, true);
  for (SurfacePath &r :
       representativePerBranch(raw, tin, liftBranches(dcel, fv, FloodPolarity::Shallow), minPersistence, false))
  {
    out.push_back(std::move(r));
  }
  return out;
}

} // namespace leadline
