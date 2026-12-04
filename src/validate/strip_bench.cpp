#include "validate/strip_bench.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "cdt_input.h"
#include "contour_tin.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/contour_graph.h"
#include "geomorph/feature_support.h"
#include "geomorph/segment_index.h"

namespace leadline
{

namespace
{

constexpr double kEps = 1e-9;

struct WorldSeg
{
  double ax = 0.0;
  double ay = 0.0;
  double bx = 0.0;
  double by = 0.0;
};

[[nodiscard]] WorldSeg toWorld(const Segment &s, const Quantizer &quant)
{
  return WorldSeg{quant.toWorldX(s.a.x), quant.toWorldY(s.a.y), quant.toWorldX(s.b.x), quant.toWorldY(s.b.y)};
}

[[nodiscard]] std::vector<WorldSeg> toWorld(const std::vector<Segment> &segs, const Quantizer &quant)
{
  std::vector<WorldSeg> out;
  out.reserve(segs.size());
  for (const Segment &s : segs)
  {
    out.push_back(toWorld(s, quant));
  }
  return out;
}

// World-space ladder segments. Bracket classification and widths must be in metres: the Quantizer
// is per-axis (133), so a grid-space width is not a length. Segments (not ContourLine) carry the
// exact double endpoints; nothing is rounded back to the integer grid.
[[nodiscard]] std::map<double, std::vector<WorldSeg>> worldLadder(const SparseChart &chart, const Quantizer &quant)
{
  std::map<double, std::vector<WorldSeg>> out;
  for (const Contour &c : chart.contours)
  {
    std::vector<WorldSeg> &level = out[c.level];
    for (const Segment &s : c.segments)
    {
      level.push_back(toWorld(s, quant));
    }
  }
  return out;
}

// R-tree over a world-metre segment list (#150): the bench walks 10-60k samples per side, and a
// linear segment scan per sample was seconds on 50k-vertex cells.
[[nodiscard]] SegmentIndex indexSegs(const std::vector<WorldSeg> &segs)
{
  std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> pairs;
  pairs.reserve(segs.size());
  for (const WorldSeg &s : segs)
  {
    pairs.push_back({{s.ax, s.ay}, {s.bx, s.by}});
  }
  SegmentIndex idx;
  idx.build(pairs);
  return idx;
}

[[nodiscard]] double nearestDistance(const SegmentIndex &idx, const std::array<double, 2> &p)
{
  std::array<double, 2> q{};
  if (!idx.nearest(p, q))
  {
    return std::numeric_limits<double>::infinity();
  }
  return std::hypot(q[0] - p[0], q[1] - p[1]);
}

[[nodiscard]] bool nearestPointOnSegs(const SegmentIndex &idx, const std::array<double, 2> &p,
                                      std::array<double, 2> &out)
{
  return idx.nearest(p, out);
}

// Walk every segment at ~stepM arc length, including both endpoints (shared endpoints duplicate
// between adjacent segments, which is harmless for nearest-distance statistics).
[[nodiscard]] std::vector<std::array<double, 2>> sampleWorld(const std::vector<Segment> &segs, const Quantizer &quant,
                                                             double stepM)
{
  const double step = std::max(stepM, 1.0e-6);
  std::vector<std::array<double, 2>> out;
  for (const Segment &s : segs)
  {
    const WorldSeg w = toWorld(s, quant);
    const double len = std::hypot(w.bx - w.ax, w.by - w.ay);
    const int n = std::max(1, static_cast<int>(std::ceil(len / step)));
    for (int k = 0; k <= n; ++k)
    {
      const double t = static_cast<double>(k) / n;
      out.push_back({w.ax + t * (w.bx - w.ax), w.ay + t * (w.by - w.ay)});
    }
  }
  return out;
}

// One polyline segment of the hidden rung in world metres, with its cumulative arc interval.
// Concatenation order is the reference-line order; no arc length is invented across disconnected lines.
struct OracleArcSeg
{
  double s0 = 0.0;
  double s1 = 0.0;
  double ax = 0.0;
  double ay = 0.0;
  double bx = 0.0;
  double by = 0.0;
};

void appendOracleArc(std::vector<OracleArcSeg> &out, const Point &a, const Point &b, const Quantizer &quant, double &at)
{
  const double ax = quant.toWorldX(a.x);
  const double ay = quant.toWorldY(a.y);
  const double bx = quant.toWorldX(b.x);
  const double by = quant.toWorldY(b.y);
  const double len = std::hypot(bx - ax, by - ay);
  if (len <= kEps)
  {
    return;
  }
  out.push_back(OracleArcSeg{at, at + len, ax, ay, bx, by});
  at += len;
}

[[nodiscard]] std::vector<OracleArcSeg> oracleArcs(const std::vector<ContourLine> &lines, const Quantizer &quant)
{
  std::vector<OracleArcSeg> out;
  double at = 0.0;
  for (const ContourLine &line : lines)
  {
    if (line.pts.size() < 2)
    {
      continue;
    }
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t k = 0; k < nseg; ++k)
    {
      appendOracleArc(out, line.pts[k], line.pts[(k + 1) % line.pts.size()], quant, at);
    }
  }
  return out;
}

[[nodiscard]] std::array<double, 2> oracleArcPoint(const OracleArcSeg &seg, double target)
{
  const double t = std::clamp((target - seg.s0) / (seg.s1 - seg.s0), 0.0, 1.0);
  return {seg.ax + t * (seg.bx - seg.ax), seg.ay + t * (seg.by - seg.ay)};
}

struct DistAccum
{
  std::vector<double> d;
  std::vector<double> x;
  std::vector<double> y;

