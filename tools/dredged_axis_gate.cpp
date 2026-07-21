// DREDGED_AXIS_GATE (#140): can the dredged channel's 2D centerline be recognized from the CHART
// alone, and does it cross exactly the product-TIN faces the analytic centerline crosses? #139
// found the production classifier puts 0/63 channel faces on the cut and all 13 of its "Channel"
// labels 58-375 m away (bridge_audit). Before #139 resumes, this tool answers the recognition
// question in isolation: Block W prints WHY the corridor operator misses the cut (its raw numbers
// per face, three populations); Block S runs the chart-only recovered axis (oracle-fenced — see
// each block's comment); Block G is the acceptance промер itself, the author's own criterion: the
// analytic centerline's face set (A) must equal the recovered axis's face set (B).
// NUMBERS ONLY: the agent forms the verdict (canon #100). Deterministic; no plot.
#include <sys/resource.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "geomorph/corridor.h"
#include "geomorph/feature_label.h"
#include "geomorph/feature_support.h"
#include "geomorph/skeleton.h"
#include "point.h"
#include "seabed_verif.h"
#include "tin_field.h"
#include "validate/face_set.h"
#include "validate/lab_scene.h"
#include "validate/scoreboard.h"

using namespace leadline;

namespace
{

struct Args
{
  double minLenM = 150.0;
  double tolM = 15.0;
};

Args parseArgs(int argc, char **argv)
{
  Args a;
  for (int i = 2; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--minlen" && i + 1 < argc)
    {
      a.minLenM = std::atof(argv[++i]);
    }
    else if (arg == "--tol" && i + 1 < argc)
    {
      a.tolM = std::atof(argv[++i]);
    }
  }
  return a;
}

// ---------------------------------------------------------------------------------------------
// Block W — corridor-operator internals. Oracle-legal: this block DIAGNOSES the classifier using
// the analytic categorizer, it does not recognize anything.
// ---------------------------------------------------------------------------------------------

// Mirrors feature_label.cpp's private isClassifiableFace gate (hull-touching OR TIN-frame-
// touching face). classifyFace applies this gate internally and short-circuits to Unknown WITHOUT
// ever calling classifyCorridor/planCurvatureAt; calling classifyCorridorProbe DIRECTLY (this
// block's whole point) bypasses that gate and was measured to run away (unbounded k-ring fit at a
// hull/frame vertex, never terminating) on face 365 of the v2 mesh — a frame-touching face at the
// mesh's extreme corner. classifyFace/feature_label.* are out of DoD-5 scope (production,
// untouched), so the guard is duplicated here, LOCAL to this diagnostic tool only, to skip the
// same faces production itself never evaluates the corridor operator on.
bool faceTouchesHullLocal(const Dcel &dcel, int face)
{
  const int base = 3 * face;
  for (int i = 0; i < 3; ++i)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(base + i)].twin < 0)
    {
      return true;
    }
  }
  return false;
}

bool faceTouchesTinFrameLocal(const TinField &tin, int face)
{
  double minX = 0.0, maxX = 0.0, minY = 0.0, maxY = 0.0;
  bool first = true;
  for (const Point &v : tin.ct.mesh.vertices)
  {
    const double x = static_cast<double>(v.x);
    const double y = static_cast<double>(v.y);
    minX = first ? x : std::min(minX, x);
    maxX = first ? x : std::max(maxX, x);
    minY = first ? y : std::min(minY, y);
    maxY = first ? y : std::max(maxY, y);
    first = false;
  }
  const double span = std::max(maxX - minX, maxY - minY);
  const double eps = std::max(1e-9, span * 1e-9);
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  for (const int vi : {t.a, t.b, t.c})
  {
    const Point &p = tin.ct.mesh.vertices[static_cast<std::size_t>(vi)];
    const double x = static_cast<double>(p.x);
    const double y = static_cast<double>(p.y);
    if (std::fabs(x - minX) <= eps || std::fabs(x - maxX) <= eps || std::fabs(y - minY) <= eps ||
        std::fabs(y - maxY) <= eps)
    {
      return true;
    }
  }
  return false;
}

