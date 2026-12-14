#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <vector>

#include "cdt.h"
#include "dcel_ops.h"
#include "geomorph/thalweg.h"
#include "predicates.h"
#include "seabed.h"
#include "seabed_fixture.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "test_harness.h"
#include "tin_build.h"

using namespace leadline;

namespace
{
// Fan of 6 triangles around center v0; cz — depth of center, rz — depth of ring.
TinField fan6(double cz, double rz)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {500, 866}, {-500, 866}, {-1000, 0}, {-500, -866}, {500, -866}};
  t.triangles = {{0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 5}, {0, 5, 6}, {0, 6, 1}};
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, {cz, rz, rz, rz, rz, rz, rz});
}
// Fan of 4 triangles; ring alternates depths a,b,a,b.
TinField fan4(double cz, double a, double b)
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {0, 1000}, {-1000, 0}, {0, -1000}};
  t.triangles = {{0, 1, 2}, {0, 2, 3}, {0, 3, 4}, {0, 4, 1}};
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, {cz, a, b, a, b});
}
CriticalKind kindOf(const TinField &tin) { return classifyCritical(tin, buildDcel(tin.ct))[0].kind; }

// Does a half-edge DCEL from u to w exist (adjacent path vertices must be connected by TIN edge).
bool edgeExists(const Dcel &d, int u, int w)
{
  for (std::size_t h = 0; h < d.halfEdges.size(); ++h)
  {
    if (d.halfEdges[h].origin == u && halfEdgeDest(d, static_cast<int>(h)) == w)
    {
      return true;
    }
  }
  return false;
}

// Analytic seabed curve 201×201 in world — single source for network tests, built once
// and shared by all read-only tests (097, path 2). 201 load-bearing: thalweg_pruned_channel_on_axis
// requires channel-axis resolution for minOffset < 5 — breaks at 101.
const Stage4Mesh &seabedMesh() { return lltest::sharedAnalyticScene(GridSpec{201, 201, 0.0, 0.0, 5.0, 5.0}).mesh; }
} // namespace

// Known configurations: center deeper than ring → Pit (channel bottom); shallower → Peak (ridge); alternating → Saddle.
LL_TEST(thalweg_critical_pit_peak_saddle)
{
  CHECK(kindOf(fan6(10.0, 5.0)) == CriticalKind::Pit);         // center deeper → local minimum elevation
  CHECK(kindOf(fan6(5.0, 10.0)) == CriticalKind::Peak);        // center shallower → local maximum elevation
  CHECK(kindOf(fan4(7.0, 5.0, 10.0)) == CriticalKind::Saddle); // 4 sign changes
  CHECK(kindOf(fan6(7.0, 7.0)) == CriticalKind::Pit);          // flat: tie-break by index → deterministic extremum
}

// Run on REAL analytic seabed: pits (channel) and peaks (shoal) present, determinism.
LL_TEST(thalweg_critical_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<CriticalPoint> cp = classifyCritical(mesh.tin, mesh.dcel);
  int pits = 0, peaks = 0, saddles = 0;
  for (const CriticalPoint &c : cp)
  {
    pits += c.kind == CriticalKind::Pit ? 1 : 0;
    peaks += c.kind == CriticalKind::Peak ? 1 : 0;
    saddles += c.kind == CriticalKind::Saddle ? 1 : 0;
  }
  std::fprintf(stderr, "  critical on seabed: vertices=%zu pits=%d peaks=%d saddles=%d\n", cp.size(), pits, peaks,
               saddles);
  CHECK(pits > 0);                                                  // channel/pits yield pits
  CHECK(peaks > 0);                                                 // shoal/ridge yield peaks
  CHECK(classifyCritical(mesh.tin, mesh.dcel).size() == cp.size()); // determinism
}

