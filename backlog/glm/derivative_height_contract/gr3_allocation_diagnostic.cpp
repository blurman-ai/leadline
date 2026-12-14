#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <map>
#include <numeric>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_io.h"
#include "dcel.h"
#include "densify.h"
#include "interpolate/insert_generators.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/strip_common.h"
#include "interpolate/tension_surface.h"
#include "quantizer.h"
#include "tin_build.h"
#include "tin_face.h"

using namespace leadline;

namespace
{

struct CapsuleRegion
{
  double ax = 35340.37;
  double ay = 51695.47;
  double bx = 36160.60;
  double by = 51665.77;
  double radiusM = 1000.0;

  [[nodiscard]] bool contains(double x, double y) const
  {
    const double dx = bx - ax;
    const double dy = by - ay;
    const double len2 = dx * dx + dy * dy;
    const double t = len2 > 0.0 ? std::clamp(((x - ax) * dx + (y - ay) * dy) / len2, 0.0, 1.0) : 0.0;
    const double px = ax + t * dx;
    const double py = ay + t * dy;
    return std::hypot(x - px, y - py) <= radiusM;
  }
};

struct SoundingCheck
{
  double depth = 0.0;
  double x = 0.0;
  double y = 0.0;
  double distanceM = 0.0;
};

SoundingCheck checkSounding(const SparseChart &chart, const Quantizer &q, double x, double y, double depth)
{
  SoundingCheck out;
  double best = 1e100;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic || s.depth != depth)
    {
      continue;
    }
    const double wx = q.toWorldX(s.pos.x);
    const double wy = q.toWorldY(s.pos.y);
    const double d = std::hypot(wx - x, wy - y);
    if (d < best)
    {
      best = d;
      out = SoundingCheck{depth, wx, wy, d};
    }
  }
  return out;
}

struct NodeCounts
{
  int originalInside = 0;
  int insertedInside = 0;
  int originalOutside = 0;
  int insertedOutside = 0;
  std::map<int, int> insertedInsideByKind;
  std::map<int, int> insertedOutsideByKind;
};

struct FaceStats
{
  int inside = 0;
  int outside = 0;
  double meanInside = 0.0;
  double meanOutside = 0.0;
  std::vector<double> insideValues;
  std::vector<double> outsideValues;
};

double medianOf(std::vector<double> v)
{
  if (v.empty())
  {
    return 0.0;
  }
  std::sort(v.begin(), v.end());
  return v[v.size() / 2];
}

void addFace(FaceStats &st, bool inside, double meanEdge)
{
  if (inside)
  {
    ++st.inside;
    st.meanInside += meanEdge;
    st.insideValues.push_back(meanEdge);
  }
  else
  {
    ++st.outside;
    st.meanOutside += meanEdge;
    st.outsideValues.push_back(meanEdge);
  }
}

void printFaceStats(const char *tag, FaceStats st)
{
  st.meanInside = st.inside > 0 ? st.meanInside / st.inside : 0.0;
  st.meanOutside = st.outside > 0 ? st.meanOutside / st.outside : 0.0;
  std::printf("%s faces_inside=%d mean_edge_in=%.1f median_edge_in=%.1f faces_outside=%d mean_edge_out=%.1f "
              "median_edge_out=%.1f\n",
              tag, st.inside, st.meanInside, medianOf(st.insideValues), st.outside, st.meanOutside,
              medianOf(st.outsideValues));
}

struct AuditCounts
{
  std::map<std::string, int> inside;
  std::map<std::string, int> outside;
  std::map<std::string, int> rejectedInside;
  std::map<std::string, int> rejectedOutside;
};

struct ValueStats
{
  std::vector<double> priority;
  std::vector<double> benefit;
  std::vector<double> meanEdge;
};

struct AuditValues
{
  std::map<std::string, ValueStats> inside;
  std::map<std::string, ValueStats> outside;
};

void addAuditValues(const std::vector<AuditRow> &audit, const Quantizer &q, const CapsuleRegion &region,
                    AuditValues &out)
{
  for (const AuditRow &row : audit)
  {
    if (row.event != AuditEvent::Generated && row.event != AuditEvent::Inserted)
    {
      continue;
    }
    const bool inside =
        region.contains(q.toWorldX(static_cast<std::int64_t>(row.x)), q.toWorldY(static_cast<std::int64_t>(row.y)));
    const std::string key = std::string(auditEventName(row.event)) + "/" + insertKindName(row.kind);
    ValueStats &dst = (inside ? out.inside : out.outside)[key];
    dst.priority.push_back(row.priority);
    dst.benefit.push_back(row.benefitM);
    dst.meanEdge.push_back(row.meanEdgeM);
  }
}

void printValueStats(const char *label, const std::map<std::string, ValueStats> &m)
{
  for (const auto &kv : m)
  {
    std::printf("%s %s n=%zu priority_mean=%.2f priority_med=%.2f benefit_med=%.1f edge_med=%.1f\n", label,
                kv.first.c_str(), kv.second.priority.size(),
                kv.second.priority.empty()
                    ? 0.0
                    : std::accumulate(kv.second.priority.begin(), kv.second.priority.end(), 0.0) /
                          kv.second.priority.size(),
                medianOf(kv.second.priority), medianOf(kv.second.benefit), medianOf(kv.second.meanEdge));
  }
}

