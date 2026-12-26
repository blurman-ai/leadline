#include "validate/strip_bench.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "cdt_input.h"
#include "chart_curve.h"
#include "chart_ops.h"
#include "chart_quantizer.h"
#include "contour_tin.h"
#include "geomorph/contour_correspondence.h"
#include "geomorph/contour_graph.h"
#include "geomorph/feature_support.h"
#include "geomorph/segment_index.h"
#include "interpolate/source_spacing.h"
#include "stage4.h"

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
  const Quantizer quant = quantizerFromChart(chart);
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

namespace
{
void widenHeldOutDepares(SparseChart &chart, double level)
{
  double l1 = -1e30;
  double l2 = 1e30;
  for (const Contour &c : chart.contours)
  {
    if (c.level < level - kEps)
      l1 = std::max(l1, c.level);
    if (c.level > level + kEps)
      l2 = std::min(l2, c.level);
  }
  auto drop = [level, l1, l2](DeparePolygon &dp)
  {
    if (std::abs(dp.zmax - level) <= kEps)
    {
      if (l2 > 1e29)
        return true;
      dp.zmax = l2;
    }
    if (std::abs(dp.zmin - level) <= kEps)
    {
      if (l1 < -1e29)
        return true;
      dp.zmin = l1;
    }
    return false;
  };
  chart.depare.erase(std::remove_if(chart.depare.begin(), chart.depare.end(), drop), chart.depare.end());
}
} // namespace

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
  widenHeldOutDepares(out.chart, level);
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

BracketDeviation directionalBracketedDeviation(const BracketDeviationInput &input)
{
  BracketDeviation out;
  if (input.from == nullptr || input.to == nullptr || input.shallow == nullptr || input.deep == nullptr ||
      input.quant == nullptr || input.to->empty())
  {
    return out;
  }
  const SegmentIndex toIdx = indexSegs(toWorld(*input.to, *input.quant));
  const SegmentIndex l1Idx = indexSegs(toWorld(*input.shallow, *input.quant));
  const SegmentIndex l2Idx = indexSegs(toWorld(*input.deep, *input.quant));
  DistAccum inside;
  DistAccum outside;
  for (const std::array<double, 2> &p : sampleWorld(*input.from, *input.quant, input.stepM))
  {
    const BracketGeom b = bracketAt(l1Idx, l2Idx, p);
    DistAccum &acc = insideBracket(b, p, input.reachM) ? inside : outside;
    acc.add(nearestDistance(toIdx, p), p);
  }
  out.bracketed = inside.finish();
  out.unbounded = outside.finish();
  return out;
}

namespace
{

struct CoverageAccum
{
  double lengthM = 0.0;
  double coveredM = 0.0;
};

void coverSegment(const Point &a, const Point &b, const CoverageMeasureInput &input, const SegmentIndex &constructed,
                  CoverageAccum &acc)
{
  const double ax = input.quant->toWorldX(a.x);
  const double ay = input.quant->toWorldY(a.y);
  const double bx = input.quant->toWorldX(b.x);
  const double by = input.quant->toWorldY(b.y);
  const double len = std::hypot(bx - ax, by - ay);
  if (len <= kEps)
  {
    return;
  }
  const int n = std::max(1, static_cast<int>(std::ceil(len / std::max(input.stepM, kEps))));
  const double weight = len / n;
  for (int k = 0; k < n; ++k)
  {
    const double t = (static_cast<double>(k) + 0.5) / n;
    const std::array<double, 2> p{ax + t * (bx - ax), ay + t * (by - ay)};
    acc.lengthM += weight;
    acc.coveredM += nearestDistance(constructed, p) <= input.radiusM ? weight : 0.0;
  }
}

} // namespace