  void add(double dist, const std::array<double, 2> &p)
  {
    d.push_back(dist);
    x.push_back(p[0]);
    y.push_back(p[1]);
  }

  [[nodiscard]] StripDevStats finish() const
  {
    StripDevStats s;
    s.n = static_cast<int>(d.size());
    if (d.empty())
    {
      return s;
    }
    double sum = 0.0;
    std::size_t worst = 0;
    for (std::size_t i = 0; i < d.size(); ++i)
    {
      sum += d[i];
      if (d[i] > d[worst] + 1.0e-12) // ties keep the earliest sample (stable "first maximum")
      {
        worst = i;
      }
    }
    s.mean = sum / static_cast<double>(d.size());
    s.max = d[worst];
    s.worstX = x[worst];
    s.worstY = y[worst];
    std::vector<double> sorted = d;
    std::sort(sorted.begin(), sorted.end());
    const std::size_t rank = static_cast<std::size_t>(std::ceil(0.95 * static_cast<double>(sorted.size()))) - 1;
    s.p95 = sorted[std::min(rank, sorted.size() - 1)];
    return s;
  }
};

// Nearest points on the two bracketing rungs. `have` only says both lines exist; `inside` also
// requires the query to lie between them: the strip width is bounded by the reach, and the query's
// projection onto q1->q2 falls on the segment (not past either rung). The 1.5 width slack keeps a
// point slightly off the q1->q2 normal but genuinely between the isobaths.
struct BracketGeom
{
  bool have = false;
  double d1 = 0.0;
  double d2 = 0.0;
  std::array<double, 2> q1{};
  std::array<double, 2> q2{};
};

[[nodiscard]] BracketGeom bracketAt(const SegmentIndex &l1, const SegmentIndex &l2, const std::array<double, 2> &p)
{
  BracketGeom b;
  if (l1.empty() || l2.empty())
  {
    return b;
  }
  if (!nearestPointOnSegs(l1, p, b.q1) || !nearestPointOnSegs(l2, p, b.q2))
  {
    return b;
  }
  b.have = true;
  b.d1 = std::hypot(b.q1[0] - p[0], b.q1[1] - p[1]);
  b.d2 = std::hypot(b.q2[0] - p[0], b.q2[1] - p[1]);
  return b;
}

[[nodiscard]] double bracketWidth(const BracketGeom &b) { return std::hypot(b.q2[0] - b.q1[0], b.q2[1] - b.q1[1]); }

[[nodiscard]] bool insideBracket(const BracketGeom &b, const std::array<double, 2> &p, double reachM)
{
  if (!b.have)
  {
    return false;
  }
  const double w = bracketWidth(b);
  if (w <= kEps || (reachM >= 0.0 && w > reachM))
  {
    return false;
  }
  const double t = ((p[0] - b.q1[0]) * (b.q2[0] - b.q1[0]) + (p[1] - b.q1[1]) * (b.q2[1] - b.q1[1])) / (w * w);
  if (t < 0.0 || t > 1.0)
  {
    return false;
  }
  return b.d1 + b.d2 <= 1.5 * w + kEps;
}

[[nodiscard]] double median(std::vector<double> values)
{
  if (values.empty())
  {
    return 0.0;
  }
  std::sort(values.begin(), values.end());
  return values[values.size() / 2];
}

[[nodiscard]] double widthReach(const std::vector<double> &widths)
{
  const double reach = 2.0 * median(widths);
  return reach > 0.0 ? reach : -1.0;
}

double curvyDepth(double x, double y)
{
  const double base = 1.0 + 0.020 * y; // rungs 5/10/15 cross at y = 200/450/700 m
  const double bank = 2.8 * std::exp(-((x - 280.0) * (x - 280.0) + (y - 330.0) * (y - 330.0)) / (2.0 * 140.0 * 140.0));
  const double embay =
      -3.0 * std::exp(-((x - 720.0) * (x - 720.0) + (y - 650.0) * (y - 650.0)) / (2.0 * 130.0 * 130.0));
  const double waveX = std::sin(2.0 * 3.14159265358979323846 * x / 500.0);
  const double waveY = std::exp(-((y - 500.0) * (y - 500.0)) / (2.0 * 260.0 * 260.0));
  return base + bank + embay + 0.6 * waveX * waveY;
}

} // namespace