// Network tracing on seabed: channels strictly deepen (steepest descent), ridges shallow; determinism.
LL_TEST(thalweg_network_descends_on_seabed)
{
  const GridSpec spec{101, 101, 0.0, 0.0, 10.0, 10.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<SurfacePath> net = traceNetwork(mesh.tin, mesh.dcel);
  int channels = 0, ridges = 0, multi = 0;
  for (const SurfacePath &p : net)
  {
    (p.isChannel ? channels : ridges)++;
    if (p.vertices.size() < 2)
    {
      continue;
    }
    ++multi;
    const double z0 = mesh.tin.depth[static_cast<std::size_t>(p.vertices.front())];
    const double z1 = mesh.tin.depth[static_cast<std::size_t>(p.vertices.back())];
    if (p.isChannel)
    {
      CHECK(z1 >= z0); // channel leads down (deeper)
    }
    else
    {
      CHECK(z1 <= z0); // ridge leads up (shallower)
    }
  }
  std::fprintf(stderr, "  network on seabed: channels=%d ridges=%d (multi-segment=%d)\n", channels, ridges, multi);
  CHECK(channels > 0);
  CHECK(ridges > 0);
  CHECK(multi > 0);
  CHECK(traceNetwork(mesh.tin, mesh.dcel).size() == net.size()); // determinism
}

// 028-improve: pruning by plan-curvature sign (Hooshyar 2016, curvature-criterion) removes spurious
// lines — after pruning ≥1 channel remains, its vertex lies on channel axis x=520+120·sin(0.0055·y).
LL_TEST(thalweg_pruned_channel_on_axis)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  int channels = 0;
  double minOffset = 1e9;
  for (const SurfacePath &p : net)
  {
    if (!p.isChannel)
    {
      continue;
    }
    ++channels;
    for (const int v : p.vertices)
    {
      const double wx = mesh.quant.toWorldX(V[static_cast<std::size_t>(v)].x);
      const double wy = mesh.quant.toWorldY(V[static_cast<std::size_t>(v)].y);
      const double off = std::fabs(wx - (520.0 + 120.0 * std::sin(0.0055 * wy)));
      minOffset = off < minOffset ? off : minOffset;
    }
  }
  std::fprintf(stderr, "  pruned: channels=%d min cross-distance to axis=%.2fm\n", channels, minOffset);
  CHECK(channels >= 1);    // channel extracted
  CHECK(net.size() < 22U); // pruning actually removed spurious (raw=22 on this seabed)
  CHECK(minOffset < 5.0);  // channel vertex lies on channel bottom (verified: ~0.08m)
}

// Determinism: two runs yield byte-identical export (path order, type, vertices).
LL_TEST(thalweg_pruned_deterministic)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> a = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SurfacePath> b = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  CHECK(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].isChannel == b[i].isChannel);
    CHECK(a[i].vertices == b[i].vertices);
  }
}

// Containment: trace follows TIN edges — each path vertex valid, each adjacent pair connected by
// DCEL edge (no new nodes at this stage; originals unmoved — indices into original array).
LL_TEST(thalweg_paths_on_real_edges)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const int nv = static_cast<int>(mesh.tin.ct.mesh.vertices.size());
  int checked = 0;
  for (const SurfacePath &p : net)
  {
    for (std::size_t k = 0; k + 1 < p.vertices.size(); ++k)
    {
      CHECK(p.vertices[k] >= 0 && p.vertices[k] < nv);
      CHECK(edgeExists(mesh.dcel, p.vertices[k], p.vertices[k + 1]));
      ++checked;
    }
  }
  std::fprintf(stderr, "  containment: segments checked=%d\n", checked);
  CHECK(checked > 0);
}

namespace
{
// Total turning (turning angle, radians) of polyline — measure of trace dispersity (D8-zigzags).
double totalTurning(const std::vector<Point> &pts)
{
  double s = 0.0;
  for (std::size_t k = 1; k + 1 < pts.size(); ++k)
  {
    const double ax = static_cast<double>(pts[k].x - pts[k - 1].x);
    const double ay = static_cast<double>(pts[k].y - pts[k - 1].y);
    const double bx = static_cast<double>(pts[k + 1].x - pts[k].x);
    const double by = static_cast<double>(pts[k + 1].y - pts[k].y);
    const double na = std::hypot(ax, ay), nb = std::hypot(bx, by);
    if (na < 1e-9 || nb < 1e-9)
    {
      continue;
    }
    const double c = std::max(-1.0, std::min(1.0, (ax * bx + ay * by) / (na * nb)));
    s += std::acos(c);
  }
  return s;
}
double rawTurning(const std::vector<int> &vids, const std::vector<Point> &V)
{
  std::vector<Point> pts;
  for (const int v : vids)
  {
    pts.push_back(V[static_cast<std::size_t>(v)]);
  }
  return totalTurning(pts);
}
} // namespace