std::vector<ComponentCoverage> coverageByReferenceComponent(const CoverageMeasureInput &input)
{
  std::vector<ComponentCoverage> out;
  if (input.referenceLines == nullptr || input.constructed == nullptr || input.quant == nullptr ||
      input.constructed->empty())
  {
    return out;
  }
  const SegmentIndex constructed = indexSegs(toWorld(*input.constructed, *input.quant));
  for (std::size_t li = 0; li < input.referenceLines->size(); ++li)
  {
    const ContourLine &line = (*input.referenceLines)[li];
    CoverageAccum acc;
    const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
    for (std::size_t k = 0; k < nseg; ++k)
    {
      coverSegment(line.pts[k], line.pts[(k + 1) % line.pts.size()], input, constructed, acc);
    }
    out.push_back(ComponentCoverage{static_cast<int>(li), acc.lengthM, acc.coveredM,
                                    acc.lengthM > 0.0 ? acc.coveredM / acc.lengthM : 0.0});
  }
  return out;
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
  const Quantizer quant = quantizerFromChart(heldChart);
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

// The canonical surface on the thinned chart: scheduler topology, with product tension heights unless a raw ablation
// kept as provenance for the bench result.
Stage4Mesh buildScheduledMesh(const SparseChart &heldChart, const StripBenchOptions &opts, StripBenchResult &res)
{
  CanonicalSurface surf = buildCanonicalSurface(heldChart, opts.schedulerParams);
  res.schedulerStats = surf.stats;
  const std::size_t orig = static_cast<std::size_t>(surf.originalNodeCount);
  // #200: relaxation inside the insertion loop means the scheduler's heights ARE the surface, so the
  // global solve is skipped exactly as in the product entry point.
  const bool rawControl = opts.densify == StripDensify::SchedulerTopology || opts.schedulerParams.coarseOnly ||
                          opts.schedulerParams.earsOnly || opts.schedulerParams.localRelax;
  const auto withC1 = [&opts](Stage4Mesh mesh)
  {
    if (opts.c1CloughTocher)
    {
      mesh.c1 = std::make_shared<C1Surface>(
          buildC1Surface(mesh.tin, C1SurfaceOptions{opts.c1Variant, opts.c1ExactOppositeCubic, opts.c1MicroPairFix,
                                                    opts.c1BridgeConstrained, opts.c1ExactHaloDepth}));
    }
    return mesh;
  };
  if (rawControl)
  {
    res.steinerNodes.assign(surf.input.nodes.begin() + static_cast<std::ptrdiff_t>(orig), surf.input.nodes.end());
    res.steinerDepth.assign(surf.input.depth.begin() + static_cast<std::ptrdiff_t>(orig), surf.input.depth.end());
    return withC1(canonicalMesh(heldChart, surf));
  }
  const Stage4Mesh base = buildMeshFromChart(heldChart);
  const TensionSurfaceResult heights =
      solveCanonicalProductHeights(surf, base.tin, heldChart, classifyChart(base.tin, heldChart), opts.tensionParams);
  res.steinerNodes.assign(heights.input.nodes.begin() + static_cast<std::ptrdiff_t>(orig), heights.input.nodes.end());
  res.steinerDepth.assign(heights.input.depth.begin() + static_cast<std::ptrdiff_t>(orig), heights.input.depth.end());
  return withC1(buildMeshFromCdtInput(heights.input, base.quant, heldChart));
}

Stage4Mesh buildTensionMesh(const SparseChart &heldChart, const TensionSurfaceParams &params, StripBenchResult &res)
{
  const Stage4Mesh base = buildMeshFromChart(heldChart);
  const CdtInput in = cdtInputFromChart(heldChart);
  const TensionSurfaceResult tr =
      buildTensionSurface(base.tin, in, heldChart, classifyChart(base.tin, heldChart), params);
  const std::size_t orig = in.nodes.size();
  res.steinerNodes.assign(tr.input.nodes.begin() + static_cast<std::ptrdiff_t>(orig), tr.input.nodes.end());
  res.steinerDepth.assign(tr.input.depth.begin() + static_cast<std::ptrdiff_t>(orig), tr.input.depth.end());
  return buildMeshFromCdtInput(tr.input, base.quant, heldChart);
}

Stage4Mesh buildStripMesh(const SparseChart &heldChart, const StripBenchOptions &opts, StripBenchResult &res)
{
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

// The thinned-chart surface. Naive: the production P1 mesh (#145 baseline, unchanged path).
// StripRefine (#146): strip-refined with profile-z Steiner points. StripRelax (#147): additionally
// relaxed toward interior soundings. Scheduler: the canonical product surface. Fills the stats and the
// final Steiner tail into `res`.
Stage4Mesh buildDensifiedMesh(const SparseChart &heldChart, const StripBenchOptions &opts, StripBenchResult &res)
{
  if (opts.densify == StripDensify::Naive)
  {
    return buildMeshFromChart(heldChart);
  }
  if (opts.densify == StripDensify::Scheduler || opts.densify == StripDensify::SchedulerTopology)
  {
    return buildScheduledMesh(heldChart, opts, res);
  }
  if (opts.densify == StripDensify::Tension)
  {
    return buildTensionMesh(heldChart, opts.tensionParams, res);
  }
  return buildStripMesh(heldChart, opts, res);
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

std::vector<Segment> reconstructSegments(const Stage4Mesh &mesh, double level, bool exactLevelEdges)
{
  if (mesh.c1 != nullptr)
  {
    return toSegments(contourLevelC1(mesh.tin, *mesh.c1, level));
  }
  return toSegments(exactLevelEdges ? contourLevelExactEdges(mesh.tin, level) : contourLevel(mesh.tin, level));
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
  if (opts.curvedSourceIsobaths || opts.curveChordControl)
  {
    // #231: the product flag acts on what the product would see, the chart without the hidden rung.
    CurveSourceStats st;
    CurveOptions co;
    co.chordControl = opts.curveChordControl;
    const std::shared_ptr<const SourceSpacing> source = buildSourceSpacing(held.chart);
    held.chart = curveSourceIsobaths(held.chart, &st, co);
    held.chart.sourceSpacing = source; // scale of the thinned chart as charted, not of the curves
    std::fprintf(stderr,
                 "curved_source_isobaths (EXPERIMENTAL #231, holdout chart): source isobath vertices=%d, added=%d\n",
                 st.sourceVertices, st.pointsAdded);
  }
  applyOracle(held.chart, opts, res);
  res.mesh.emplace(buildDensifiedMesh(held.chart, opts, res));
  res.reconstruction = reconstructSegments(*res.mesh, res.holdoutLevel, opts.exactLevelEdges);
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

std::uint64_t hashRefSample(const std::vector<std::array<double, 2>> &pts, double level, double stepM, double reachM)
{
  std::uint64_t h = kFnv1aOffset;
  fnv1aHashRounded(h, level);
  fnv1aHashRounded(h, stepM);
  fnv1aHashRounded(h, reachM);
  fnv1aHashInt64(h, static_cast<std::int64_t>(pts.size()));
  for (const std::array<double, 2> &p : pts)
  {
    fnv1aHashRounded(h, p[0]);
    fnv1aHashRounded(h, p[1]);
  }
  return h;
}

// No usable ladder: every sample is unbounded. Means and maxima are still honest, but they mix
// extrapolation with the strip and must never be quoted as a bracketed number.
void fillNoStrip(StripBenchResult &res, const std::vector<std::array<double, 2>> &reconPts,
                 const std::vector<std::array<double, 2>> &refPts, double stepM)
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
  res.refSampleCount = res.refUnbounded.n;
  res.refSampleHash = hashRefSample(refPts, res.holdoutLevel, stepM, res.bracketReachM);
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

double pickReach(const StripBenchOptions &opts, const std::vector<double> &widths)
{
  const double reach = opts.bracketReachM > 0.0 ? opts.bracketReachM : 2.0 * median(widths);
  return reach > 0.0 ? reach : -1.0; // -1: no width filter, but still project inside q1->q2
}

struct RefStripAccum
{
  DistAccum fb;
  DistAccum fu;
  std::vector<std::array<double, 2>> scored;
};

RefStripAccum accumulateRefStrip(const std::vector<std::array<double, 2>> &refPts, const BracketPopulation &refPop,
                                 const SegmentIndex &reconIdx, double reachM)
{
  RefStripAccum out;
  out.scored.reserve(refPts.size());
  for (std::size_t k = 0; k < refPts.size(); ++k)
  {
    const std::array<double, 2> &p = refPts[k];
    const bool in = insideBracket(refPop.geom[k], p, reachM);
    (in ? out.fb : out.fu).add(nearestDistance(reconIdx, p), p);
    if (in)
    {
      out.scored.push_back(p);
    }
  }
  return out;
}

void fillStrip(StripBenchResult &res, const BracketLines &lines, const SideSamples &pts,
               const BracketPopulation &refPop, double stepM)
{
  const SegmentIndex refIdx = indexSegs(toWorld(res.referenceSegments, res.mesh->quant));
  const SegmentIndex reconIdx = indexSegs(toWorld(res.reconstruction, res.mesh->quant));
  DistAccum rb, ru;
  for (const std::array<double, 2> &p : pts.recon)
  {
    (insideBracket(bracketAt(lines.l1, lines.l2, p), p, res.bracketReachM) ? rb : ru)
        .add(nearestDistance(refIdx, p), p);
  }
  const RefStripAccum refAcc = accumulateRefStrip(pts.ref, refPop, reconIdx, res.bracketReachM);
  res.reconBracketed = rb.finish();
  res.reconUnbounded = ru.finish();
  res.refBracketed = refAcc.fb.finish();
  res.refUnbounded = refAcc.fu.finish();
  res.refSampleCount = res.refBracketed.n;
  res.refSampleHash = hashRefSample(refAcc.scored, res.holdoutLevel, stepM, res.bracketReachM);
  pickWorst(res);
}

} // namespace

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
    fillNoStrip(res, pts.recon, pts.ref, opts.sampleStepM);
    return res;
  }
  const std::map<double, std::vector<WorldSeg>> ladder = worldLadder(res.fullChart, res.mesh->quant);
  const auto i1 = ladder.find(res.l1);
  const auto i2 = ladder.find(res.l2);
  if (i1 == ladder.end() || i2 == ladder.end() || i1->second.empty() || i2->second.empty())
  {
    res.haveStrip = false;
    fillNoStrip(res, pts.recon, pts.ref, opts.sampleStepM);
    return res;
  }
  const SegmentIndex l1Idx = indexSegs(i1->second);
  const SegmentIndex l2Idx = indexSegs(i2->second);
  const BracketLines lines{l1Idx, l2Idx};
  const BracketPopulation refPop = bracketPopulation(lines, pts.ref);
  res.bracketReachM = pickReach(opts, refPop.widths);
  fillStrip(res, lines, pts, refPop, opts.sampleStepM);
  return res;
}

StripBenchResult runCurvyBenchmark(const StripBenchOptions &opts)
{
  CurvyScene scene = buildCurvyScene();
  StripBenchOptions withLevel = opts;
  withLevel.holdoutLevel = scene.holdoutLevel;
  return runStripBenchmark(scene.chart, withLevel);
}

// ---- #157 worst-case probe: per-sample deviation records with situational features ----

namespace
{

constexpr double kBendHalfWindowM = 250.0; // arc half-window of the bend feature
constexpr double kCompNearRadiusM = 500.0; // planar radius of the component-count feature
constexpr double kPiProbe = 3.14159265358979323846;

// One bracketing-rung component in world metres with cumulative arc per vertex. `turn` holds the
// SIGNED turning angle (degrees) at every interior vertex; endpoints of an open line keep 0.
struct RungLine
{
  std::vector<std::array<double, 2>> pts;
  std::vector<double> arc;  // cumulative arc per vertex, arc[0] = 0
  std::vector<double> turn; // signed turning angle per vertex, degrees
  bool closed = false;
  double lengthM = 0.0; // full loop length for a closed line (incl. the closing segment)
  std::array<double, 2> mn{};
  std::array<double, 2> mx{};
};

// Id-aware nearest index over one rung: segment ordinal -> (line, segment position within the line).
struct RungIndex
{
  SegmentIndex idx;
  std::vector<RungLine> lines;
  std::vector<int> segLine;
  std::vector<int> segPos;
};

[[nodiscard]] double turnAtVertex(const std::vector<std::array<double, 2>> &pts, std::size_t i, std::size_t prev,
                                  std::size_t next)
{
  const double a1 = std::atan2(pts[i][1] - pts[prev][1], pts[i][0] - pts[prev][0]);
  const double a2 = std::atan2(pts[next][1] - pts[i][1], pts[next][0] - pts[i][0]);
  double d = a2 - a1;
  while (d > kPiProbe)
  {
    d -= 2.0 * kPiProbe;
  }
  while (d < -kPiProbe)
  {
    d += 2.0 * kPiProbe;
  }
  return d * 180.0 / kPiProbe;
}

// Signed turning per vertex; endpoints of an open line keep 0 (they have no two segments).
void fillVertexTurns(RungLine &line)
{
  const std::size_t n = line.pts.size();
  line.turn.assign(n, 0.0);
  for (std::size_t i = 0; i < n; ++i)
  {
    const bool interior = line.closed || (i > 0 && i + 1 < n);
    if (interior && n > 2)
    {
      line.turn[i] = turnAtVertex(line.pts, i, (i + n - 1) % n, (i + 1) % n);
    }
  }
}

[[nodiscard]] RungLine worldRungLine(const ContourLine &line, const Quantizer &quant)
{
  RungLine out;
  out.closed = line.closed;
  const std::size_t n = line.pts.size();
  out.pts.reserve(n);
  out.arc.assign(n, 0.0);
  out.mn = {std::numeric_limits<double>::max(), std::numeric_limits<double>::max()};
  out.mx = {std::numeric_limits<double>::lowest(), std::numeric_limits<double>::lowest()};
  for (std::size_t i = 0; i < n; ++i)
  {
    out.pts.push_back({quant.toWorldX(line.pts[i].x), quant.toWorldY(line.pts[i].y)});
    growBbox(out.mn, out.mx, out.pts.back());
    if (i > 0)
    {
      out.arc[i] = out.arc[i - 1] + std::hypot(out.pts[i][0] - out.pts[i - 1][0], out.pts[i][1] - out.pts[i - 1][1]);
    }
  }
  fillVertexTurns(out);
  out.lengthM = out.arc.empty() ? 0.0 : out.arc.back();
  if (out.closed && n > 1)
  {
    out.lengthM += std::hypot(out.pts[0][0] - out.pts[n - 1][0], out.pts[0][1] - out.pts[n - 1][1]);
  }
  return out;
}

// Index every segment of the rung's lines (closing segment of a ring included), recording the
// owning line and the in-line position per insertion ordinal for the id-aware nearest query.
void indexRungSegments(RungIndex &out)
{
  std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> segs;
  for (std::size_t li = 0; li < out.lines.size(); ++li)
  {
    const RungLine &rl = out.lines[li];
    const std::size_t nseg = rl.pts.size() - 1 + (rl.closed ? 1 : 0);
    for (std::size_t k = 0; k < nseg; ++k)
    {
      segs.push_back({rl.pts[k], rl.pts[(k + 1) % rl.pts.size()]});
      out.segLine.push_back(static_cast<int>(li));
      out.segPos.push_back(static_cast<int>(k));
    }
  }
  out.idx.build(segs);
}

[[nodiscard]] RungIndex buildRungIndex(const ContourGraph &graph, double level, const Quantizer &quant)
{
  RungIndex out;
  for (const ContourLine &line : graph.lines)
  {
    if (std::abs(line.level - level) <= kEps && line.pts.size() >= 2)
    {
      out.lines.push_back(worldRungLine(line, quant));
    }
  }
  indexRungSegments(out);
  return out;
}

// Arc position of the nearest point on segment `pos` of `line`, given the query point.
[[nodiscard]] double arcPositionOnLine(const RungLine &line, int pos, const std::array<double, 2> &p)
{
  const std::size_t i = static_cast<std::size_t>(pos);
  const std::array<double, 2> &a = line.pts[i];
  const std::array<double, 2> &b = line.pts[(i + 1) % line.pts.size()];
  const double ex = b[0] - a[0];
  const double ey = b[1] - a[1];
  const double len2 = ex * ex + ey * ey;
  double t = len2 > 0.0 ? ((p[0] - a[0]) * ex + (p[1] - a[1]) * ey) / len2 : 0.0;
  t = std::clamp(t, 0.0, 1.0);
  return line.arc[i] + t * std::sqrt(len2);
}

// Window bend statistics of the line's vertices inside the arc window [s-hw, s+hw]: `net` is the
// absolute value of the SIGNED turning sum (coherent heading change of a real bend; digitization
// wiggle cancels), `gross` the total absolute turning (small-scale contour roughness). A closed
// line wraps the window around the loop; an open line clamps at its endpoints.
struct WindowBend
{
  double netDeg = 0.0;
  double grossDeg = 0.0;
};

[[nodiscard]] WindowBend windowTurningDeg(const RungLine &line, double s, double hw)
{
  double signedSum = 0.0;
  double grossSum = 0.0;
  for (std::size_t i = 0; i < line.pts.size(); ++i)
  {
    if (line.turn[i] == 0.0)
    {
      continue;
    }
    double delta = line.arc[i] - s;
    if (line.closed && line.lengthM > kEps)
    {
      delta -= line.lengthM * std::floor(delta / line.lengthM + 0.5);
    }
    if (std::fabs(delta) <= hw)
    {
      signedSum += line.turn[i];
      grossSum += std::fabs(line.turn[i]);
    }
  }
  return WindowBend{std::fabs(signedSum), grossSum};
}

// Arc distance along the line to the nearer endpoint; -1 for a closed loop (no endpoint exists).
[[nodiscard]] double endArcDist(const RungLine &line, double s)
{
  if (line.closed)
  {
    return -1.0;
  }
  return std::min(s, std::max(0.0, line.lengthM - s));
}

// Planar distance from p to the nearest segment of the line (closing segment included).
[[nodiscard]] double lineMinDist(const RungLine &line, const std::array<double, 2> &p)
{
  double best = std::numeric_limits<double>::max();
  const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
  for (std::size_t k = 0; k < nseg; ++k)
  {
    const std::array<double, 2> &a = line.pts[k];
    const std::array<double, 2> &b = line.pts[(k + 1) % line.pts.size()];
    const double ex = b[0] - a[0];
    const double ey = b[1] - a[1];
    const double len2 = ex * ex + ey * ey;
    double t = len2 > 0.0 ? ((p[0] - a[0]) * ex + (p[1] - a[1]) * ey) / len2 : 0.0;
    t = std::clamp(t, 0.0, 1.0);
    const double dx = a[0] + t * ex - p[0];
    const double dy = a[1] + t * ey - p[1];
    best = std::min(best, dx * dx + dy * dy);
  }
  return std::sqrt(best);
}

[[nodiscard]] double bboxDist(const RungLine &line, const std::array<double, 2> &p)
{
  const double dx = p[0] < line.mn[0] ? line.mn[0] - p[0] : (p[0] > line.mx[0] ? p[0] - line.mx[0] : 0.0);
  const double dy = p[1] < line.mn[1] ? line.mn[1] - p[1] : (p[1] > line.mx[1] ? p[1] - line.mx[1] : 0.0);
  return std::hypot(dx, dy);
}

// Cartographic soundings morphologically inside the strip (no width cap: the bracket-reach filter is
// a measurement population cut, not a property of the seabed), in world metres.
[[nodiscard]] std::vector<std::array<double, 2>> stripSoundingPoints(const SparseChart &chart, const SegmentIndex &l1,
                                                                     const SegmentIndex &l2, const Quantizer &quant)
{
  std::vector<std::array<double, 2>> out;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role != SoundingRole::Cartographic)
    {
      continue;
    }
    const std::array<double, 2> p{quant.toWorldX(s.pos.x), quant.toWorldY(s.pos.y)};
    const BracketGeom b = bracketAt(l1, l2, p);
    if (insideBracket(b, p, -1.0))
    {
      out.push_back(p);
    }
  }
  return out;
}