CurvyScene buildCurvyScene()
{
  const GridSpec spec{401, 401, 0.0, 0.0, 2.5, 2.5};
  TruthField truth(spec);
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      truth.set(i, j, curvyDepth(truth.worldX(i), truth.worldY(j)));
    }
  }
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.levels = {5.0, 10.0, 15.0};
  opts.soundingStep = 20;
  opts.depareZmin = 5.0;
  opts.depareZmax = 15.0;
  opts.targetScaleDenom = 20000.0; // 6 m DP tolerance: smooth, chart-like isobaths
  opts.smoothContourCorners = true;
  CurvyScene scene;
  scene.truth = std::move(truth);
  scene.chart = buildSparseChart(scene.truth, quant, opts);
  scene.holdoutLevel = 10.0;
  return scene;
}

double autoHoldoutLevel(const SparseChart &chart)
{
  const std::vector<double> levels = chartLevelsUnique(chart);
  if (levels.size() < 2)
  {
    return 0.0;
  }
  return levels[levels.size() / 2];
}

namespace
{

// Drawn length of every charted level, world metres (per-axis grid scale applied).
[[nodiscard]] std::map<double, double> drawnLengthM(const SparseChart &chart)
{
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  std::map<double, double> out;
  for (const Contour &c : chart.contours)
  {
    double &len = out[c.level];
    for (const Segment &s : c.segments)
    {
      len += strip_detail::worldLen(quant, s.b.x - s.a.x, s.b.y - s.a.y);
    }
  }
  return out;
}

} // namespace

double widestHoldoutLevel(const SparseChart &chart)
{
  const std::vector<double> levels = chartLevelsUnique(chart);
  if (levels.size() < 3)
  {
    return 0.0;
  }
  const std::map<double, double> lengthM = drawnLengthM(chart);
  double best = 0.0;
  double bestLen = -1.0;
  for (std::size_t i = 1; i + 1 < levels.size(); ++i) // index 0 and back() are the ladder ends
  {
    if (levels[i - 1] <= 0.0) // no lower neighbour above the 0 m datum
    {
      continue;
    }
    const auto it = lengthM.find(levels[i]);
    const double len = it == lengthM.end() ? 0.0 : it->second;
    if (len > bestLen)
    {
      bestLen = len;
      best = levels[i];
    }
  }
  return bestLen > 0.0 ? best : 0.0;
}

HoldoutChart holdOutLevel(const SparseChart &chart, double level)
{
  HoldoutChart out;
  out.level = level;
  out.chart = chart;
  const ContourGraph fullGraph = buildContourGraph(chart);
  for (const ContourLine &line : fullGraph.lines)
  {
    if (std::abs(line.level - level) <= kEps)
    {
      out.referenceLines.push_back(line);
    }
  }
  for (const Contour &c : chart.contours)
  {
    if (std::abs(c.level - level) <= kEps)
    {
      out.referenceSegments.insert(out.referenceSegments.end(), c.segments.begin(), c.segments.end());
    }
  }
  out.chart.contours.erase(std::remove_if(out.chart.contours.begin(), out.chart.contours.end(),
                                          [level](const Contour &c) { return std::abs(c.level - level) <= kEps; }),
                           out.chart.contours.end());
  return out;
}