// 028b: face-based slowline (Orlandini-Moretti 2014) smoother than edge-following — total trace turning over
// ENTIRE network strictly less than dispersed vertex-network on analytic channel+shoal.
LL_TEST(thalweg_smooth_less_turning)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SmoothPath> sm = smoothNetwork(mesh.tin, mesh.dcel, net);
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  double rawSum = 0.0, smoothSum = 0.0;
  for (const SurfacePath &p : net)
  {
    rawSum += rawTurning(p.vertices, V);
  }
  for (const SmoothPath &p : sm)
  {
    smoothSum += totalTurning(p.pts);
  }
  std::fprintf(stderr, "  smoothness: raw turning=%.2f rad, smooth=%.2f rad (−%.0f%%)\n", rawSum, smoothSum,
               100.0 * (rawSum - smoothSum) / rawSum);
  CHECK(sm.size() == net.size());
  CHECK(smoothSum < rawSum);        // non-dispersed trace straightens zigzags
  CHECK(smoothSum < 0.85 * rawSum); // and noticeably — not marginally
}

// Containment: EVERY new trace point (interior, face≥0) strictly inside its face by EXACT orient2d
// — for CCW-face orient2d(edge, point) ≥ 0 on all three edges. Endpoints — original vertices (face may
// belong to adjacent face, check only interior with valid face).
LL_TEST(thalweg_smooth_containment_orient2d)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SmoothPath> sm = smoothNetwork(mesh.tin, mesh.dcel, net);
  const Dcel &d = mesh.dcel;
  int checked = 0;
  for (const SmoothPath &p : sm)
  {
    REQUIRE(p.pts.size() == p.face.size());
    for (std::size_t k = 1; k + 1 < p.pts.size(); ++k) // interior points
    {
      const int f = p.face[k];
      if (f < 0)
      {
        continue;
      }
      for (int e = 0; e < 3; ++e)
      {
        const int he = 3 * f + e;
        const Point &a = d.vertices[static_cast<std::size_t>(d.halfEdges[static_cast<std::size_t>(he)].origin)];
        const Point &b = d.vertices[static_cast<std::size_t>(halfEdgeDest(d, he))];
        CHECK(orient2d(a, b, p.pts[k]) >= 0); // not outside face (on edge = 0 ok)
      }
      ++checked;
    }
  }
  std::fprintf(stderr, "  containment: new points checked=%d\n", checked);
  CHECK(checked > 0);
}

// Originals immutable: first and last point of each smooth trace EQUAL original vertex-path endpoints
// (zero coordinate offset).
LL_TEST(thalweg_smooth_endpoints_immutable)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SmoothPath> sm = smoothNetwork(mesh.tin, mesh.dcel, net);
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  for (std::size_t i = 0; i < net.size(); ++i)
  {
    REQUIRE(!sm[i].pts.empty());
    CHECK(sm[i].pts.front() == V[static_cast<std::size_t>(net[i].vertices.front())]);
    CHECK(sm[i].pts.back() == V[static_cast<std::size_t>(net[i].vertices.back())]);
  }
}

// Determinism: two smoothNetwork runs → byte-identical points and faces.
LL_TEST(thalweg_smooth_deterministic)
{
  const Stage4Mesh &mesh = seabedMesh();
  const std::vector<SurfacePath> net = traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  const std::vector<SmoothPath> a = smoothNetwork(mesh.tin, mesh.dcel, net);
  const std::vector<SmoothPath> b = smoothNetwork(mesh.tin, mesh.dcel, net);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].pts == b[i].pts);
    CHECK(a[i].face == b[i].face);
  }
}

// vertexAccum: per-vertex accumulation = max over incident faces (af.incident[v] → face = he/3).
LL_TEST(thalweg_vertex_accum_max_incident_face)
{
  FlowAccum fa;
  fa.area = {10.0, 20.0, 30.0}; // areas/accumulation of three faces
  AnisoField af;
  af.incident.resize(3);
  af.incident[0] = {0, 1}; // faces 0,0 → max 10
  af.incident[1] = {3, 6}; // faces 1,2 → max 30
  af.incident[2] = {4};    // face 1 → 20
  const std::vector<double> va = vertexAccum(fa, af);
  REQUIRE(va.size() == 3);
  CHECK(va[0] == 10.0);
  CHECK(va[1] == 30.0);
  CHECK(va[2] == 20.0);
}