[[nodiscard]] double soundingDist(const std::vector<std::array<double, 2>> &soundings, const std::array<double, 2> &p)
{
  double best = std::numeric_limits<double>::max();
  for (const std::array<double, 2> &s : soundings)
  {
    best = std::min(best, std::hypot(s[0] - p[0], s[1] - p[1]));
  }
  return best;
}

// Reference segments indexed through the same rung machinery so the nearest-hit ordinal maps back
// to the reference component it belongs to (dir-0 refComp). `compOfLine` keeps the ORIGINAL
// referenceLines index per kept line — degenerate one-point lines are skipped here exactly as in
// referenceSamples, but the component annotation stays the reference's own numbering.
struct RefIndex
{
  RungIndex rung;
  std::vector<int> compOfLine;
};

[[nodiscard]] RefIndex buildRefIndex(const std::vector<ContourLine> &lines, const Quantizer &quant)
{
  RefIndex out;
  for (std::size_t li = 0; li < lines.size(); ++li)
  {
    if (lines[li].pts.size() >= 2)
    {
      out.rung.lines.push_back(worldRungLine(lines[li], quant));
      out.compOfLine.push_back(static_cast<int>(li));
    }
  }
  indexRungSegments(out.rung);
  return out;
}

// Reference-line samples at the bench's spacing rule, annotated with their component (dir-1 rows).
struct CompSample
{
  std::array<double, 2> p;
  int comp = -1;
};