void countAudit(const std::vector<AuditRow> &audit, const Quantizer &q, const CapsuleRegion &region, AuditCounts &out)
{
  for (const AuditRow &row : audit)
  {
    const bool inside =
        region.contains(q.toWorldX(static_cast<std::int64_t>(row.x)), q.toWorldY(static_cast<std::int64_t>(row.y)));
    std::map<std::string, int> &dst = inside ? out.inside : out.outside;
    const std::string key = std::string(auditEventName(row.event)) + "/" + insertKindName(row.kind);
    ++dst[key];
    if (row.event == AuditEvent::Rejected)
    {
      const std::string rkey = std::string(rejectReasonName(row.reason)) + "/" + insertKindName(row.kind);
      ++(inside ? out.rejectedInside : out.rejectedOutside)[rkey];
    }
  }
}

void printMap(const char *label, const std::map<std::string, int> &m)
{
  std::printf("%s", label);
  for (const auto &kv : m)
  {
    std::printf(" %s=%d", kv.first.c_str(), kv.second);
  }
  std::printf("\n");
}

void countCanonicalNodes(const InsertScheduler &sched, const Quantizer &q, const CapsuleRegion &region, NodeCounts &out)
{
  std::map<std::pair<std::int64_t, std::int64_t>, int> kindByPoint;
  for (const AuditRow &row : sched.audit())
  {
    if (row.event == AuditEvent::Inserted)
    {
      kindByPoint[{static_cast<std::int64_t>(row.x), static_cast<std::int64_t>(row.y)}] = static_cast<int>(row.kind);
    }
  }
  const CdtInput &input = sched.input();
  for (std::size_t i = 0; i < input.nodes.size(); ++i)
  {
    const Point &p = input.nodes[i];
    const bool inside = region.contains(q.toWorldX(p.x), q.toWorldY(p.y));
    if (static_cast<int>(i) < sched.originalNodeCount())
    {
      ++(inside ? out.originalInside : out.originalOutside);
      continue;
    }
    ++(inside ? out.insertedInside : out.insertedOutside);
    const auto it = kindByPoint.find({p.x, p.y});
    const int kind = it != kindByPoint.end() ? it->second : -1;
    ++(inside ? out.insertedInsideByKind : out.insertedOutsideByKind)[kind];
  }
}

void printNodeCounts(const char *tag, const NodeCounts &n)
{
  std::printf("%s nodes_in_orig=%d nodes_in_inserted=%d nodes_out_orig=%d nodes_out_inserted=%d", tag, n.originalInside,
              n.insertedInside, n.originalOutside, n.insertedOutside);
  for (const auto &kv : n.insertedInsideByKind)
  {
    std::printf(" in_kind%d=%d", kv.first, kv.second);
  }
  for (const auto &kv : n.insertedOutsideByKind)
  {
    std::printf(" out_kind%d=%d", kv.first, kv.second);
  }
  std::printf("\n");
}

struct DiagCounts
{
  std::map<std::string, int> inside;
  std::map<std::string, int> outside;
};

void countDiagnostics(const ChartEvidence &evidence, const LiveCdt &mesh, const Quantizer &q,
                      const CapsuleRegion &region, DiagCounts &out)
{
  for (int face = 0; face < mesh.faceCount(); ++face)
  {
    const FaceEvidenceDiagnostic d = evidence.diagnoseFace(mesh, face);
    const bool inside = region.contains(q.toWorldX(d.centroid.x), q.toWorldY(d.centroid.y));
    const std::string key =
        std::string("coarse_") + coarseDiagnosticName(d.coarse) + "|ear_" + earDiagnosticName(d.ear);
    ++(inside ? out.inside : out.outside)[key];
  }
}

FaceStats canonicalFaceStats(const LiveCdt &mesh, const Quantizer &q, const CapsuleRegion &region)
{
  FaceStats out;
  for (int face = 0; face < mesh.faceCount(); ++face)
  {
    const P1Triangle tri = mesh.faceP1(face);
    const Point c = centroid(tri);
    addFace(out, region.contains(q.toWorldX(c.x), q.toWorldY(c.y)), strip_detail::triMeanEdgeM(tri.a, tri.b, tri.c, q));
  }
  return out;
}