bool isClassifiableLocal(const Stage4Mesh &mesh, int face)
{
  return !faceTouchesHullLocal(mesh.dcel, face) && !faceTouchesTinFrameLocal(mesh.tin, face);
}

void printCorridorLine(const char *pop, int face, double cx, double cy, const CorridorProbe &probe, const char *label)
{
  std::printf("W %s %6d %8.1f %8.1f kc=%9.5f step=%7.3f drops=", pop, face, cx, cy, probe.kc, probe.step);
  for (int d = 0; d < kCorridorDirs; ++d)
  {
    std::printf("%s%.4f", d == 0 ? "" : ",", probe.drop[static_cast<std::size_t>(d)]);
  }
  std::printf(" label=%s\n", label);
}

void printSkippedLine(const char *pop, int face, double cx, double cy)
{
  std::printf("W %s %6d %8.1f %8.1f SKIPPED (hull/frame face, production never evaluates the corridor operator here)\n",
              pop, face, cx, cy);
}

// One population's walk: faces selected by `select`, printed via classifyCorridorProbe +
// classifyFace at the face centroid. Hull/frame-touching faces are SKIPPED (see
// isClassifiableLocal) rather than probed — classifyFace itself never evaluates the corridor
// operator there, and classifyCorridorProbe run directly on one does not terminate (measured:
// classifyAll's "Channel" label on 9 of the census's 13 faces comes from the networkFaceMarks
// persistence path, feature_support.cpp, NOT the per-face corridor operator — those faces bypass
// classifyFace/isClassifiableFace entirely in production, and several are frame-touching).
// Returns the population's MEMBERSHIP size (every selected face, printed or skipped) — the
// self-check compares MEMBERSHIP against bridge_audit's census, not how many got probed safely.
int printPopulation(const Stage4Mesh &mesh, const CorridorView &cview, const FeatureLabelView &fview, const char *tag,
                    const std::vector<bool> &select)
{
  int members = 0;
  int printed = 0;
  int skipped = 0;
  for (std::size_t f = 0; f < select.size(); ++f)
  {
    if (!select[f])
    {
      continue;
    }
    ++members;
    const int face = static_cast<int>(f);
    const Point c = faceCentroid(mesh.tin, face);
    const double cx = mesh.quant.toWorldX(c.x);
    const double cy = mesh.quant.toWorldY(c.y);
    if (!isClassifiableLocal(mesh, face))
    {
      printSkippedLine(tag, face, cx, cy);
      ++skipped;
      continue;
    }
    const CorridorProbe probe = classifyCorridorProbe(cview, face, c);
    const BathyFeature label = classifyFace(fview, face, c);
    printCorridorLine(tag, face, cx, cy, probe, featureName(label));
    ++printed;
  }
  std::printf("W %s members=%d printed=%d skipped=%d\n", tag, members, printed, skipped);
  return members;
}

void runBlockW(const Stage4Mesh &mesh, const VerifSeabedParams &p)
{
  std::printf("=== Block W: corridor-operator internals (W pop face cx cy kc step drops label) ===\n");
  const CorridorView cview{mesh.tin, mesh.dcel, mesh.af};
  const FeatureLabelView fview{mesh.tin, mesh.dcel, mesh.af};
  const std::size_t nFaces = mesh.tin.ct.mesh.triangles.size();
  const std::vector<BathyFeature> labels = classifyAll(mesh);

  std::vector<bool> analyticFamily(nFaces, false);
  std::vector<bool> classifierChannel(nFaces, false);
  std::vector<bool> analyticEscarp(nFaces, false);
  for (std::size_t f = 0; f < nFaces; ++f)
  {
    const Point c = faceCentroid(mesh.tin, static_cast<int>(f));
    const GeoCat cat = categorizeV2Node(p, mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y));
    analyticFamily[f] = cat == GeoCat::Channel || cat == GeoCat::ThalwegAxis || cat == GeoCat::Flat;
    analyticEscarp[f] = cat == GeoCat::Escarpment;
    classifierChannel[f] = labels[f] == BathyFeature::Channel;
  }

  printPopulation(mesh, cview, fview, "analyticChannelFamily", analyticFamily);
  const int classifierCount = printPopulation(mesh, cview, fview, "classifierChannel", classifierChannel);
  printPopulation(mesh, cview, fview, "analyticEscarpment", analyticEscarp);

  std::printf("W selfCheck classifierChannelCount=%d (must equal bridge_audit v2's Channel census)\n", classifierCount);
}