void appendCompSamples(std::vector<CompSample> &out, const ContourLine &line, int comp, const Quantizer &quant,
                       double stepM)
{
  const std::size_t nseg = line.pts.size() - 1 + (line.closed ? 1 : 0);
  for (std::size_t k = 0; k < nseg; ++k)
  {
    const Point &pa = line.pts[k];
    const Point &pb = line.pts[(k + 1) % line.pts.size()];
    const double ax = quant.toWorldX(pa.x);
    const double ay = quant.toWorldY(pa.y);
    const double len = std::hypot(quant.toWorldX(pb.x) - ax, quant.toWorldY(pb.y) - ay);
    const int n = std::max(1, static_cast<int>(std::ceil(len / std::max(stepM, 1.0e-6))));
    for (int j = 0; j <= n; ++j)
    {
      const double t = static_cast<double>(j) / n;
      out.push_back(CompSample{{ax + t * (quant.toWorldX(pb.x) - ax), ay + t * (quant.toWorldY(pb.y) - ay)}, comp});
    }
  }
}

[[nodiscard]] std::vector<CompSample> referenceSamples(const std::vector<ContourLine> &lines, const Quantizer &quant,
                                                       double stepM)
{
  std::vector<CompSample> out;
  for (std::size_t li = 0; li < lines.size(); ++li)
  {
    if (lines[li].pts.size() >= 2)
    {
      appendCompSamples(out, lines[li], static_cast<int>(li), quant, stepM);
    }
  }
  return out;
}

