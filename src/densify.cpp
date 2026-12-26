#include "densify.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <limits>
#include <map>
#include <numeric>
#include <stdexcept>
#include <string>
#include <utility>

#include "chart_curve.h"
#include "chart_quantizer.h"
#include "depare_contour.h"
#include "geomorph/confidence.h"
#include "geomorph/expected_thalweg.h"
#include "interpolate/curved_tin.h"
#include "interpolate/insert_generators.h"
#include "interpolate/source_spacing.h"
#include "land_mask.h"
#include "tin_build.h"
#include "tin_face.h"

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

// Whole multiples of the interval below the deepest charted contour, down to the deepest sounding (#266). The first
// keeps half an interval from the contour, so the two do not run as one line.
void appendLevelsBelow(const SparseChart &chart, const std::vector<double> &src, const DensifyParams &p,
                       std::vector<double> &out)
{
  double deepest = 0.0;
  for (const Sounding &s : chart.soundings)
  {
    deepest = s.role == SoundingRole::Cartographic ? std::max(deepest, s.depth) : deepest;
  }
  if (src.empty() || p.interval <= 0.0)
  {
    return;
  }
  const double end = std::min(p.maxDepth + 1e-9, deepest - 1e-9);
  for (double k = std::ceil(src.back() / p.interval + 0.5 - 1e-9); k * p.interval < end; ++k)
  {
    out.push_back(k * p.interval);
  }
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

IsoLevel contourOne(const TinField &tin, double level, const std::vector<bool> &skipFace, const C1Surface *c1)
{
  const bool masked = !skipFace.empty();
  if (c1 != nullptr)
  {
    return masked ? contourLevelC1(tin, *c1, level, skipFace) : contourLevelC1(tin, *c1, level);
  }
  return masked ? contourLevel(tin, level, skipFace) : contourLevel(tin, level);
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
  appendLevelsBelow(chart, src, p, out);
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

namespace
{

// #288: the isobaths of the patches, on triangles made for them and thrown away. A segment belongs to the face of the
// surface that its triangle was cut from.
std::vector<IsoLevel> contourPatches(const TinField &tin, const std::vector<double> &levels,
                                     const std::vector<bool> &landMask)
{
  const DrawnTin drawn = drawTin(tin, {.undrawn = &landMask});
  std::vector<bool> drawnLand;
  if (!landMask.empty())
  {
    std::transform(drawn.fromFace.begin(), drawn.fromFace.end(), std::back_inserter(drawnLand),
                   [&landMask](int f) { return landMask[static_cast<std::size_t>(f)]; });
  }
  std::vector<IsoLevel> out;
  for (const double level : levels)
  {
    out.push_back(contourOne(drawn.tin, level, level > 0.0 ? drawnLand : std::vector<bool>{}, nullptr));
    for (IsoSeg &s : out.back().segs)
    {
      s.face = s.face < 0 ? s.face : drawn.fromFace[static_cast<std::size_t>(s.face)];
    }
  }
  return out;
}

std::vector<IsoLevel> contourLevelsMaskedImpl(const TinField &tin, const std::vector<double> &levels,
                                              const std::vector<bool> &landMask, const C1Surface *c1)
{
  if (!tin.slope.empty())
  {
    return contourPatches(tin, levels, landMask);
  }
  std::vector<IsoLevel> out;
  out.reserve(levels.size());
  for (const double level : levels)
  {
    out.push_back(level > 0.0 ? contourOne(tin, level, landMask, c1) : contourOne(tin, level, {}, c1));
  }
  return out;
}

struct AdaptiveSlice
{
  const TinField &tin;
  double scale;
  const DensifyParams &p;
  const std::vector<double> &levels;
  const std::vector<bool> &skipFace;
  const C1Surface *c1;
};

std::vector<IsoLevel> densifyAdaptiveImpl(const AdaptiveSlice &s)
{
  std::vector<IsoLevel> out = contourLevelsMaskedImpl(s.tin, s.levels, s.skipFace, s.c1);
  for (IsoLevel &level : out)
  {
    if (!level.segs.empty() &&
        latticeIndex(level.level, s.levels.front(), s.p.interval) % levelStride(s.tin, s.scale, s.p, level) != 0)
    {
      level.segs.clear();
    }
  }
  return out;
}

} // namespace

std::vector<IsoLevel> densifyAdaptive(const TinField &tin, double scale, const DensifyParams &p,
                                      const std::vector<double> &levels, const std::vector<bool> &skipFace)
{
  return densifyAdaptiveImpl(AdaptiveSlice{tin, scale, p, levels, skipFace, nullptr});
}

std::vector<IsoLevel> contourLevelsMasked(const TinField &tin, const std::vector<double> &levels,
                                          const std::vector<bool> &landMask)
{
  return contourLevelsMaskedImpl(tin, levels, landMask, nullptr);
}

namespace
{

class Links
{
public:
  explicit Links(std::size_t n) : parent_(n) { std::iota(parent_.begin(), parent_.end(), std::size_t{0}); }

  std::size_t rootOf(std::size_t v)
  {
    while (parent_[v] != v)
    {
      parent_[v] = parent_[parent_[v]];
      v = parent_[v];
    }
    return v;
  }

  void join(std::size_t a, std::size_t b) { parent_[rootOf(b)] = rootOf(a); }

private:
  std::vector<std::size_t> parent_;
};

// What the chart says at a vertex: the depth of its sounding, and whether the bed of a channel was laid through it.
struct Witness
{
  double sounding = std::numeric_limits<double>::lowest();
  bool bed = false;
};

std::vector<Witness> witnesses(const TinField &tin, const SparseChart &chart, const std::vector<char> &bedNode)
{
  std::map<std::pair<std::int64_t, std::int64_t>, double> at;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role == SoundingRole::Cartographic)
    {
      double &deepest = at.try_emplace({s.pos.x, s.pos.y}, s.depth).first->second;
      deepest = std::max(deepest, s.depth);
    }
  }
  std::vector<Witness> out(tin.depth.size());
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    const Point &p = tin.ct.mesh.vertices[i];
    const auto found = at.find({p.x, p.y});
    out[i].sounding = found == at.end() ? out[i].sounding : found->second;
    out[i].bed = i < bedNode.size() && bedNode[i] != 0;
  }
  return out;
}