// ---------------------------------------------------------------------------------------------
// Block S — the recovered axis, chart-only. ORACLE FENCE: everything below this point in the file
// up to runBlockS's return must never call verifSeabed*/verifChannel*/categorizeV2Node.
// ---------------------------------------------------------------------------------------------

// Kill criterion (b)'s raw/pruned segment counts, alongside the final polylines — ONE call into
// thalwegFromChart per (minLenM, tolM), so a caller never needs a second call (and a second chance
// to hit the same failure) just to also print the counts.
struct AxisBuild
{
  std::size_t rawSegments = 0;
  std::size_t prunedSegments = 0;
  std::vector<std::vector<Point>> polys;
};

[[nodiscard]] AxisBuild recoveredAxis(const SparseChart &chart, double minLenM, double tolM)
{
  const std::vector<AxisSegment> raw = thalwegFromChart(chart);
  const std::vector<AxisSegment> pruned = pruneSkeletonComponents(raw, minLenM * chart.scaleX);
  AxisBuild out;
  out.rawSegments = raw.size();
  out.prunedSegments = pruned.size();
  out.polys = skeletonPolylines(pruned, tolM * chart.scaleX);
  return out;
}

void runBlockS(const Stage4Mesh &mesh, const std::vector<std::vector<Point>> &polys)
{
  std::printf("=== Block S: recovered axis (chart-only; S i wx wy per vertex) ===\n");
  for (std::size_t i = 0; i < polys.size(); ++i)
  {
    const std::vector<Point> &poly = polys[i];
    double lenM = 0.0;
    for (std::size_t k = 0; k + 1 < poly.size(); ++k)
    {
      const double ax = mesh.quant.toWorldX(poly[k].x);
      const double ay = mesh.quant.toWorldY(poly[k].y);
      const double bx = mesh.quant.toWorldX(poly[k + 1].x);
      const double by = mesh.quant.toWorldY(poly[k + 1].y);
      lenM += std::hypot(bx - ax, by - ay);
    }
    const double x0 = poly.empty() ? 0.0 : mesh.quant.toWorldX(poly.front().x);
    const double y0 = poly.empty() ? 0.0 : mesh.quant.toWorldY(poly.front().y);
    const double x1 = poly.empty() ? 0.0 : mesh.quant.toWorldX(poly.back().x);
    const double y1 = poly.empty() ? 0.0 : mesh.quant.toWorldY(poly.back().y);
    std::printf("S poly=%zu verts=%zu lenM=%.1f end0=(%.1f,%.1f) end1=(%.1f,%.1f)\n", i, poly.size(), lenM, x0, y0, x1,
                y1);
    for (const Point &v : poly)
    {
      std::printf("S %zu %8.1f %8.1f\n", i, mesh.quant.toWorldX(v.x), mesh.quant.toWorldY(v.y));
    }
  }
  std::printf("S polylines=%zu\n", polys.size());
}

// ---------------------------------------------------------------------------------------------
// Block G — the face-set промер. Oracle-legal (this is the acceptance criterion, not recognition).
// ---------------------------------------------------------------------------------------------

// Set A samples: the analytic centerline at 1 m steps of y from p.coastY to yEnd.
[[nodiscard]] std::vector<std::array<double, 2>> sampleAnalyticAxis(const VerifSeabedParams &p, double yEnd)
{
  std::vector<std::array<double, 2>> pts;
  for (double y = p.coastY; y <= yEnd; y += 1.0)
  {
    pts.push_back({verifChannelAxisX(p, y), y});
  }
  return pts;
}