// Everything precomputed once for the per-sample feature fill.
struct ProbeGeo
{
  RungIndex shallow;
  RungIndex deep;
  SegmentIndex reconIdx;
  RefIndex ref;
  std::vector<std::array<double, 2>> soundings;
  double reachM = -1.0;
};

struct NearestRungHit
{
  BracketGeom geom;
  std::size_t shallowSeg = 0;
  std::size_t deepSeg = 0;
};

[[nodiscard]] NearestRungHit hitAt(const ProbeGeo &geo, const std::array<double, 2> &p)
{
  NearestRungHit hit;
  hit.geom.have = geo.shallow.idx.nearestWithId(p, hit.geom.q1, hit.shallowSeg) &&
                  geo.deep.idx.nearestWithId(p, hit.geom.q2, hit.deepSeg);
  if (hit.geom.have)
  {
    hit.geom.d1 = std::hypot(hit.geom.q1[0] - p[0], hit.geom.q1[1] - p[1]);
    hit.geom.d2 = std::hypot(hit.geom.q2[0] - p[0], hit.geom.q2[1] - p[1]);
  }
  return hit;
}

// Deviation-vector decomposition along the local strip frame: cross = shallow→deep direction of the
// bracket (positive deep-ward), along = its perpendicular. Degenerate width zeroes both.
void stripComponents(StripProbeSample &s, const BracketGeom &b, const std::array<double, 2> &nearestOpp)
{
  const double w = bracketWidth(b);
  if (w <= kEps)
  {
    return;
  }
  const double ux = (b.q2[0] - b.q1[0]) / w;
  const double uy = (b.q2[1] - b.q1[1]) / w;
  const double vx = nearestOpp[0] - s.x;
  const double vy = nearestOpp[1] - s.y;
  s.crossM = vx * ux + vy * uy;
  s.alongM = -vx * uy + vy * ux;
}