// The water deeper than one level: its vertices in connected hollows, and what the chart knows of each.
class Hollows
{
public:
  Hollows(const TinField &tin, const std::vector<Witness> &known, double level)
      : below_(vertexBelowLevel(tin, level)), links_(below_.size()), soundings_(below_.size(), 0),
        bed_(below_.size(), 0)
  {
    for (const Triangle &t : tin.ct.mesh.triangles)
    {
      for (const auto &[a, b] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
      {
        if (deep(a) && deep(b))
        {
          links_.join(static_cast<std::size_t>(a), static_cast<std::size_t>(b));
        }
      }
    }
    for (std::size_t i = 0; i < below_.size(); ++i)
    {
      const std::size_t root = links_.rootOf(i);
      soundings_[root] += known[i].sounding > level ? 1 : 0;
      bed_[root] = bed_[root] != 0 || (known[i].bed && below_[i] == 0) ? 1 : 0;
    }
  }

  // One sounding is a depth without a shape. Two give the hollow an extent, or one and the walls of its channel.
  bool charted(const Triangle &t)
  {
    const int corner = deep(t.a) ? t.a : (deep(t.b) ? t.b : t.c);
    const std::size_t root = links_.rootOf(static_cast<std::size_t>(corner));
    return deep(corner) && soundings_[root] + bed_[root] >= 2 && soundings_[root] > 0;
  }

private:
  [[nodiscard]] bool deep(int v) const { return below_[static_cast<std::size_t>(v)] == 0; }

  std::vector<char> below_; // the side the isobath itself gave the vertex: `below` is shallower than the level
  Links links_;
  std::vector<int> soundings_;
  std::vector<int> bed_;
};

// The segments of one level joined end to end.
Links linesOf(const IsoLevel &iso)
{
  Links lines(iso.segs.size());
  std::map<std::pair<double, double>, std::size_t> ends;
  for (std::size_t i = 0; i < iso.segs.size(); ++i)
  {
    const IsoSeg &s = iso.segs[i];
    lines.join(ends.try_emplace({s.ax, s.ay}, i).first->second, i);
    lines.join(ends.try_emplace({s.bx, s.by}, i).first->second, i);
  }
  return lines;
}

// Lines are kept or dropped whole: on a curved surface a line also runs through faces with no deep corner.
void keepChartedLines(const TinField &tin, Hollows &hollows, IsoLevel &iso)
{
  Links lines = linesOf(iso);
  std::vector<char> keep(iso.segs.size(), 0);
  for (std::size_t i = 0; i < iso.segs.size(); ++i)
  {
    if (hollows.charted(tin.ct.mesh.triangles[static_cast<std::size_t>(iso.segs[i].face)]))
    {
      keep[lines.rootOf(i)] = 1;
    }
  }
  std::vector<IsoSeg> kept;
  for (std::size_t i = 0; i < iso.segs.size(); ++i)
  {
    if (keep[lines.rootOf(i)] != 0)
    {
      kept.push_back(iso.segs[i]);
    }
  }
  iso.segs = std::move(kept);
}

} // namespace