// yEnd = largest y <= 900 where the dredged cut still wins the depth max (the fixture's own "cut
// exists here" predicate) — the same yMax bound bed_densify_lab.cpp uses, refined to the y where
// the predicate itself turns false. Scanned at 0.1 m resolution (channel run is O(900 m), 9000
// evals — negligible cost, deterministic).
[[nodiscard]] double findYEnd(const VerifSeabedParams &p)
{
  constexpr double kYMax = 900.0;
  constexpr double kStep = 0.1;
  double yEnd = p.coastY;
  for (double y = p.coastY; y <= kYMax; y += kStep)
  {
    const double x = verifChannelAxisX(p, y);
    if (verifSeabedDepth(p, x, y) <= verifChannelCutDepth(p, x, y))
    {
      yEnd = y;
    }
  }
  return yEnd;
}

struct FaceCentroidW
{
  double cx = 0.0, cy = 0.0;
};

FaceCentroidW worldCentroid(const Stage4Mesh &mesh, int face)
{
  const Point c = faceCentroid(mesh.tin, face);
  return {mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y)};
}

void printMissListing(const Stage4Mesh &mesh, const char *which, const std::vector<int> &faces)
{
  std::vector<std::pair<double, int>> byY;
  byY.reserve(faces.size());
  for (int f : faces)
  {
    byY.emplace_back(worldCentroid(mesh, f).cy, f);
  }
  std::sort(byY.begin(), byY.end());
  for (const auto &[cy, f] : byY)
  {
    const FaceCentroidW w = worldCentroid(mesh, f);
    std::printf("G MISS %s %6d %8.1f %8.1f\n", which, f, w.cx, w.cy);
  }
}

// One run of the Block-G промер at a given (minLenM, tolM): rebuilds the recovered axis, forms A
// and B, prints the SWEEP line. Returns (|A\B|, |B\A|) for the caller's convenience.
struct SweepCell
{
  double minLenM = 0.0, tolM = 0.0;
  std::size_t sizeA = 0, sizeB = 0, aMinusB = 0, bMinusA = 0;
};

SweepCell runOneCell(const Stage4Mesh &mesh, const SparseChart &chart, const std::vector<int> &setA, double minLenM,
                     double tolM)
{
  const std::vector<int> setB =
      faceSetOfWorldSamples(mesh, samplePolylinesAt1m(mesh, recoveredAxis(chart, minLenM, tolM).polys));
  const std::set<int> a(setA.begin(), setA.end());
  const std::set<int> b(setB.begin(), setB.end());
  std::vector<int> aMinusB;
  std::vector<int> bMinusA;
  std::set_difference(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(aMinusB));
  std::set_difference(b.begin(), b.end(), a.begin(), a.end(), std::back_inserter(bMinusA));
  return {minLenM, tolM, a.size(), b.size(), aMinusB.size(), bMinusA.size()};
}

// Result the caller (main) needs to also print the KILLC histogram without recomputing A\B.
struct BlockGResult
{
  double yEnd = 0.0;
  std::vector<int> aMinusB;
};