// Bend/end features of the nearest bracketing contour: the nearer rung owns the sample locally.
void bendFeatures(StripProbeSample &s, const ProbeGeo &geo, const NearestRungHit &hit, const std::array<double, 2> &p)
{
  const bool useShallow = hit.geom.d1 <= hit.geom.d2;
  const RungIndex &rung = useShallow ? geo.shallow : geo.deep;
  const std::size_t seg = useShallow ? hit.shallowSeg : hit.deepSeg;
  const RungLine &line = rung.lines[static_cast<std::size_t>(rung.segLine[seg])];
  const double arcPos = arcPositionOnLine(line, rung.segPos[seg], p);
  const WindowBend wb = windowTurningDeg(line, arcPos, kBendHalfWindowM);
  s.bendDeg = wb.netDeg;
  s.wigDeg = wb.grossDeg;
  s.endDistM = endArcDist(line, arcPos);
}

// Branching of the strip at the sample: distinct components of each rung near the sample's OWN hit
// point on that rung. Centering on the hit (not the sample) keeps the measure independent of the
// strip width: an unbranched strip scores 1/1 however wide it is, a split rung scores >=2.
void branchFeatures(StripProbeSample &s, const ProbeGeo &geo, const NearestRungHit &hit)
{
  for (const RungLine &line : geo.shallow.lines)
  {
    if (bboxDist(line, hit.geom.q1) <= kCompNearRadiusM && lineMinDist(line, hit.geom.q1) <= kCompNearRadiusM)
    {
      ++s.branchShallow;
    }
  }
  for (const RungLine &line : geo.deep.lines)
  {
    if (bboxDist(line, hit.geom.q2) <= kCompNearRadiusM && lineMinDist(line, hit.geom.q2) <= kCompNearRadiusM)
    {
      ++s.branchDeep;
    }
  }
}

