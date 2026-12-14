#include "densify.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

#include "geomorph/confidence.h"
#include "interpolate/insert_generators.h"
#include "land_mask.h"
#include "predicates.h"

namespace leadline
{

namespace
{

// Unique chart source levels, sorted in ascending order.
std::vector<double> sourceLevels(const SparseChart &chart)
{
  std::vector<double> src;
  src.reserve(chart.contours.size());
  for (const Contour &c : chart.contours)
  {
    src.push_back(c.level);
  }
  std::sort(src.begin(), src.end());
  src.erase(std::unique(src.begin(), src.end()), src.end());
  return src;
}

// Ordinal number of level in global grid with step interval from base. One grid per chart
// -> stride divisibility gives consistent thinning across faces (determinism).
int latticeIndex(double level, double base, double interval)
{
  return static_cast<int>(std::lround((level - base) / interval));
}

struct BaseTin
{
  CdtInput input;
  TinField tin;
};

// The wall-resolved chart CDT used both as the naive product surface and as the base of insertion
// methods. Keeping construction in one place prevents the same chart from being triangulated by
// near-identical copies with divergent wall-depth handling.
BaseTin buildBaseTin(const SparseChart &chart)
{
  BaseTin out;
  out.input = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(out.input.nodes, out.input.constraints);
  out.tin = buildTinField(std::move(ct), out.input.depth);
  return out;
}

} // namespace

std::vector<double> densifiedLevels(const SparseChart &chart, const DensifyParams &p)
{
  const std::vector<double> src = sourceLevels(chart);
  std::vector<double> out;
  for (std::size_t i = 0; i + 1 < src.size(); ++i)
  {
    for (int k = 1; src[i] + k * p.interval < src[i + 1] - 1e-9; ++k)
    {
      const double level = src[i] + k * p.interval;
      if (level <= p.maxDepth)
      {
        out.push_back(level);
      }
    }
  }
  return out;
}

int faceStride(const TinField &tin, int face, double scale, const DensifyParams &p)
{
  const double edgeM = faceMeanEdge(tin, face) / scale; // grid units -> world meters
  if (edgeM <= p.denseEdgeM)
  {
    return 1;
  }
  if (edgeM >= p.sparseEdgeM)
  {
    return p.maxStride;
  }
  const double frac = (edgeM - p.denseEdgeM) / (p.sparseEdgeM - p.denseEdgeM);
  const int stride = 1 + static_cast<int>(std::lround(frac * (p.maxStride - 1)));
  return std::clamp(stride, 1, p.maxStride);
}

namespace
{

// Thinning granularity is the WHOLE level: take the finest local stride anywhere along the level
// and keep/drop every segment together. Dropping individual segments would leave degree-1 ends in
// open water (isobath continuity invariant, #151); dropping a whole component/level cannot.
int levelStride(const TinField &tin, double scale, const DensifyParams &p, const IsoLevel &level)
{
  int stride = p.maxStride;
  for (const IsoSeg &s : level.segs)
  {
    if (s.face >= 0 && s.face < static_cast<int>(tin.ct.mesh.triangles.size()))
    {
      stride = std::min(stride, faceStride(tin, s.face, scale, p));
    }
  }
  return std::max(1, stride);
}

} // namespace

std::vector<IsoLevel> densifyAdaptive(const TinField &tin, double scale, const DensifyParams &p,
                                      const std::vector<double> &levels, const std::vector<bool> &skipFace)
{
  std::vector<IsoLevel> out;
  out.reserve(levels.size());
  const double base = levels.empty() ? 0.0 : levels.front();
  for (const double level : levels)
  {
    const int idx = latticeIndex(level, base, p.interval);
    const bool underwater = level > 0.0;
    const IsoLevel full = underwater ? contourLevel(tin, level, skipFace) : contourLevel(tin, level);
    if (full.segs.empty())
    {
      out.push_back(IsoLevel{level, {}});
      continue;
    }
    const int stride = levelStride(tin, scale, p, full);
    out.push_back(idx % stride == 0 ? full : IsoLevel{level, {}});
  }
  return out;
}

std::vector<IsoLevel> contourLevelsMasked(const TinField &tin, const std::vector<double> &levels,
                                          const std::vector<bool> &landMask)
{
  std::vector<IsoLevel> out;
  out.reserve(levels.size());
  for (const double level : levels)
  {
    out.push_back(level > 0.0 ? contourLevel(tin, level, landMask) : contourLevel(tin, level));
  }
  return out;
}

std::vector<IsoLevel> sliceChartSurface(const TinField &tin, const SparseChart &chart, const DensifyParams &p,
                                        bool adaptive, std::vector<bool> *maskOut)
{
  const std::vector<double> levels = densifiedLevels(chart, p);
  const std::vector<bool> landMask = landFaceMask(tin, chart);
  if (maskOut != nullptr)
  {
    *maskOut = landMask;
  }
  if (!adaptive)
  {
    return contourLevelsMasked(tin, levels, landMask);
  }
  return densifyAdaptive(tin, chart.scaleX, p, levels, landMask);
}

void writeIso(std::ostream &out, const std::vector<IsoLevel> &isos, const SparseChart &chart,
              const OutputProvenance *provenance)
{
  out << std::setprecision(17);
  out << "ISO " << chart.scaleX << ' ' << chart.originX << ' ' << chart.originY << '\n';
  if (provenance != nullptr)
  {
    out << "META method=" << provenance->method << " params_hash=" << provenance->paramsHash
        << " git_describe=" << provenance->gitDescribe << '\n';
  }
  for (const IsoLevel &lv : isos)
  {
    out << "L " << lv.level << ' ' << lv.segs.size() << '\n';
    for (const IsoSeg &s : lv.segs)
    {
      out << s.ax << ' ' << s.ay << ' ' << s.bx << ' ' << s.by << '\n';
    }
  }
}

void writeIsoV2(std::ostream &out, const std::vector<IsoLevel> &isos, const SparseChart &chart,
                const OutputProvenance *provenance)
{
  out << std::setprecision(17);
  out << "ISO2 " << chart.scaleX << ' ' << chart.originX << ' ' << chart.originY << '\n';
  if (provenance != nullptr)
  {
    out << "META method=" << provenance->method << " params_hash=" << provenance->paramsHash
        << " git_describe=" << provenance->gitDescribe << '\n';
  }
  for (const IsoLevel &lv : isos)
  {
    out << "L " << lv.level << ' ' << lv.segs.size() << '\n';
    for (const IsoSeg &s : lv.segs)
    {
      if (!s.hasConfidence)
      {
        throw std::logic_error("ISO2 writer received a segment without confidence");
      }
      out << s.ax << ' ' << s.ay << ' ' << s.bx << ' ' << s.by << ' ' << s.meanConfidence << ' ' << s.minConfidence
          << '\n';
    }
  }
}

void attachIsoConfidence(SurfaceBuild &surface, const SparseChart &chart)
{
  const ConfidenceField confidence(chart, surface.input, surface.originalNodeCount);
  for (IsoLevel &level : surface.isobaths)
  {
    for (IsoSeg &seg : level.segs)
    {
      const IsoConfidence c = confidence.segment(surface.tin, level, seg);
      seg.meanConfidence = c.mean;
      seg.minConfidence = c.min;
      seg.hasConfidence = true;
    }
  }
}

StripSurface buildStripSurface(const SparseChart &chart, const StripRefineParams &refineParams,
                               const StripRelaxParams &relaxParams)
{
  const BaseTin base = buildBaseTin(chart);
  const StripRefineResult rr = stripRefine(base.tin, base.input, chart, refineParams);
  StripRelaxParams relax = relaxParams;
  relax.originalNodeCount = rr.originalNodeCount;
  const StripRelaxResult rl = stripRelax(rr.tin, rr.input, chart, relax);
  StripSurface out;
  out.tin = rl.tin;
  out.input = rl.input;
  out.originalNodeCount = rr.originalNodeCount;
  out.refine = rr.stats;
  out.relax = rl.stats;
  return out;
}

std::vector<IsoLevel> densifyChartStrip(const SparseChart &chart, const DensifyParams &p, bool adaptive,
                                        StripSurface &surfaceOut, std::vector<bool> *maskOut)
{
  // Opt-in strip uses the best measured strip configuration, not the historical ears-only baseline:
  // shallow-polarity ears avoid the US estuary over-depth regressions and the DEPARE clamp keeps
  // inserted heights inside the chart's own depth-area bracket.
  StripRefineParams refineParams;
  refineParams.flatEarsShallowOnly = true;
  refineParams.depareClamp = true;
  StripRelaxParams relaxParams;
  relaxParams.depareClamp = true;
  surfaceOut = buildStripSurface(chart, refineParams, relaxParams);
  return sliceChartSurface(surfaceOut.tin, chart, p, adaptive, maskOut);
}

namespace
{

std::map<std::pair<std::int64_t, std::int64_t>, std::size_t> insertedNodeIndex(const CanonicalSurface &surface)
{
  std::map<std::pair<std::int64_t, std::int64_t>, std::size_t> out;
  for (std::size_t i = static_cast<std::size_t>(surface.originalNodeCount); i < surface.input.nodes.size(); ++i)
  {
    out[{surface.input.nodes[i].x, surface.input.nodes[i].y}] = i;
  }
  return out;
}

std::uint8_t insertionEvidenceBits(const AuditRow &row)
{
  if (row.kind == InsertKind::FlatEar)
  {
    return height_evidence::kHormannStrip;
  }
  if (row.kind == InsertKind::ClosedPocket)
  {
    return height_evidence::kClosedContourDerivative;
  }
  std::uint8_t out = row.stripProfileHeight
                         ? height_evidence::kDeanStripProfile
                         : static_cast<std::uint8_t>(height_evidence::kCoarseP1 | height_evidence::kP1ResolutionOnly);
  if (row.stripWarpedHeight)
  {
    out |= height_evidence::kProfileWarpedStrip;
  }
  return out;
}

void assignCanonicalHeightEvidence(const InsertScheduler &sched, CanonicalSurface &surface)
{
  surface.heightEvidence.assign(surface.input.nodes.size(), 0);
  const std::map<std::pair<std::int64_t, std::int64_t>, std::size_t> nodeIndex = insertedNodeIndex(surface);
  for (const AuditRow &row : sched.audit())
  {
    if (row.event != AuditEvent::Inserted)
    {
      continue;
    }
    const auto it = nodeIndex.find({static_cast<std::int64_t>(row.x), static_cast<std::int64_t>(row.y)});
    if (it != nodeIndex.end())
    {
      surface.heightEvidence[it->second] |= insertionEvidenceBits(row);
    }
  }
}

// #195 zone-B diagnostic, off unless LL_SCHED_DIAG=PREFIX: per-face evidence diagnosis of the initial and the
// final mesh (why a face proposes nothing) and the scheduler journal, in world metres. One file set per call.
void dumpFaceDiag(const ChartEvidence &evidence, const LiveCdt &mesh, const Quantizer &q, const std::string &path)
{
  std::ofstream os(path);
  os << "face\twx\twy\tdepth\tmeanEdge\tflat\tcoarse\twidth\tratio\tear\tzmin\tzmax\n";
  for (int f = 0; f < mesh.faceCount(); ++f)
  {
    const FaceEvidenceDiagnostic d = evidence.diagnoseFace(mesh, f);
    const P1Triangle t = mesh.faceP1(f);
    os << f << '\t' << q.toWorldX(d.centroid.x) << '\t' << q.toWorldY(d.centroid.y) << '\t' << d.depth << '\t'
       << d.meanEdgeM << '\t' << (d.flat ? 1 : 0) << '\t' << coarseDiagnosticName(d.coarse) << '\t' << d.coarseWidthM
       << '\t' << d.coarseRatio << '\t' << earDiagnosticName(d.ear) << '\t' << std::min({t.za, t.zb, t.zc}) << '\t'
       << std::max({t.za, t.zb, t.zc}) << '\n';
  }
}

void dumpAudit(const std::vector<AuditRow> &audit, const Quantizer &q, const std::string &path)
{
  std::ofstream os(path);
  os << "step\tserial\tkind\tevent\treason\twx\twy\tz\tlo\thi\tbenefit\tpriority\tmeanEdge\ttarget\n";
  for (const AuditRow &r : audit)
  {
    os << r.step << '\t' << r.serial << '\t' << insertKindName(r.kind) << '\t' << auditEventName(r.event) << '\t'
       << rejectReasonName(r.reason) << '\t' << q.toWorldX(static_cast<std::int64_t>(r.x)) << '\t'
       << q.toWorldY(static_cast<std::int64_t>(r.y)) << '\t' << r.z << '\t' << r.bracketLo << '\t' << r.bracketHi
       << '\t' << r.benefitM << '\t' << r.priority << '\t' << r.meanEdgeM << '\t' << r.targetM << '\n';
  }
}

} // namespace

CanonicalSurface buildCanonicalSurface(const SparseChart &chart, const SchedulerParams &params)
{
  const CdtInput in = cdtInputFromChart(chart);
  const ChartEvidence evidence(chart, in, params);
  std::vector<EvidenceSource> sources = evidence.sources();
  if (params.earsOnly || params.coarseOnly)
  {
    const InsertKind wanted = params.earsOnly ? InsertKind::FlatEar : InsertKind::CoarseFace;
    sources.erase(
        std::remove_if(sources.begin(), sources.end(), [wanted](const EvidenceSource &s) { return s.kind != wanted; }),
        sources.end());
  }
  InsertScheduler sched(in, sources, chart, params);
  static int diagCall = 0;
  const char *diagPrefix = std::getenv("LL_SCHED_DIAG");
  const std::string diagBase = diagPrefix != nullptr ? std::string(diagPrefix) + "." + std::to_string(diagCall++) : "";
  const Quantizer diagQ(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  if (!diagBase.empty())
  {
    dumpFaceDiag(evidence, sched.mesh(), diagQ, diagBase + ".faces0.tsv");
  }
  sched.run();
  if (!diagBase.empty())
  {
    dumpFaceDiag(evidence, sched.mesh(), diagQ, diagBase + ".faces1.tsv");
    dumpAudit(sched.audit(), diagQ, diagBase + ".audit.tsv");
  }
  CanonicalSurface out;
  out.tin = sched.tin();
  out.input = sched.input();
  out.originalNodeCount = sched.originalNodeCount();
  out.stats = sched.stats();
  out.audit = sched.audit();
  assignCanonicalHeightEvidence(sched, out);
  return out;
}

std::vector<IsoLevel> densifyChartCanonical(const SparseChart &chart, const DensifyParams &p, bool adaptive,
                                            CanonicalSurface &surfaceOut, std::vector<bool> *maskOut)
{
  surfaceOut = buildCanonicalSurface(chart);
  return sliceChartSurface(surfaceOut.tin, chart, p, adaptive, maskOut);
}

namespace
{

void sliceBuiltSurface(SurfaceBuild &out, const SparseChart &chart, const SurfaceParams &params)
{
  out.isobaths = sliceChartSurface(out.tin, chart, params.densify, params.densify.adaptive, &out.landMask);
}

SurfaceBuild buildNaiveEntry(const SparseChart &chart, const SurfaceParams &params)
{
  BaseTin base = buildBaseTin(chart);
  SurfaceBuild out;
  out.originalNodeCount = static_cast<int>(base.input.nodes.size());
  out.input = std::move(base.input);
  out.tin = std::move(base.tin);
  sliceBuiltSurface(out, chart, params);
  return out;
}

SurfaceBuild buildStripEntry(const SparseChart &chart, const SurfaceParams &params)
{
  StripSurface strip;
  SurfaceBuild out;
  out.isobaths = densifyChartStrip(chart, params.densify, params.densify.adaptive, strip, &out.landMask);
  out.originalNodeCount = strip.originalNodeCount;
  out.detail = "refined " + std::to_string(strip.refine.inserted) + ", relaxed " + std::to_string(strip.relax.relaxed) +
               ", hormann-strip " + std::to_string(strip.refine.inserted);
  out.input = std::move(strip.input);
  out.tin = std::move(strip.tin);
  out.heightEvidence.assign(out.input.nodes.size(), 0);
  for (std::size_t i = static_cast<std::size_t>(out.originalNodeCount); i < out.heightEvidence.size(); ++i)
  {
    out.heightEvidence[i] |= height_evidence::kHormannStrip;
  }
  return out;
}

TensionOdtCache canonicalHeightCache(const CanonicalSurface &surface)
{
  TensionOdtCache cache;
  cache.input = surface.input;
  cache.ct = surface.tin.ct;
  cache.initTin = surface.tin;
  cache.originalNodes = surface.originalNodeCount;
  cache.freeNodes = static_cast<int>(surface.input.nodes.size()) - surface.originalNodeCount;
  cache.heightEvidence = surface.heightEvidence;
  for (int i = 0; i < surface.originalNodeCount; ++i)
  {
    const std::size_t idx = static_cast<std::size_t>(i);
    cache.wallNodes += surface.input.wallNode[idx] ? 1 : 0;
  }
  return cache;
}

struct CanonicalHeightEvidenceCounts
{
  int dean = 0;
  int coarseP1 = 0;
  int hormann = 0;
  int closedPocket = 0;
};

CanonicalHeightEvidenceCounts countCanonicalHeightEvidence(const SurfaceBuild &surface)
{
  CanonicalHeightEvidenceCounts out;
  for (std::size_t i = static_cast<std::size_t>(surface.originalNodeCount); i < surface.heightEvidence.size(); ++i)
  {
    const std::uint8_t bits = surface.heightEvidence[i];
    out.dean += (bits & height_evidence::kDeanStripProfile) != 0 ? 1 : 0;
    out.coarseP1 += (bits & height_evidence::kCoarseP1) != 0 ? 1 : 0;
    out.hormann += (bits & height_evidence::kHormannStrip) != 0 ? 1 : 0;
    out.closedPocket += (bits & height_evidence::kClosedContourDerivative) != 0 ? 1 : 0;
  }
  return out;
}

std::array<double, 3> densifyFaceNormal(const TinField &tin, const Triangle &t, double zs)
{
  const auto &vs = tin.ct.mesh.vertices;
  const Point &a = vs[static_cast<std::size_t>(t.a)];
  const Point &b = vs[static_cast<std::size_t>(t.b)];
  const Point &c = vs[static_cast<std::size_t>(t.c)];
  const double e1x = static_cast<double>(b.x - a.x), e1y = static_cast<double>(b.y - a.y);
  const double e1z = (tin.depth[static_cast<std::size_t>(t.b)] - tin.depth[static_cast<std::size_t>(t.a)]) * zs;
  const double e2x = static_cast<double>(c.x - a.x), e2y = static_cast<double>(c.y - a.y);
  const double e2z = (tin.depth[static_cast<std::size_t>(t.c)] - tin.depth[static_cast<std::size_t>(t.a)]) * zs;
  const double nx = e1y * e2z - e1z * e2y, ny = e1z * e2x - e1x * e2z, nz = e1x * e2y - e1y * e2x;
  const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
  return len > 1e-18 ? std::array<double, 3>{nx / len, ny / len, nz / len} : std::array<double, 3>{0.0, 0.0, 1.0};
}

std::vector<double> faceKinkAngles(const TinField &tin, double zs)
{
  const std::size_t nF = tin.ct.mesh.triangles.size();
  std::vector<std::array<double, 3>> norms(nF);
  for (std::size_t f = 0; f < nF; ++f)
    norms[f] = densifyFaceNormal(tin, tin.ct.mesh.triangles[f], zs);
  const Dcel dcel = buildDcel(tin.ct);
  std::vector<double> maxTheta(nF, 0.0);
  for (const HalfEdge &he : dcel.halfEdges)
  {
    if (he.twin < 0 || he.face < 0)
      continue;
    const int f2 = dcel.halfEdges[static_cast<std::size_t>(he.twin)].face;
    if (f2 < 0 || he.face >= f2)
      continue;
    const auto &n1 = norms[static_cast<std::size_t>(he.face)];
    const auto &n2 = norms[static_cast<std::size_t>(f2)];
    const double th = std::acos(std::clamp(n1[0] * n2[0] + n1[1] * n2[1] + n1[2] * n2[2], -1.0, 1.0));
    maxTheta[static_cast<std::size_t>(he.face)] = std::max(maxTheta[static_cast<std::size_t>(he.face)], th);
    maxTheta[static_cast<std::size_t>(f2)] = std::max(maxTheta[static_cast<std::size_t>(f2)], th);
  }
  return maxTheta;
}

// #195 W2.2: two-pass kink-adaptive h-split. Splits top dihedral-kink water faces after pass-1 solve.
void applyKinkAdaptiveSplit(const SparseChart &chart, const SchedulerParams &schedParams, const TinField &solvedTin,
                            int extraBudget, CanonicalSurface &canonical)
{
  if (extraBudget <= 0)
    return;
  const std::vector<bool> land = landFaceMask(solvedTin, chart);
  const std::vector<double> theta = faceKinkAngles(solvedTin, chart.scaleX);
  struct ScoredFace
  {
    double score;
    int face;
  };
  std::vector<ScoredFace> ranked;
  const auto &tris = solvedTin.ct.mesh.triangles;
  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    if (land[f] || theta[f] <= 1e-4)
      continue;
    const double edgeM = faceMeanEdge(solvedTin, static_cast<int>(f)) / chart.scaleX;
    if (edgeM < 10.0)
      continue;
    const double zMean = (solvedTin.depth[static_cast<std::size_t>(tris[f].a)] +
                          solvedTin.depth[static_cast<std::size_t>(tris[f].b)] +
                          solvedTin.depth[static_cast<std::size_t>(tris[f].c)]) /
                         3.0;
    if (schedParams.maxDepth > 0.0 && zMean > schedParams.maxDepth)
      continue;
    ranked.push_back({theta[f] * edgeM, static_cast<int>(f)});
  }
  std::sort(ranked.begin(), ranked.end(), [](const ScoredFace &a, const ScoredFace &b) {
    return a.score != b.score ? a.score > b.score : a.face < b.face;
  });
  std::set<std::pair<std::int64_t, std::int64_t>> taken;
  for (const Point &pt : canonical.input.nodes)
    taken.insert({pt.x, pt.y});
  int added = 0;
  for (const ScoredFace &sf : ranked)
  {
    if (added >= extraBudget)
      break;
    const Triangle &t = tris[static_cast<std::size_t>(sf.face)];
    const Point &a = solvedTin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
    const Point &b = solvedTin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
    const Point &c = solvedTin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
    const Point cen{(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3};
    if (taken.count({cen.x, cen.y}) != 0)
      continue;
    if (orient2d(a, b, cen) <= 0 || orient2d(b, c, cen) <= 0 || orient2d(c, a, cen) <= 0)
      continue;
    taken.insert({cen.x, cen.y});
    const double zC = (solvedTin.depth[static_cast<std::size_t>(t.a)] +
                       solvedTin.depth[static_cast<std::size_t>(t.b)] +
                       solvedTin.depth[static_cast<std::size_t>(t.c)]) /
                      3.0;
    canonical.input.nodes.push_back(cen);
    canonical.input.depth.push_back(zC);
    canonical.input.wallNode.push_back(false);
    canonical.heightEvidence.push_back(height_evidence::kCoarseP1);
    ++added;
  }
  if (added > 0)
  {
    canonical.stats.inserted += added;
    canonical.stats.insertedCoarse += added;
    canonical.tin = buildTinField(delaunayConstrained(canonical.input.nodes, canonical.input.constraints),
                                  canonical.input.depth);
    if (std::getenv("LL_DIAG") != nullptr)
      std::fprintf(stderr, "DIAG kinkSplit: added=%d of budget=%d ranked=%zu\n", added, extraBudget, ranked.size());
  }
}

SurfaceBuild buildCanonicalEntry(const SparseChart &chart, const SurfaceParams &params)
{
  const BaseTin base = buildBaseTin(chart);
  CanonicalSurface canonical;
  const TensionSurfaceResult heights =
      buildCanonicalSolvedSurface(chart, base.tin, params.scheduler, params.tension, canonical);
  SurfaceBuild out;
  out.originalNodeCount = canonical.originalNodeCount;
  const SchedulerStats &st = canonical.stats;
  const TensionSurfaceStats &ts = heights.stats;
  out.detail = "inserted " + std::to_string(st.inserted) + ": coarse-topo " + std::to_string(st.insertedCoarse) +
               ", hormann-topo " + std::to_string(st.insertedEars) + ", pocket-topo " +
               std::to_string(st.insertedPockets) + ", tension-heights nonP1 " + std::to_string(ts.nonP1FreeNodes) +
               "/" + std::to_string(ts.freeNodes) + ", coplanar-p1 " + std::to_string(ts.coplanarFreeNodes) +
               ", closedct " + std::to_string(ts.closedContourPockets) + "/" + std::to_string(ts.closedContourNodes) +
               ", clamps " + std::to_string(ts.bracketClamped) + "/" + std::to_string(ts.depareClamped) +
               ", wall-nodes " + std::to_string(ts.wallNodes) + ", hinge-rel " +
               std::to_string(ts.hingeReleasedVertices);
  out.input = heights.input;
  out.tin = heights.tin;
  out.tensionStats = ts;
  out.heightEvidence = heights.heightEvidence;
  const CanonicalHeightEvidenceCounts hc = countCanonicalHeightEvidence(out);
  out.detail += ", height-src dean " + std::to_string(hc.dean) + "/coarse-p1 " + std::to_string(hc.coarseP1) +
                "/hormann " + std::to_string(hc.hormann) + "/closed-pocket " + std::to_string(hc.closedPocket);
  sliceBuiltSurface(out, chart, params);
  return out;
}

SurfaceBuild buildCanonicalP1Entry(const SparseChart &chart, const SurfaceParams &params)
{
  const CanonicalSurface canonical = buildCanonicalSurface(chart, params.scheduler);
  SurfaceBuild out;
  out.originalNodeCount = canonical.originalNodeCount;
  const SchedulerStats &st = canonical.stats;
  out.detail = "topology-only inserted " + std::to_string(st.inserted) + ": coarse-topo " +
               std::to_string(st.insertedCoarse) + ", hormann-topo " + std::to_string(st.insertedEars) +
               ", pocket-topo " + std::to_string(st.insertedPockets);
  out.input = canonical.input;
  out.tin = canonical.tin;
  out.heightEvidence = canonical.heightEvidence;
  sliceBuiltSurface(out, chart, params);
  return out;
}

SurfaceBuild buildTensionEntry(const SparseChart &chart, const SurfaceParams &params)
{
  const BaseTin base = buildBaseTin(chart);
  TensionSurfaceResult tension = buildTensionSurface(base.tin, cdtInputFromChart(chart), chart, params.tension);
  SurfaceBuild out;
  out.originalNodeCount = tension.stats.originalNodes;
  const TensionSurfaceStats &ts = tension.stats;
  out.detail = "free " + std::to_string(ts.freeNodes) + ", pcg " + std::to_string(ts.pcgItersRun) +
               ", evidence nonP1 " + std::to_string(ts.nonP1FreeNodes) + "/" + std::to_string(ts.freeNodes) +
               ", coplanar-p1 " + std::to_string(ts.coplanarFreeNodes) + ", closedct " +
               std::to_string(ts.closedContourPockets) + "/" + std::to_string(ts.closedContourNodes) + ", clamps " +
               std::to_string(ts.bracketClamped) + "/" + std::to_string(ts.depareClamped) + ", wall-nodes " +
               std::to_string(ts.wallNodes) + ", hinge-rel " + std::to_string(ts.hingeReleasedVertices);
  out.input = std::move(tension.input);
  out.tin = std::move(tension.tin);
  out.tensionStats = ts;
  out.heightEvidence = std::move(tension.heightEvidence);
  sliceBuiltSurface(out, chart, params);
  return out;
}

const std::array<SurfaceMethodInfo, 4> kSurfaceMethods{{
    {surface::SurfaceMethod::Naive, "naive", "", buildNaiveEntry},
    {surface::SurfaceMethod::Canonical, "canonical", "canonical-", buildCanonicalEntry},
    {surface::SurfaceMethod::Strip, "strip", "strip-", buildStripEntry},
    {surface::SurfaceMethod::Tension, "tension", "tension-", buildTensionEntry},
}};

} // namespace

SurfaceBuild buildCanonicalTopologyControlSurface(const SparseChart &chart, const SurfaceParams &params)
{
  return buildCanonicalP1Entry(chart, params);
}

TensionSurfaceResult solveCanonicalProductHeights(const CanonicalSurface &surface, const TinField &baseTin,
                                                  const SparseChart &chart, const TensionSurfaceParams &params)
{
  TensionSurfaceResult out = solveTensionSurface(canonicalHeightCache(surface), baseTin, chart, params);
  const std::size_t n = std::min(out.heightEvidence.size(), surface.heightEvidence.size());
  for (std::size_t i = 0; i < n; ++i)
  {
    out.heightEvidence[i] |= surface.heightEvidence[i];
  }
  return out;
}

TensionSurfaceResult buildCanonicalSolvedSurface(const SparseChart &chart, const TinField &baseTin,
                                                 const SchedulerParams &schedParams,
                                                 const TensionSurfaceParams &tensionParams,
                                                 CanonicalSurface &canonicalOut)
{
  const double kf = tensionParams.kinkSplitFrac;
  if (kf > 0.0 && kf < 1.0 && schedParams.budget > 1)
  {
    SchedulerParams p1Sched = schedParams;
    const int pass1Budget = std::max(1, static_cast<int>(std::lround((1.0 - kf) * schedParams.budget)));
    p1Sched.budget = pass1Budget;
    canonicalOut = buildCanonicalSurface(chart, p1Sched);
    TensionSurfaceParams p1Ten = tensionParams;
    p1Ten.curvOdtAlpha = 0.0;
    p1Ten.ddtMinGain = 0.0;
    const TensionSurfaceResult pass1 = solveCanonicalProductHeights(canonicalOut, baseTin, chart, p1Ten);
    applyKinkAdaptiveSplit(chart, schedParams, pass1.tin, schedParams.budget - pass1Budget, canonicalOut);
    return solveCanonicalProductHeights(canonicalOut, baseTin, chart, tensionParams);
  }
  canonicalOut = buildCanonicalSurface(chart, schedParams);
  return solveCanonicalProductHeights(canonicalOut, baseTin, chart, tensionParams);
}

const std::array<SurfaceMethodInfo, 4> &surfaceMethodRegistry() { return kSurfaceMethods; }

const SurfaceMethodInfo &surfaceMethodInfo(surface::SurfaceMethod method)
{
  for (const SurfaceMethodInfo &info : kSurfaceMethods)
  {
    if (info.method == method)
    {
      return info;
    }
  }
  throw std::invalid_argument("unknown surface method");
}

const SurfaceMethodInfo *findSurfaceMethod(const std::string &name)
{
  for (const SurfaceMethodInfo &info : kSurfaceMethods)
  {
    if (name == info.name)
    {
      return &info;
    }
  }
  return nullptr;
}

SurfaceBuild buildSurface(const SparseChart &chart, surface::SurfaceMethod method, const SurfaceParams &params)
{
  SurfaceBuild out = surfaceMethodInfo(method).build(chart, params);
  attachIsoConfidence(out, chart);
  return out;
}

Stage4Mesh canonicalMesh(const SparseChart &chart, const CanonicalSurface &surface)
{
  Dcel dcel = buildDcel(surface.tin.ct);
  AnisoField af = buildAnisoField(surface.tin, dcel, AnisoParams{});
  return Stage4Mesh{surface.tin, std::move(dcel), std::move(af),
                    Quantizer(chart.scaleX, chart.scaleY, chart.originX, chart.originY), chart};
}

} // namespace leadline