// pruneBySignificance (Moretti-Orlandini): keep channel by drainage-area, ridge by dispersal-area;
// cut line below threshold. Significance = median over INTERIOR vertices (ends excluded).
LL_TEST(thalweg_prune_by_significance)
{
  const std::vector<double> drain = {1.0, 200.0, 1.0, 1.0}; // interior vertex 1 of channel: high drainage
  const std::vector<double> disp = {1.0, 8.0, 1.0, 1.0};    // interior vertex 1 of ridge: low dispersal
  std::vector<SurfacePath> net;
  net.push_back(SurfacePath{{0, 1, 2}, true});  // channel: sig=drain[1]=200 ≥ 50 → keep
  net.push_back(SurfacePath{{0, 1, 2}, false}); // ridge: sig=disp[1]=8 < 50 → cut
  const std::vector<SurfacePath> out = pruneBySignificance(net, drain, disp, 50.0);
  REQUIRE(out.size() == 1);
  CHECK(out[0].isChannel == true); // only significant channel remains
}

namespace
{
double depthRangeOf(const TinField &tin)
{
  double lo = 1e300, hi = -1e300;
  for (const double d : tin.depth)
  {
    lo = std::min(lo, d);
    hi = std::max(hi, d);
  }
  return hi - lo;
}
} // namespace

// #108 persistence cancellation: at a threshold that keeps only a handful of arcs, the MAIN channel survives
// (its vertices lie on the analytic channel axis x=520+120·sin(0.0055·y)) — noise separatrices cancelled,
// main thalweg intact — while the raw per-saddle fan (dozens of arcs) is collapsed to that handful.
LL_TEST(thalweg_persistent_channel_survives)
{
  const Stage4Mesh &mesh = seabedMesh();
  const double thr = 0.10 * depthRangeOf(mesh.tin);
  const std::vector<SurfacePath> net = persistentNetwork(mesh.tin, mesh.dcel, thr);
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  int channels = 0;
  double minOffset = 1e9;
  for (const SurfacePath &p : net)
  {
    if (!p.isChannel)
    {
      continue;
    }
    ++channels;
    for (const int v : p.vertices)
    {
      const double wx = mesh.quant.toWorldX(V[static_cast<std::size_t>(v)].x);
      const double wy = mesh.quant.toWorldY(V[static_cast<std::size_t>(v)].y);
      minOffset = std::min(minOffset, std::fabs(wx - (520.0 + 120.0 * std::sin(0.0055 * wy))));
    }
  }
  std::fprintf(stderr, "  persistent thr=%.2fm: arcs=%zu channels=%d axis-dist=%.2fm\n", thr, net.size(), channels,
               minOffset);
  CHECK(channels >= 1);                                         // main channel survives cancellation
  CHECK(net.size() < traceNetwork(mesh.tin, mesh.dcel).size()); // raw per-saddle fan collapsed
  CHECK(minOffset < 8.0);                                       // survivor lies on the channel trough, not across
}

// #108 monotonicity: raising the persistence threshold cancels MORE (noise pairs go first), but the most
// significant feature never fully cancels — "small noise bump removed without breaking the main arc".
LL_TEST(thalweg_persistent_monotone_in_threshold)
{
  const Stage4Mesh &mesh = seabedMesh();
  const double r = depthRangeOf(mesh.tin);
  const std::size_t nSmall = persistentNetwork(mesh.tin, mesh.dcel, 0.05 * r).size();
  const std::size_t nLarge = persistentNetwork(mesh.tin, mesh.dcel, 0.30 * r).size();
  std::fprintf(stderr, "  persistent monotone: thr 5%%->%zu arcs, 30%%->%zu arcs\n", nSmall, nLarge);
  CHECK(nLarge <= nSmall); // higher persistence cancels more
  CHECK(nLarge >= 1);      // the most significant feature is the last to go
}

// #108 determinism: fixed traversal + std::map ordering → byte-identical network across runs.
LL_TEST(thalweg_persistent_deterministic)
{
  const Stage4Mesh &mesh = seabedMesh();
  const double thr = 0.10 * depthRangeOf(mesh.tin);
  const std::vector<SurfacePath> a = persistentNetwork(mesh.tin, mesh.dcel, thr);
  const std::vector<SurfacePath> b = persistentNetwork(mesh.tin, mesh.dcel, thr);
  REQUIRE(a.size() == b.size());
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    CHECK(a[i].isChannel == b[i].isChannel);
    CHECK(a[i].vertices == b[i].vertices);
  }
}