[[nodiscard]] StripProbeSample probeOne(const ProbeGeo &geo, const std::array<double, 2> &p, int direction, int ownComp)
{
  StripProbeSample s;
  s.direction = direction;
  s.x = p[0];
  s.y = p[1];
  const NearestRungHit hit = hitAt(geo, p);
  s.bracketed = insideBracket(hit.geom, p, geo.reachM);
  const SegmentIndex &opp = direction == 0 ? geo.ref.rung.idx : geo.reconIdx;
  std::array<double, 2> q{};
  std::size_t oppSeg = 0;
  if (!opp.nearestWithId(p, q, oppSeg))
  {
    return s;
  }
  s.devM = std::hypot(q[0] - p[0], q[1] - p[1]);
  s.sndDistM = soundingDist(geo.soundings, p);
  if (!hit.geom.have)
  {
    return s;
  }
  s.widthM = bracketWidth(hit.geom);
  const double dsum = hit.geom.d1 + hit.geom.d2;
  s.u = dsum > kEps ? hit.geom.d1 / dsum : 0.0;
  s.refComp = direction == 1 ? ownComp : geo.ref.compOfLine[static_cast<std::size_t>(geo.ref.rung.segLine[oppSeg])];
  stripComponents(s, hit.geom, q);
  bendFeatures(s, geo, hit, p);
  branchFeatures(s, geo, hit);
  return s;
}

} // namespace