void dropUnchartedHollows(const TinField &tin, const SparseChart &chart, const std::vector<char> &bedNode,
                          std::vector<IsoLevel> &isos)
{
  const std::vector<double> levels = sourceLevels(chart);
  const std::vector<Witness> known = witnesses(tin, chart, bedNode);
  for (IsoLevel &iso : isos)
  {
    if (!levels.empty() && iso.level > levels.back() && !iso.segs.empty())
    {
      Hollows hollows(tin, known, iso.level);
      keepChartedLines(tin, hollows, iso);
    }
  }
}

namespace
{

struct SliceJob
{
  const TinField &tin;
  const SparseChart &chart;
  const DensifyParams &p;
  bool adaptive;
  std::vector<bool> *maskOut;
  const C1Surface *c1;
  const std::vector<char> bedNode;
};

std::vector<IsoLevel> runSlice(const SliceJob &job)
{
  const std::vector<double> levels = densifiedLevels(job.chart, job.p);
  const std::vector<bool> landMask = isobathFaceMask(job.tin, job.chart);
  if (job.maskOut != nullptr)
  {
    *job.maskOut = landMask;
  }
  std::vector<IsoLevel> out =
      job.adaptive ? densifyAdaptiveImpl(AdaptiveSlice{job.tin, job.chart.scaleX, job.p, levels, landMask, job.c1})
                   : contourLevelsMaskedImpl(job.tin, levels, landMask, job.c1);
  dropUnchartedHollows(job.tin, job.chart, job.bedNode, out);
  return out;
}

} // namespace

std::vector<IsoLevel> sliceChartSurface(const TinField &tin, const SparseChart &chart, const DensifyParams &p,
                                        bool adaptive, std::vector<bool> *maskOut)
{
  return runSlice(SliceJob{tin, chart, p, adaptive, maskOut, nullptr, {}});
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
          << ' ' << static_cast<int>(s.evidence) << '\n';
    }
  }
}

void attachIsoConfidence(SurfaceBuild &surface, const SparseChart &chart)
{
  ConfidenceField(chart).attach(surface.isobaths, surface.tin);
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
  os << "step\tserial\tkind\tevent\treason\twx\twy\tz\tlo\thi\tbenefit\tpriority\tmeanEdge\ttarget\trank\n";
  for (const AuditRow &r : audit)
  {
    os << r.step << '\t' << r.serial << '\t' << insertKindName(r.kind) << '\t' << auditEventName(r.event) << '\t'
       << rejectReasonName(r.reason) << '\t' << q.toWorldX(static_cast<std::int64_t>(r.x)) << '\t'
       << q.toWorldY(static_cast<std::int64_t>(r.y)) << '\t' << r.z << '\t' << r.bracketLo << '\t' << r.bracketHi
       << '\t' << r.benefitM << '\t' << r.priority << '\t' << r.meanEdgeM << '\t' << r.targetM << '\t' << r.rank
       << '\n';
  }
}