OracleSample sampleOraclePoints(const std::vector<ContourLine> &lines, const Quantizer &quant, int budget)
{
  OracleSample out;
  if (budget <= 0)
  {
    return out;
  }
  const std::vector<OracleArcSeg> arcs = oracleArcs(lines, quant);
  if (arcs.empty())
  {
    return out;
  }
  out.lengthM = arcs.back().s1;
  out.spacingM = out.lengthM / static_cast<double>(budget);
  std::size_t at = 0;
  out.points.reserve(static_cast<std::size_t>(budget));
  for (int k = 0; k < budget; ++k)
  {
    const double target = (static_cast<double>(k) + 0.5) * out.spacingM;
    while (at + 1 < arcs.size() && target > arcs[at].s1)
    {
      ++at;
    }
    const std::array<double, 2> p = oracleArcPoint(arcs[at], target);
    out.points.push_back(quant.toGrid(p[0], p[1]));
  }
  return out;
}

StripDevStats deviationStats(const std::vector<Segment> &from, const std::vector<Segment> &to, const Quantizer &quant,
                             double stepM)
{
  DistAccum acc;
  if (to.empty())
  {
    return acc.finish();
  }
  const SegmentIndex idx = indexSegs(toWorld(to, quant));
  for (const std::array<double, 2> &p : sampleWorld(from, quant, stepM))
  {
    acc.add(nearestDistance(idx, p), p);
  }
  return acc.finish();
}