BlockGResult runBlockG(const Stage4Mesh &mesh, const SparseChart &chart,
                       const std::vector<std::vector<Point>> &blockSPolys, const VerifSeabedParams &p, const Args &args)
{
  const double yEnd = findYEnd(p);
  const std::vector<int> setAVec = faceSetOfWorldSamples(mesh, sampleAnalyticAxis(p, yEnd));
  const std::vector<int> setBVec = faceSetOfWorldSamples(mesh, samplePolylinesAt1m(mesh, blockSPolys));
  const std::set<int> a(setAVec.begin(), setAVec.end());
  const std::set<int> b(setBVec.begin(), setBVec.end());
  std::vector<int> inter, aMinusB, bMinusA;
  std::set_intersection(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(inter));
  std::set_difference(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(aMinusB));
  std::set_difference(b.begin(), b.end(), a.begin(), a.end(), std::back_inserter(bMinusA));

  std::printf("=== Block G: face-set промер (yEnd=%.1f, minlen=%.0fm tol=%.0fm) ===\n", yEnd, args.minLenM, args.tolM);
  std::printf("G |A|=%zu |B|=%zu |A∩B|=%zu |A\\B|=%zu |B\\A|=%zu\n", a.size(), b.size(), inter.size(), aMinusB.size(),
              bMinusA.size());
  printMissListing(mesh, "A\\B", aMinusB);
  printMissListing(mesh, "B\\A", bMinusA);

  std::printf("=== Block G sweep: G SWEEP minlen tol |A| |B| |A\\B| |B\\A| ===\n");
  static const std::array<double, 5> kMinLens{50.0, 100.0, 150.0, 200.0, 300.0};
  static const std::array<double, 5> kTols{5.0, 10.0, 15.0, 20.0, 30.0};
  for (double ml : kMinLens)
  {
    for (double tl : kTols)
    {
      const SweepCell c = runOneCell(mesh, chart, setAVec, ml, tl);
      std::printf("G SWEEP minlen=%.0f tol=%.0f |A|=%zu |B|=%zu |A\\B|=%zu |B\\A|=%zu\n", c.minLenM, c.tolM, c.sizeA,
                  c.sizeB, c.aMinusB, c.bMinusA);
    }
  }
  return {yEnd, aMinusB};
}

// ---------------------------------------------------------------------------------------------
// Kill-criterion reports (task §5) — printed unconditionally so the session table has the numbers
// regardless of outcome.
// ---------------------------------------------------------------------------------------------

// (a) Any Block-S vertex farther than bedHalfWidth from the analytic centerline, inside y in
// [70, yEnd] — checked here (промер side, oracle legal).
struct KillAAcc
{
  double worstOff = 0.0, worstX = 0.0, worstY = 0.0;
  int violations = 0;
};

void accumulateKillA(double wx, double wy, const VerifSeabedParams &p, double yEnd, KillAAcc &acc)
{
  if (wy < 70.0 || wy > yEnd)
  {
    return;
  }
  const double off = std::fabs(wx - verifChannelAxisX(p, wy));
  if (off > p.bedHalfWidth && off > acc.worstOff)
  {
    acc.worstOff = off;
    acc.worstX = wx;
    acc.worstY = wy;
  }
  acc.violations += off > p.bedHalfWidth ? 1 : 0;
}

void printKillA(const Stage4Mesh &mesh, const std::vector<std::vector<Point>> &polys, const VerifSeabedParams &p,
                double yEnd)
{
  KillAAcc acc;
  for (const std::vector<Point> &poly : polys)
  {
    for (const Point &v : poly)
    {
      accumulateKillA(mesh.quant.toWorldX(v.x), mesh.quant.toWorldY(v.y), p, yEnd, acc);
    }
  }
  std::printf("KILLA violations=%d worstOffM=%.2f at=(%.1f,%.1f) bedHalfWidth=%.1f\n", acc.violations, acc.worstOff,
              acc.worstX, acc.worstY, p.bedHalfWidth);
}

// (b) thalwegFromChart raw/pruned segment counts — printed inline in main() ONLY when the call
// terminates; when it does not (measured on v2, see main()'s guard), the KILLB line there reports
// that directly instead of calling this a second time and re-triggering the same failure.