std::vector<EvidenceSource> selectSources(const ChartEvidence &evidence, const SchedulerParams &params)
{
  std::vector<EvidenceSource> sources = evidence.sources();
  if (params.earsOnly || params.coarseOnly)
  {
    const InsertKind wanted = params.earsOnly ? InsertKind::FlatEar : InsertKind::CoarseFace;
    sources.erase(
        std::remove_if(sources.begin(), sources.end(), [wanted](const EvidenceSource &s) { return s.kind != wanted; }),
        sources.end());
  }
  return sources;
}

// LL_SCHED_DIAG=<prefix>: face census before and after the run plus the insertion journal, one numbered set
// per call. Without the variable the scheduler just runs.
void runScheduler(InsertScheduler &sched, const ChartEvidence &evidence, const SparseChart &chart)
{
  static int diagCall = 0;
  const char *diagPrefix = std::getenv("LL_SCHED_DIAG");
  if (diagPrefix == nullptr)
  {
    sched.run();
    return;
  }
  const std::string diagBase = std::string(diagPrefix) + "." + std::to_string(diagCall++);
  const Quantizer diagQ = quantizerFromChart(chart);
  dumpFaceDiag(evidence, sched.mesh(), diagQ, diagBase + ".faces0.tsv");
  sched.run();
  dumpFaceDiag(evidence, sched.mesh(), diagQ, diagBase + ".faces1.tsv");
  dumpAudit(sched.audit(), diagQ, diagBase + ".audit.tsv");
}

} // namespace

namespace
{

// #232 lab relocation after the insertion loop: free vertices move, vertex count and constraints stay
// unchanged, and the default (0 passes) does nothing.
void applyPostLoopMeshMoves(const SparseChart &chart, const SchedulerParams &params, CanonicalSurface &out)
{
  if (params.postLoopOdtIters <= 0)
  {
    return;
  }
  const Quantizer quant = quantizerFromChart(chart);
  CdtInput moved = out.input;
  odtRelocateFreeVertices(moved, out.originalNodeCount, quant, params.postLoopOdtIters);
  ConstrainedTriangulation ct = delaunayConstrained(moved.nodes, moved.constraints);
  out.input = std::move(moved);
  out.tin = buildTinField(std::move(ct), out.input.depth);
}

} // namespace

CanonicalSurface buildCanonicalSurface(const SparseChart &chart, const SchedulerParams &params)
{
  const CdtInput in = cdtInputFromChart(chart);
  const ChartEvidence evidence(chart, in, params);
  InsertScheduler sched(in, selectSources(evidence, params), chart, params);
  runScheduler(sched, evidence, chart);
  CanonicalSurface out;
  out.tin = sched.tin();
  out.input = sched.input();
  out.originalNodeCount = sched.originalNodeCount();
  out.stats = sched.stats();
  out.audit = sched.audit();
  assignCanonicalHeightEvidence(sched, out);
  applyPostLoopMeshMoves(chart, params, out);
  return out;
}

std::vector<IsoLevel> densifyChartCanonical(const SparseChart &chart, const DensifyParams &p, bool adaptive,
                                            CanonicalSurface &surfaceOut, std::vector<bool> *maskOut)
{
  surfaceOut = buildCanonicalSurface(chart);
  return sliceChartSurface(surfaceOut.tin, chart, p, adaptive, maskOut);
}

void sliceBuiltSurface(SurfaceBuild &out, const SparseChart &chart, const SurfaceParams &params)
{
  out.isobaths = runSlice(
      SliceJob{out.tin, chart, params.densify, params.densify.adaptive, &out.landMask, out.c1.get(), out.bedNode});
}