namespace
{

[[nodiscard]] std::set<std::pair<std::int64_t, std::int64_t>> occupiedNodes(const SparseChart &chart)
{
  const CdtInput existing = cdtInputFromChart(chart);
  std::set<std::pair<std::int64_t, std::int64_t>> out;
  for (const Point &p : existing.nodes)
  {
    out.emplace(p.x, p.y);
  }
  return out;
}

// Bench-only ceiling probe: inject the hidden rung as perfect soundings into the THINNED chart.
// Exact-coordinate collisions are skipped rather than overwriting an original node's depth or duplicating
// a rounded oracle sample; the requested/actual counts make that loss explicit.
void applyOracle(SparseChart &heldChart, const StripBenchOptions &opts, StripBenchResult &res)
{
  if (opts.oracleBudget <= 0)
  {
    return;
  }
  const Quantizer quant(heldChart.scaleX, heldChart.scaleY, heldChart.originX, heldChart.originY);
  const OracleSample sample = sampleOraclePoints(res.referenceLines, quant, opts.oracleBudget);
  res.oracleRequested = opts.oracleBudget;
  res.oracleSpacingM = sample.spacingM;
  const double bracketDepth = res.haveStrip ? res.l2 - res.l1 : 0.0;
  res.oracleDepth = res.holdoutLevel + opts.oracleDepthOffsetFrac * bracketDepth;
  std::set<std::pair<std::int64_t, std::int64_t>> occupied = occupiedNodes(heldChart);
  for (const Point &p : sample.points)
  {
    if (!occupied.emplace(p.x, p.y).second)
    {
      ++res.oracleSkipped;
      continue;
    }
    const Sounding s{p, res.oracleDepth, SoundingRole::Cartographic};
    heldChart.soundings.push_back(s);
    res.oracleSoundings.push_back(s);
  }
  res.oracleCount = static_cast<int>(res.oracleSoundings.size());
}

// The canonical surface (#153) on the thinned chart: the scheduler's own TIN, with the appended tail
// kept as provenance for the bench result.
Stage4Mesh buildScheduledMesh(const SparseChart &heldChart, const StripBenchOptions &opts, StripBenchResult &res)
{
  CanonicalSurface surf = buildCanonicalSurface(heldChart, opts.schedulerParams);
  res.schedulerStats = surf.stats;
  const std::size_t orig = static_cast<std::size_t>(surf.originalNodeCount);
  res.steinerNodes.assign(surf.input.nodes.begin() + static_cast<std::ptrdiff_t>(orig), surf.input.nodes.end());
  res.steinerDepth.assign(surf.input.depth.begin() + static_cast<std::ptrdiff_t>(orig), surf.input.depth.end());
  return canonicalMesh(heldChart, surf);
}

// The thinned-chart surface. Naive: the production P1 mesh (#145 baseline, unchanged path).
// StripRefine (#146): strip-refined with profile-z Steiner points. StripRelax (#147): additionally
// relaxed toward interior soundings. Scheduler (#153): the canonical surface. Fills the stats and the
// final Steiner tail into `res`.
Stage4Mesh buildDensifiedMesh(const SparseChart &heldChart, const StripBenchOptions &opts, StripBenchResult &res)
{
  if (opts.densify == StripDensify::Naive)
  {
    return buildMeshFromChart(heldChart);
  }
  if (opts.densify == StripDensify::Scheduler)
  {
    return buildScheduledMesh(heldChart, opts, res);
  }
  const Stage4Mesh base = buildMeshFromChart(heldChart);
  const CdtInput in = cdtInputFromChart(heldChart); // same pure assembly as above: index-aligned
  const StripRefineResult rr = stripRefine(base.tin, in, heldChart, opts.stripParams);
  res.stripStats = rr.stats;
  CdtInput densified = rr.input;
  if (opts.densify == StripDensify::StripRelax)
  {
    StripRelaxParams rp = opts.relaxParams;
    rp.originalNodeCount = rr.originalNodeCount;
    const StripRelaxResult rl = stripRelax(rr.tin, densified, heldChart, rp);
    res.relaxStats = rl.stats;
    densified = rl.input;
  }
  const std::size_t orig = in.nodes.size();
  res.steinerNodes.assign(densified.nodes.begin() + static_cast<std::ptrdiff_t>(orig), densified.nodes.end());
  res.steinerDepth.assign(densified.depth.begin() + static_cast<std::ptrdiff_t>(orig), densified.depth.end());
  return buildMeshFromCdtInput(densified, base.quant, heldChart);
}

// Ladder neighbours of the held-out level from the thinned chart.
void pickLadder(StripBenchResult &res, const SparseChart &thinned, double holdout)
{
  for (const double lv : chartLevelsUnique(thinned))
  {
    if (lv < holdout)
    {
      res.l1 = lv;
    }
    else if (lv > holdout && res.l2 == 0.0)
    {
      res.l2 = lv;
    }
  }
  res.haveStrip = res.l1 > 0.0 && res.l2 > 0.0;
}

// Build the thinned mesh once; the reference rung is moved into `res` so callers can plot it.
bool prepareHoldout(StripBenchResult &res, const SparseChart &chart, const StripBenchOptions &opts)
{
  res.fullChart = chart;
  res.holdoutLevel = opts.holdoutLevel > 0.0 ? opts.holdoutLevel : autoHoldoutLevel(chart);
  if (res.holdoutLevel <= 0.0)
  {
    return false;
  }
  HoldoutChart held = holdOutLevel(chart, res.holdoutLevel);
  res.referenceLines = std::move(held.referenceLines);
  res.referenceSegments = std::move(held.referenceSegments);
  pickLadder(res, held.chart, res.holdoutLevel);
  applyOracle(held.chart, opts, res);
  res.mesh.emplace(buildDensifiedMesh(held.chart, opts, res));
  res.reconstruction = toSegments(opts.exactLevelEdges ? contourLevelExactEdges(res.mesh->tin, res.holdoutLevel)
                                                       : contourLevel(res.mesh->tin, res.holdoutLevel));
  return true;
}

void pickWorst(StripBenchResult &res)
{
  if (res.reconBracketed.n > 0)
  {
    res.worstAt = {res.reconBracketed.worstX, res.reconBracketed.worstY};
    res.worstBracketed = true;
  }
  else if (res.reconUnbounded.n > 0)
  {
    res.worstAt = {res.reconUnbounded.worstX, res.reconUnbounded.worstY};
  }
}

// No usable ladder: every sample is unbounded. Means and maxima are still honest, but they mix
// extrapolation with the strip and must never be quoted as a bracketed number.
void fillNoStrip(StripBenchResult &res, const std::vector<std::array<double, 2>> &reconPts,
                 const std::vector<std::array<double, 2>> &refPts)
{
  res.l1 = 0.0; // report no bracket, not a half ladder
  res.l2 = 0.0;
  const SegmentIndex refIdx = indexSegs(toWorld(res.referenceSegments, res.mesh->quant));
  const SegmentIndex reconIdx = indexSegs(toWorld(res.reconstruction, res.mesh->quant));
  DistAccum a;
  for (const std::array<double, 2> &p : reconPts)
  {
    a.add(nearestDistance(refIdx, p), p);
  }
  DistAccum b;
  for (const std::array<double, 2> &p : refPts)
  {
    b.add(nearestDistance(reconIdx, p), p);
  }
  res.reconUnbounded = a.finish();
  res.refUnbounded = b.finish();
  pickWorst(res);
}

struct SideSamples
{
  std::vector<std::array<double, 2>> recon;
  std::vector<std::array<double, 2>> ref;
};

SideSamples sampleSides(const StripBenchResult &res, double stepM)
{
  return {sampleWorld(res.reconstruction, res.mesh->quant, stepM),
          sampleWorld(res.referenceSegments, res.mesh->quant, stepM)};
}

struct BracketLines
{
  const SegmentIndex &l1;
  const SegmentIndex &l2;
};

struct BracketPopulation
{
  std::vector<BracketGeom> geom;
  std::vector<double> widths;
};

BracketPopulation bracketPopulation(const BracketLines &lines, const std::vector<std::array<double, 2>> &pts)
{
  BracketPopulation out;
  out.geom.reserve(pts.size());
  for (const std::array<double, 2> &p : pts)
  {
    const BracketGeom b = bracketAt(lines.l1, lines.l2, p);
    out.geom.push_back(b);
    if (!b.have)
    {
      continue;
    }
    const double w = bracketWidth(b);
    const double t = ((p[0] - b.q1[0]) * (b.q2[0] - b.q1[0]) + (p[1] - b.q1[1]) * (b.q2[1] - b.q1[1])) / (w * w);
    if (w > kEps && t >= 0.0 && t <= 1.0)
    {
      out.widths.push_back(w);
    }
  }
  return out;
}

struct LineEvalGeometry
{
  const SegmentIndex &l1;
  const SegmentIndex &l2;
  const SegmentIndex &line;
  const SegmentIndex &ref;
};

struct EvalAccum
{
  DistAccum lineB;
  DistAccum lineU;
  DistAccum refB;
  DistAccum refU;
  int refBn = 0;
  int cover100 = 0;
  int cover250 = 0;
  int cover500 = 0;