// (c) A\B histogram by y (50 m bins) — is the miss concentrated offshore?
void printKillC(const Stage4Mesh &mesh, const std::vector<int> &aMinusB)
{
  std::printf("=== KILLC A\\B histogram (50 m y bins): C y0 y1 n ===\n");
  std::vector<std::pair<double, int>> byY;
  for (int f : aMinusB)
  {
    byY.push_back({worldCentroid(mesh, f).cy, f});
  }
  if (byY.empty())
  {
    std::printf("KILLC empty (A\\B has no faces)\n");
    return;
  }
  std::sort(byY.begin(), byY.end());
  const double yMax = byY.back().first;
  const int bins = static_cast<int>(yMax / 50.0) + 1;
  std::vector<int> counts(static_cast<std::size_t>(bins), 0);
  for (const auto &[cy, f] : byY)
  {
    ++counts[static_cast<std::size_t>(cy / 50.0)];
  }
  for (std::size_t b = 0; b < counts.size(); ++b)
  {
    if (counts[b] > 0)
    {
      std::printf("C %6.0f %6.0f %5d\n", static_cast<double>(b) * 50.0, static_cast<double>(b + 1) * 50.0, counts[b]);
    }
  }
}

// KILL CRITERION (b) GUARD: thalwegFromChart(v2 chart) was measured (2026-07-18) to never return —
// unbounded allocation, std::bad_alloc under BOTH a 1 GiB and a 3 GiB RLIMIT_AS ceiling within
// ~15-20s in each case (same wall time regardless of ceiling -> exponential growth, not a slow
// crawl that just needs more memory). skeleton.cpp is out of DoD-5 scope (production, untouched),
// so this tool bounds its OWN address space before calling it and catches the failure instead of
// risking the shared box's RAM (swap was already 97% used when this was measured). The bound is
// set ONCE, deterministically, from this tool's own code — not the caller's shell ulimit — so a
// crash here reproduces byte-identically run to run (DoD 1). nullopt = did not terminate; the
// caller prints the KILLB line either way (canon #100: this function computes, it does not print).
constexpr rlim_t kAxisMemLimitBytes = 2ULL * 1024 * 1024 * 1024;

std::optional<AxisBuild> buildAxisGuarded(const SparseChart &chart, double minLenM, double tolM)
{
  const rlimit rl{kAxisMemLimitBytes, kAxisMemLimitBytes};
  setrlimit(RLIMIT_AS, &rl);
  try
  {
    return recoveredAxis(chart, minLenM, tolM);
  }
  catch (const std::bad_alloc &)
  {
    return std::nullopt;
  }
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2 || std::string(argv[1]) != "v2")
  {
    std::fprintf(stderr, "usage: %s v2 [--minlen M] [--tol M]\n", argv[0]);
    return 2;
  }
  const Args args = parseArgs(argc, argv);
  LabScene sc = buildLabScene("v2");
  const VerifSeabedParams p;

  std::printf("=== dredged_axis_gate: scene=v2 faces=%zu nodes=%zu minlen=%.0fm tol=%.0fm ===\n",
              sc.mesh.tin.ct.mesh.triangles.size(), sc.mesh.tin.ct.mesh.vertices.size(), args.minLenM, args.tolM);

  runBlockW(sc.mesh, p);

  const std::optional<AxisBuild> axis = buildAxisGuarded(sc.mesh.chart, args.minLenM, args.tolM);
  if (!axis)
  {
    std::printf("=== KILLB: thalwegFromChart(v2 chart) does not terminate ===\n");
    std::printf(
        "KILLB nonterminating=1 memLimitGiB=%.1f rawSegments=unavailable prunedSegments=unavailable "
        "(exhausted %.1f GiB before returning; Block S/G/killA/killC cannot run — see task kill criterion (b))\n",
        kAxisMemLimitBytes / 1024.0 / 1024.0 / 1024.0, kAxisMemLimitBytes / 1024.0 / 1024.0 / 1024.0);
    return 0;
  }

  std::printf("KILLB nonterminating=0 rawSegments=%zu prunedSegments=%zu (minlen=%.0fm)\n", axis->rawSegments,
              axis->prunedSegments, args.minLenM);
  runBlockS(sc.mesh, axis->polys);
  const BlockGResult g = runBlockG(sc.mesh, sc.mesh.chart, axis->polys, p, args);
  printKillA(sc.mesh, axis->polys, p, g.yEnd);
  printKillC(sc.mesh, g.aMinusB);

  return 0;
}