namespace
{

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

// #200: BRIEF §1.1 in the loop. The scheduler already relaxed every touched neighbourhood after its
// insertion, so its own heights ARE the surface; a global solve afterwards would undo the loop.
SurfaceBuild loopRelaxedEntry(const CanonicalSurface &canonical, const SparseChart &chart, const SurfaceParams &params)
{
  SurfaceBuild out;
  out.originalNodeCount = canonical.originalNodeCount;
  const SchedulerStats &st = canonical.stats;
  out.detail = "inserted " + std::to_string(st.inserted) + ": coarse-topo " + std::to_string(st.insertedCoarse) +
               ", hormann-topo " + std::to_string(st.insertedEars) + ", pocket-topo " +
               std::to_string(st.insertedPockets) + ", local-relax nodes " + std::to_string(st.relax.relaxedNodes) +
               ", written " + std::to_string(st.relax.written) + ", ball-max " + std::to_string(st.relax.ballMax) +
               ", clamps " + std::to_string(st.relax.clamped) + " (lo " + std::to_string(st.relax.clampedLo) + " hi " +
               std::to_string(st.relax.clampedHi) + ")/" + std::to_string(st.relax.noBracket) + ", cg-iters " +
               std::to_string(st.relax.solverIters) +
               (st.relax.pdasIters > 0 ? ", pdas-iters " + std::to_string(st.relax.pdasIters) : "") + ", max-shift " +
               std::to_string(st.relax.maxShiftM);
  out.input = canonical.input;
  out.tin = canonical.tin;
  out.heightEvidence = canonical.heightEvidence;
  sliceBuiltSurface(out, chart, params);
  return out;
}

// What the solves inside bounds did (#280). A failed one left the last sound surface with its extrema cut.
std::string boundedSolveDetail(const TensionSurfaceStats &ts)
{
  const std::string curved = ts.curvedExtremaLeft == 0
                                 ? ""
                                 : ", new tops or bottoms " + std::to_string(ts.curvedExtremaLeft) + " faces, worst " +
                                       std::to_string(ts.curvedExtremaWorstM) + " m";
  return ", extremum-rounds " + std::to_string(ts.extremumRounds) + ", cut-only " + std::to_string(ts.extremaCutOnly) +
         ", failed-solves " + std::to_string(ts.failedSolves) + curved;
}

// CLI summary tail of the product canonical surface: topology counts plus what the heights did.
std::string canonicalTensionDetail(const SchedulerStats &st, const TensionSurfaceStats &ts)
{
  return "inserted " + std::to_string(st.inserted) + ": coarse-topo " + std::to_string(st.insertedCoarse) +
         ", hormann-topo " + std::to_string(st.insertedEars) + ", pocket-topo " + std::to_string(st.insertedPockets) +
         ", tension-heights nonP1 " + std::to_string(ts.nonP1FreeNodes) + "/" + std::to_string(ts.freeNodes) +
         ", coplanar-p1 " + std::to_string(ts.coplanarFreeNodes) + ", closedct " +
         std::to_string(ts.closedContourPockets) + "/" + std::to_string(ts.closedContourNodes) + ", corridor-capped " +
         std::to_string(ts.normalCorridorCapped) + ", pocket-flat " + std::to_string(ts.emptyPocketFlatNodes) +
         ", clamps " + std::to_string(ts.bracketClamped) + "/" + std::to_string(ts.depareClamped) + ", wall-nodes " +
         std::to_string(ts.wallNodes) + ", hinge-rel " + std::to_string(ts.hingeReleasedVertices) +
         boundedSolveDetail(ts);
}

void takeHeights(const TensionSurfaceResult &heights, SurfaceBuild &out)
{
  out.input = heights.input;
  out.tin = heights.tin;
  out.tensionStats = heights.stats;
  out.heightEvidence = heights.heightEvidence;
}

SurfaceBuild buildCanonicalEntry(const SparseChart &chart, const SurfaceParams &params)
{
  const CanonicalSurface canonical = buildCanonicalSurface(chart, params.scheduler);
  const BaseTin base = buildBaseTin(chart);
  ChartForms forms = classifyChart(base.tin, chart);
  if (params.scheduler.localRelax)
  {
    SurfaceBuild relaxed = loopRelaxedEntry(canonical, chart, params);
    relaxed.forms = std::move(forms);
    return relaxed;
  }
  const TensionSurfaceResult heights = solveCanonicalProductHeights(canonical, base.tin, chart, forms, params.tension);
  SurfaceBuild out;
  out.forms = std::move(forms);
  out.originalNodeCount = canonical.originalNodeCount;
  out.detail = canonicalTensionDetail(canonical.stats, heights.stats);
  takeHeights(heights, out);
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
  SurfaceBuild out;
  out.forms = classifyChart(base.tin, chart);
  TensionSurfaceResult tension =
      buildTensionSurface(base.tin, cdtInputFromChart(chart), chart, out.forms, params.tension);
  out.thalwegs = findThalwegs(chart, base.tin, out.forms.channels);
  out.originalNodeCount = tension.stats.originalNodes;
  const TensionSurfaceStats &ts = tension.stats;
  out.detail = "free " + std::to_string(ts.freeNodes) + ", pcg " + std::to_string(ts.pcgItersRun) +
               ", evidence nonP1 " + std::to_string(ts.nonP1FreeNodes) + "/" + std::to_string(ts.freeNodes) +
               ", coplanar-p1 " + std::to_string(ts.coplanarFreeNodes) + ", closedct " +
               std::to_string(ts.closedContourPockets) + "/" + std::to_string(ts.closedContourNodes) +
               ", corridor-capped " + std::to_string(ts.normalCorridorCapped) + ", pocket-flat " +
               std::to_string(ts.emptyPocketFlatNodes) + ", clamps " + std::to_string(ts.bracketClamped) + "/" +
               std::to_string(ts.depareClamped) + ", wall-nodes " + std::to_string(ts.wallNodes) + ", hinge-rel " +
               std::to_string(ts.hingeReleasedVertices) + ", partial-shore " +
               std::to_string(tension.input.partialShoreOverlaps) + boundedSolveDetail(ts);
  out.input = std::move(tension.input);
  out.tin = std::move(tension.tin);
  out.tensionStats = ts;
  out.heightEvidence = std::move(tension.heightEvidence);
  out.bedNode = std::move(tension.bedNode);
  sliceBuiltSurface(out, chart, params);
  return out;
}

std::string c1DetailTail(const C1Surface &c1)
{
  return ", contour-edges " + std::to_string(c1.contourEdges) + ", range-ring " +
         std::to_string(c1.initialRingingFaces) + ", range-iter " + std::to_string(c1.rangeIterations) +
         ", range-over " + std::to_string(c1.finalWorstOvershootM);
}

SurfaceBuild buildC1Entry(const SparseChart &chart, const SurfaceParams &params)
{
  const CanonicalSurface canonical = buildCanonicalSurface(chart, params.scheduler);
  const BaseTin base = buildBaseTin(chart);
  SurfaceBuild out;
  out.forms = classifyChart(base.tin, chart);
  out.originalNodeCount = canonical.originalNodeCount;
  if (params.scheduler.localRelax)
  {
    out.input = canonical.input;
    out.tin = canonical.tin;
    out.heightEvidence = canonical.heightEvidence;
    out.detail = "c1 local-relax inserted " + std::to_string(canonical.stats.inserted);
  }
  else
  {
    const TensionSurfaceResult heights =
        solveCanonicalProductHeights(canonical, base.tin, chart, out.forms, params.tension);
    takeHeights(heights, out);
    out.detail = "c1 tension inserted " + std::to_string(canonical.stats.inserted);
  }
  out.c1 = std::make_shared<C1Surface>(
      buildC1Surface(out.tin, C1SurfaceOptions{params.c1.variant, params.c1.exactOppositeCubic, params.c1.microPairFix,
                                               params.c1.bridgeConstrained, params.densify.c1ExactHaloDepth}));
  out.detail += c1DetailTail(*out.c1);
  sliceBuiltSurface(out, chart, params);
  return out;
}

const std::array<SurfaceMethodInfo, 5> kSurfaceMethods{{
    {surface::SurfaceMethod::Naive, "naive", "", buildNaiveEntry},
    {surface::SurfaceMethod::Canonical, "canonical", "canonical-", buildCanonicalEntry},
    {surface::SurfaceMethod::Strip, "strip", "strip-", buildStripEntry},
    {surface::SurfaceMethod::Tension, "tension", "tension-", buildTensionEntry},
    {surface::SurfaceMethod::CloughTocher, "clough-tocher", "c1-", buildC1Entry},
}};

} // namespace