  void addLine(bool inside, double d, const std::array<double, 2> &p) { (inside ? lineB : lineU).add(d, p); }

  void addRef(bool inside, double d, const std::array<double, 2> &p)
  {
    refBn += inside ? 1 : 0;
    cover100 += inside && d <= 100.0 ? 1 : 0;
    cover250 += inside && d <= 250.0 ? 1 : 0;
    cover500 += inside && d <= 500.0 ? 1 : 0;
    (inside ? refB : refU).add(d, p);
  }

  [[nodiscard]] double coverFraction(int hits) const
  {
    return refBn > 0 ? static_cast<double>(hits) / static_cast<double>(refBn) : 0.0;
  }

  [[nodiscard]] BracketedLineEval finish() const
  {
    BracketedLineEval out;
    out.lineBracketed = lineB.finish();
    out.lineUnbounded = lineU.finish();
    out.refBracketed = refB.finish();
    out.refUnbounded = refU.finish();
    out.refCover100 = coverFraction(cover100);
    out.refCover250 = coverFraction(cover250);
    out.refCover500 = coverFraction(cover500);
    return out;
  }
};

struct EvalInput
{
  const BracketLines &lines;
  const BracketPopulation &pop;
  const std::vector<std::array<double, 2>> &linePts;
  const std::vector<std::array<double, 2>> &refPts;
  const SegmentIndex &lineIdx;
  const SegmentIndex &refIdx;
  double reachM = -1.0;
};

BracketedLineEval evaluateSamples(const EvalInput &in)
{
  EvalAccum acc;
  for (std::size_t k = 0; k < in.linePts.size(); ++k)
  {
    const std::array<double, 2> &p = in.linePts[k];
    acc.addLine(insideBracket(in.pop.geom[k], p, in.reachM), nearestDistance(in.refIdx, p), p);
  }
  for (const std::array<double, 2> &p : in.refPts)
  {
    const bool inside = insideBracket(bracketAt(in.lines.l1, in.lines.l2, p), p, in.reachM);
    acc.addRef(inside, nearestDistance(in.lineIdx, p), p);
  }
  BracketedLineEval out = acc.finish();
  out.bracketReachM = in.reachM;
  return out;
}

double resolveReach(double requested, const std::vector<double> &widths)
{
  return requested != 0.0 ? requested : widthReach(widths);
}

BracketedLineEval evaluateLineSamples(const LineEvalGeometry &geom, const std::vector<std::array<double, 2>> &linePts,
                                      const std::vector<std::array<double, 2>> &refPts, double requestedReach)
{
  const BracketLines lines{geom.l1, geom.l2};
  const BracketPopulation pop = bracketPopulation(lines, linePts);
  const double reach = resolveReach(requestedReach, pop.widths);
  const EvalInput input{lines, pop, linePts, refPts, geom.line, geom.ref, reach};
  return evaluateSamples(input);
}

void copyEval(StripBenchResult &res, const BracketedLineEval &eval)
{
  res.bracketReachM = eval.bracketReachM;
  res.reconBracketed = eval.lineBracketed;
  res.reconUnbounded = eval.lineUnbounded;
  res.refBracketed = eval.refBracketed;
  res.refUnbounded = eval.refUnbounded;
  pickWorst(res);
}

} // namespace