std::vector<StripProbeSample> probeStripSamples(const StripBenchResult &bench, double stepM)
{
  std::vector<StripProbeSample> out;
  if (!bench.mesh.has_value() || !bench.haveStrip || bench.reconstruction.empty())
  {
    return out;
  }
  const Quantizer &quant = bench.mesh->quant;
  const ContourGraph graph = buildContourGraph(bench.fullChart);
  ProbeGeo geo;
  geo.shallow = buildRungIndex(graph, bench.l1, quant);
  geo.deep = buildRungIndex(graph, bench.l2, quant);
  geo.reconIdx = indexSegs(toWorld(bench.reconstruction, quant));
  geo.ref = buildRefIndex(bench.referenceLines, quant);
  geo.soundings = stripSoundingPoints(bench.fullChart, geo.shallow.idx, geo.deep.idx, quant);
  geo.reachM = bench.bracketReachM;
  for (const std::array<double, 2> &p : sampleWorld(bench.reconstruction, quant, stepM))
  {
    out.push_back(probeOne(geo, p, 0, -1));
  }
  for (const CompSample &cs : referenceSamples(bench.referenceLines, quant, stepM))
  {
    out.push_back(probeOne(geo, cs.p, 1, cs.comp));
  }
  return out;
}

} // namespace leadline