void runCanonical(const SparseChart &chart, const Quantizer &q, const CapsuleRegion &region, int budget,
                  bool profileSpanning)
{
  SchedulerParams params;
  params.budget = budget;
  params.profileSpanning = profileSpanning;
  const CdtInput input = cdtInputFromChart(chart);
  const ChartEvidence evidence(chart, input, params);
  InsertScheduler sched(input, evidence.sources(), chart, params);
  sched.run();
  NodeCounts nodes;
  countCanonicalNodes(sched, q, region, nodes);
  AuditCounts audit;
  countAudit(sched.audit(), q, region, audit);
  AuditValues values;
  addAuditValues(sched.audit(), q, region, values);
  DiagCounts diag;
  countDiagnostics(evidence, sched.mesh(), q, region, diag);
  std::printf("CANONICAL budget=%d profile=%d inserted=%d pending=%d coarse=%d ears=%d pockets=%d\n", budget,
              profileSpanning ? 1 : 0, sched.stats().inserted, sched.stats().pending, sched.stats().insertedCoarse,
              sched.stats().insertedEars, sched.stats().insertedPockets);
  printNodeCounts("CANONICAL", nodes);
  for (const double radius : {500.0, 250.0})
  {
    CapsuleRegion sub = region;
    sub.radiusM = radius;
    NodeCounts subNodes;
    countCanonicalNodes(sched, q, sub, subNodes);
    std::printf("CANONICAL radius%.0f nodes_in_orig=%d nodes_in_inserted=%d\n", radius, subNodes.originalInside,
                subNodes.insertedInside);
  }
  printFaceStats("CANONICAL", canonicalFaceStats(sched.mesh(), q, region));
  printMap("AUDIT_IN", audit.inside);
  printMap("AUDIT_OUT", audit.outside);
  printMap("REJECT_IN", audit.rejectedInside);
  printMap("REJECT_OUT", audit.rejectedOutside);
  printValueStats("VALUES_IN", values.inside);
  printValueStats("VALUES_OUT", values.outside);
  printMap("DIAG_IN", diag.inside);
  printMap("DIAG_OUT", diag.outside);
}

void runTension(const SparseChart &chart, const Quantizer &q, const CapsuleRegion &region)
{
  CdtInput baseInput = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(baseInput.nodes, baseInput.constraints);
  const TinField baseTin = buildTinField(std::move(ct), baseInput.depth);
  const TensionSurfaceResult tension =
      buildTensionSurface(baseTin, cdtInputFromChart(chart), chart, TensionSurfaceParams{});
  int origIn = 0;
  int freeIn = 0;
  int origOut = 0;
  int freeOut = 0;
  for (std::size_t i = 0; i < tension.input.nodes.size(); ++i)
  {
    const Point &p = tension.input.nodes[i];
    const bool inside = region.contains(q.toWorldX(p.x), q.toWorldY(p.y));
    ++(static_cast<int>(i) < tension.stats.originalNodes ? (inside ? origIn : origOut) : (inside ? freeIn : freeOut));
  }
  FaceStats faces;
  for (std::size_t face = 0; face < tension.tin.ct.mesh.triangles.size(); ++face)
  {
    const P1Triangle tri = faceTriangle(tension.tin, static_cast<int>(face));
    const Point c = centroid(tri);
    addFace(faces, region.contains(q.toWorldX(c.x), q.toWorldY(c.y)),
            strip_detail::triMeanEdgeM(tri.a, tri.b, tri.c, q));
  }
  std::printf("TENSION nodes_in_orig=%d nodes_in_free=%d nodes_out_orig=%d nodes_out_free=%d free_total=%d\n", origIn,
              freeIn, origOut, freeOut, tension.stats.freeNodes);
  printFaceStats("TENSION", faces);
  for (const double radius : {500.0, 250.0})
  {
    CapsuleRegion sub = region;
    sub.radiusM = radius;
    int subOrig = 0;
    int subFree = 0;
    for (std::size_t i = 0; i < tension.input.nodes.size(); ++i)
    {
      const Point &p = tension.input.nodes[i];
      if (sub.contains(q.toWorldX(p.x), q.toWorldY(p.y)))
      {
        ++(static_cast<int>(i) < tension.stats.originalNodes ? subOrig : subFree);
      }
    }
    std::printf("TENSION radius%.0f nodes_in_orig=%d nodes_in_free=%d\n", radius, subOrig, subFree);
  }
}

} // namespace

int main(int argc, char **argv)
{
  const std::string path = argc > 1 ? argv[1] : "data/enc/crossband/GR3CFQQK.chart";
  const SparseChart chart = readChart(path);
  const Quantizer q(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const CapsuleRegion region;
  const SoundingCheck a = checkSounding(chart, q, region.ax, region.ay, 26.0);
  const SoundingCheck b = checkSounding(chart, q, region.bx, region.by, 34.0);
  std::printf("REGION source_visible_deep_sounding_capsule a=(%.1f,%.1f,z%.1f,d%.1fm) b=(%.1f,%.1f,z%.1f,d%.1fm) "
              "radius=%.0fm\n",
              a.x, a.y, a.depth, a.distanceM, b.x, b.y, b.depth, b.distanceM, region.radiusM);
  const bool profileSpanning = argc > 2 && std::string(argv[2]) == "profile";
  for (const int budget : {1024, 4096, 8192})
  {
    runCanonical(chart, q, region, budget, profileSpanning);
  }
  runTension(chart, q, region);
  return 0;
}