BracketedLineEval bracketedLineDeviation(const BracketedLineQuery &query)
{
  const std::map<double, std::vector<WorldSeg>> ladder = worldLadder(query.chart, query.quant);
  const auto i1 = ladder.find(query.l1);
  const auto i2 = ladder.find(query.l2);
  if (i1 == ladder.end() || i2 == ladder.end() || i1->second.empty() || i2->second.empty())
  {
    return BracketedLineEval{};
  }
  const SegmentIndex l1Idx = indexSegs(i1->second);
  const SegmentIndex l2Idx = indexSegs(i2->second);
  const SegmentIndex lineIdx = indexSegs(toWorld(query.line, query.quant));
  const SegmentIndex refIdx = indexSegs(toWorld(query.reference, query.quant));
  const LineEvalGeometry geom{l1Idx, l2Idx, lineIdx, refIdx};
  const std::vector<std::array<double, 2>> linePts = sampleWorld(query.line, query.quant, query.sampleStepM);
  const std::vector<std::array<double, 2>> refPts = sampleWorld(query.reference, query.quant, query.sampleStepM);
  return evaluateLineSamples(geom, linePts, refPts, query.bracketReachM);
}

StripBenchResult runStripBenchmark(const SparseChart &chart, const StripBenchOptions &opts)
{
  StripBenchResult res;
  if (!prepareHoldout(res, chart, opts))
  {
    return res;
  }
  const SideSamples pts = sampleSides(res, opts.sampleStepM);
  if (!res.haveStrip)
  {
    fillNoStrip(res, pts.recon, pts.ref);
    return res;
  }
  const std::map<double, std::vector<WorldSeg>> ladder = worldLadder(res.fullChart, res.mesh->quant);
  const auto i1 = ladder.find(res.l1);
  const auto i2 = ladder.find(res.l2);
  if (i1 == ladder.end() || i2 == ladder.end() || i1->second.empty() || i2->second.empty())
  {
    res.haveStrip = false;
    fillNoStrip(res, pts.recon, pts.ref);
    return res;
  }
  const SegmentIndex l1Idx = indexSegs(i1->second);
  const SegmentIndex l2Idx = indexSegs(i2->second);
  const SegmentIndex reconIdx = indexSegs(toWorld(res.reconstruction, res.mesh->quant));
  const SegmentIndex refIdx = indexSegs(toWorld(res.referenceSegments, res.mesh->quant));
  const LineEvalGeometry geom{l1Idx, l2Idx, reconIdx, refIdx};
  copyEval(res, evaluateLineSamples(geom, pts.recon, pts.ref, opts.bracketReachM));
  return res;
}

StripBenchResult runCurvyBenchmark(const StripBenchOptions &opts)
{
  CurvyScene scene = buildCurvyScene();
  StripBenchOptions withLevel = opts;
  withLevel.holdoutLevel = scene.holdoutLevel;
  return runStripBenchmark(scene.chart, withLevel);
}

} // namespace leadline