SurfaceBuild buildCanonicalTopologyControlSurface(const SparseChart &chart, const SurfaceParams &params)
{
  return buildCanonicalP1Entry(chart, params);
}

TensionSurfaceResult solveCanonicalProductHeights(const CanonicalSurface &surface, const TinField &baseTin,
                                                  const SparseChart &chart, const ChartForms &forms,
                                                  const TensionSurfaceParams &params)
{
  TensionSurfaceResult out = solveTensionSurface(canonicalHeightCache(surface), baseTin, chart, forms, params);
  const std::size_t n = std::min(out.heightEvidence.size(), surface.heightEvidence.size());
  for (std::size_t i = 0; i < n; ++i)
  {
    out.heightEvidence[i] |= surface.heightEvidence[i];
  }
  return out;
}

const std::array<SurfaceMethodInfo, 5> &surfaceMethodRegistry() { return kSurfaceMethods; }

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

void reportRestorationRejections(const SparseChart &chart, const DepareRestoration &restoration)
{
  const Quantizer q = quantizerFromChart(chart);
  for (const RestoredIsobathRejection &r : restoration.rejections)
  {
    std::fprintf(
        stderr,
        "restored_isobath rejected: level %.3f piece (%.1f,%.1f)-(%.1f,%.1f), sounding (%.1f,%.1f) depth %.3f\n",
        r.level, q.toWorldX(r.a.x), q.toWorldY(r.a.y), q.toWorldX(r.b.x), q.toWorldY(r.b.y),
        q.toWorldX(r.sounding.pos.x), q.toWorldY(r.sounding.pos.y), r.sounding.depth);
  }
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
  SparseChart source = chart;
  if (params.densify.curvedSourceIsobaths)
  {
    CurveSourceStats st;
    source = curveSourceIsobaths(chart, &st);
    source.sourceSpacing = buildSourceSpacing(chart); // scale of the chart as charted, not of the curves
    std::fprintf(stderr,
                 "curved_source_isobaths (EXPERIMENTAL #231): source isobath vertices=%d, added=%d (+%.1f%%); "
                 "spans=%d curved=%d density_capped=%d; left straight: end=%d flat=%d quay=%d conflict=%d "
                 "sounding=%d\n",
                 st.sourceVertices, st.pointsAdded,
                 st.sourceVertices > 0 ? 100.0 * st.pointsAdded / st.sourceVertices : 0.0, st.spans, st.curved,
                 st.densityCapped, st.endSpan, st.flat, st.nearQuay, st.conflict, st.sounding);
  }
  const DepareRestoration restoration = restoreDepareIsobaths(chart);
  reportRestorationRejections(chart, restoration);
  const SparseChart model = mergeRestoredIsobaths(source, restoration);
  SurfaceBuild out = surfaceMethodInfo(method).build(model, params);
  attachIsoConfidence(out, model);
  return out;
}

OriginalsDrift originalNodeDrift(const SurfaceBuild &surface, const SparseChart &chart)
{
  const CdtInput originals = cdtInputFromChart(chart);
  OriginalsDrift drift;
  const int n = std::min(surface.originalNodeCount, static_cast<int>(originals.nodes.size()));
  for (int i = 0; i < n; ++i)
  {
    const std::size_t k = static_cast<std::size_t>(i);
    drift.maxX = std::max(drift.maxX, std::fabs(static_cast<double>(surface.input.nodes[k].x - originals.nodes[k].x)));
    drift.maxY = std::max(drift.maxY, std::fabs(static_cast<double>(surface.input.nodes[k].y - originals.nodes[k].y)));
    drift.maxZ = std::max(drift.maxZ, std::fabs(surface.input.depth[k] - originals.depth[k]));
  }
  return drift;
}

Stage4Mesh canonicalMesh(const SparseChart &chart, const CanonicalSurface &surface)
{
  Dcel dcel = buildDcel(surface.tin.ct);
  AnisoField af = buildAnisoField(surface.tin, dcel, AnisoParams{});
  return Stage4Mesh{surface.tin, std::move(dcel), std::move(af), quantizerFromChart(chart), chart, nullptr};
}

} // namespace leadline
