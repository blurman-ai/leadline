// BED_DENSIFY_LAB (#139 rung L1): the offensive move — give the TIN nodes ON the dredged bed so its
// faces stop spanning the cut, then re-score the whole v2 field per category. L0 (tools/bridge_audit)
// measured that the ~700 m x 80 m cut is sampled by exactly 7 TIN nodes (the fairway axis soundings,
// ~100 m apart, all ON the axis) — so the bed reads too shallow channel-wide, not just at the mouth.
//
// PLACEMENT IS AN ORACLE HERE, BY DESIGN: this rung uses the fixture's analytic axis
// (verifChannelAxisX) to answer "if the axis were recovered perfectly, is the DoD even reachable?"
// — the cheap kill test before investing in chart-only axis recovery (rung L2 does that and measures
// the gap). The DEPTH is NOT an oracle: z is interpolated along the axis from the chart's own bed
// soundings (§3.2), constant-extrapolated past the last one, so the z rule is already chart-only.
//
// Lab only (§6): production stage4/densify is untouched; nothing here writes a surface. Originals are
// only APPENDED to (alignedChartInput + new nodes), never moved — the consistency block asserts it.
// NUMBERS ONLY: the agent forms the verdict (canon #100). Deterministic; no plot.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "geomorph/feature_label.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/hormann_profile.h"
#include "seabed_verif.h"
#include "stage4.h"
#include "validate/lab_scene.h"
#include "validate/point_probe.h"
#include "validate/scoreboard.h"
#include "validate/upscale_audit.h"

using namespace leadline;

namespace
{

struct Args
{
  double spacingM = 25.0;
  int stride = 1;
  int cross = 0;      // offsets per side across the bed (0 = axis line only, the pure §3.2 thalweg rule)
  bool case1 = false; // also score the #123 Case1 composite: does a z-rule close what insertion leaves?
};

Args parseArgs(int argc, char **argv)
{
  Args a;
  int pos = 0;
  for (int i = 2; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--cross" && i + 1 < argc)
    {
      a.cross = std::atoi(argv[++i]);
    }
    else if (arg == "--case1")
    {
      a.case1 = true;
    }
    else if (pos++ == 0)
    {
      a.spacingM = std::atof(arg.c_str());
    }
    else
    {
      a.stride = std::max(1, std::atoi(arg.c_str()));
    }
  }
  return a;
}

bool onBed(GeoCat c) { return c == GeoCat::Flat || c == GeoCat::ThalwegAxis; }

// The chart's own evidence for the bed LEVEL: every TIN node that sits on the dredged bed — on v2
// these are the fairway axis soundings a real chart carries the same way (§3.2). Sorted by y so the
// z rule below can interpolate along the axis.
std::vector<std::pair<double, double>> bedSoundings(const Stage4Mesh &mesh, const NodeCategorizer &cat)
{
  std::vector<std::pair<double, double>> out; // (y, depth)
  const std::vector<Point> &vs = mesh.tin.ct.mesh.vertices;
  for (std::size_t v = 0; v < vs.size(); ++v)
  {
    const double wx = mesh.quant.toWorldX(vs[v].x);
    const double wy = mesh.quant.toWorldY(vs[v].y);
    if (onBed(cat(wx, wy)))
    {
      out.emplace_back(wy, mesh.tin.depth[v]);
    }
  }
  std::sort(out.begin(), out.end());
  return out;
}

// z at axis position y: linear between the two bracketing bed soundings, constant beyond the ends
// (a dredged channel carries ONE maintained depth — S-57 DRGARE/DRVAL semantics, §3.2). Endpoint-
// anchored, never extrapolated to a NEW level: the thalweg is built on the flat, memory
// [[thalweg-on-flat-no-crossing]].
double zAlongAxis(const std::vector<std::pair<double, double>> &snd, double y)
{
  if (snd.empty())
  {
    return 0.0;
  }
  if (y <= snd.front().first)
  {
    return snd.front().second;
  }
  if (y >= snd.back().first)
  {
    return snd.back().second;
  }
  for (std::size_t i = 1; i < snd.size(); ++i)
  {
    if (y <= snd[i].first)
    {
      const double t = (y - snd[i - 1].first) / (snd[i].first - snd[i - 1].first);
      return snd[i - 1].second + t * (snd[i].second - snd[i - 1].second);
    }
  }
  return snd.back().second;
}

// Unit normal to the axis at y (the axis is x(y), so the tangent is (dx/dy, 1)); the channel curves
// enough (dx/dy up to ~0.66) that offsetting in x alone would misplace the bed edge.
std::pair<double, double> axisNormal(const VerifSeabedParams &p, double y)
{
  constexpr double kEps = 0.5;
  const double dxdy = (verifChannelAxisX(p, y + kEps) - verifChannelAxisX(p, y - kEps)) / (2.0 * kEps);
  const double len = std::sqrt(1.0 + dxdy * dxdy);
  return {1.0 / len, -dxdy / len};
}

// One station's across-axis offsets in metres: the axis itself, plus `cross` samples per side evenly
// spaced inside the bed half-width. cross=0 is the pure §3.2 thalweg line.
std::vector<double> crossOffsets(const VerifSeabedParams &p, int cross)
{
  std::vector<double> offs{0.0};
  for (int k = 1; k <= cross; ++k)
  {
    const double d = p.bedHalfWidth * static_cast<double>(k) / static_cast<double>(cross);
    offs.push_back(d);
    offs.push_back(-d);
  }
  return offs;
}

// Candidate insertion points, `spacing` metres apart in y along the axis (times the across-axis
// offsets), kept only where the dredged cut is the ACTIVE feature (the categorizer's own bed
// predicate) and where pickAtWorld accepts the point: strictly inside a face, not a duplicate node,
// never on a constrained edge (§6).
std::vector<Point> axisPicks(const Stage4Mesh &mesh, const VerifSeabedParams &p, const NodeCategorizer &cat,
                             const Args &a)
{
  std::vector<Point> pts;
  std::map<std::pair<std::int64_t, std::int64_t>, bool> seen;
  const std::vector<double> offs = crossOffsets(p, a.cross);
  const double yMax = 900.0; // past the escarpment the cut no longer wins the max; the cat filter stops us
  for (double y = p.coastY + a.spacingM; y < yMax; y += a.spacingM)
  {
    const std::pair<double, double> n = axisNormal(p, y);
    for (const double d : offs)
    {
      const double x = verifChannelAxisX(p, y) + d * n.first;
      const double yy = y + d * n.second;
      const PointPick pick = onBed(cat(x, yy)) ? pickAtWorld(mesh, x, yy) : PointPick{};
      if (pick.face >= 0 && !seen[{pick.q.x, pick.q.y}])
      {
        seen[{pick.q.x, pick.q.y}] = true;
        pts.push_back(pick.q);
      }
    }
  }
  return pts;
}

Stage4Mesh insertBatch(const Stage4Mesh &mesh, const std::vector<Point> &pts, const std::vector<double> &z)
{
  CdtInput in = alignedChartInput(mesh);
  for (std::size_t i = 0; i < pts.size(); ++i)
  {
    in.nodes.push_back(pts[i]);
    in.depth.push_back(z[i]);
    in.wallNode.push_back(false);
  }
  return buildMeshFromCdtInput(std::move(in), mesh.quant, mesh.chart);
}

// BRIEF §7 consistency: every ORIGINAL node must survive the rebuild at bit-identical depth. The
// insertion only appends, so a mismatch here is a hard defect, not a tolerance question.
void printConsistency(const Stage4Mesh &before, const Stage4Mesh &after)
{
  std::map<std::pair<std::int64_t, std::int64_t>, double> was;
  for (std::size_t v = 0; v < before.tin.ct.mesh.vertices.size(); ++v)
  {
    const Point &q = before.tin.ct.mesh.vertices[v];
    was[{q.x, q.y}] = before.tin.depth[v];
  }
  int matched = 0;
  int missing = 0;
  int moved = 0;
  for (std::size_t v = 0; v < after.tin.ct.mesh.vertices.size(); ++v)
  {
    const Point &q = after.tin.ct.mesh.vertices[v];
    const auto it = was.find({q.x, q.y});
    if (it != was.end())
    {
      ++matched;
      moved += it->second == after.tin.depth[v] ? 0 : 1;
    }
  }
  missing = static_cast<int>(was.size()) - matched;
  std::printf("C origNodes=%zu matched=%d missing=%d depthChanged=%d\n", was.size(), matched, missing, moved);
}

double catMean(const ScoreboardGrid &g, int c, int est)
{
  const CatEstStat &s = g[static_cast<std::size_t>(c)][static_cast<std::size_t>(est)];
  return s.n > 0 ? s.sumAbs / s.n : 0.0;
}

void printBoardRow(int c, const ScoreboardGrid &before, const ScoreboardGrid &after, bool case1)
{
  const CatEstStat &b = before[static_cast<std::size_t>(c)][0];
  const CatEstStat &a = after[static_cast<std::size_t>(c)][0];
  const double mb = catMean(before, c, 0);
  const double ma = catMean(after, c, 0);
  std::printf("R %-10s %7d  %7.3f -> %7.3f  %+7.3f | worst %+6.2f -> %+6.2f | bv %d -> %d",
              geoCatName(static_cast<GeoCat>(c)), a.n, mb, ma, ma - mb, b.worstEst - b.worstTruth,
              a.worstEst - a.worstTruth, b.bracketViol, a.bracketViol);
  if (case1)
  {
    const int col = static_cast<int>(EstCol::Case1);
    std::printf(" | case1 %7.3f -> %7.3f bv %d", catMean(before, c, col), catMean(after, c, col),
                after[static_cast<std::size_t>(c)][static_cast<std::size_t>(col)].bracketViol);
  }
  std::printf("\n");
}

// Does the PRODUCTION classifier see the channel BEFORE vs AFTER the bed is put into the TIN (#139
// L2, author 2026-07-18)? A shape-based classifier cannot label a feature the mesh does not contain,
// so this pair tells apart "the classifier is broken" from "its input has no channel in it yet".
void printClassifierChannelRow(const Stage4Mesh &before, const Stage4Mesh &after, const NodeCategorizer &cat)
{
  const ClassifierConfusion b = classifierConfusion(before, cat);
  const ClassifierConfusion a = classifierConfusion(after, cat);
  const std::size_t ch = static_cast<std::size_t>(BathyFeature::Channel);
  std::printf("=== classifier 'Channel' label by analytic category (Z category before -> after) ===\n");
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    const std::size_t ci = static_cast<std::size_t>(c);
    if (b[ch][ci] > 0 || a[ch][ci] > 0)
    {
      std::printf("Z %-10s %5d -> %5d\n", geoCatName(static_cast<GeoCat>(c)), b[ch][ci], a[ch][ci]);
    }
  }
}

ScoreboardGrid scoreNaive(LabScene &sc, const WallField &wf, const LevelLines &ll, const ScoreboardSpec &spec)
{
  const ScoreCtx ctx{sc, wf, ll};
  return scoreboardAudit(ctx, spec);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2 || std::string(argv[1]) != "v2")
  {
    std::fprintf(stderr, "usage: %s v2 [axisSpacingM] [stride]   (L1 oracle placement: analytic axis)\n", argv[0]);
    return 2;
  }
  const Args a = parseArgs(argc, argv);
  LabScene sc = buildLabScene("v2");
  const VerifSeabedParams p;
  const NodeCategorizer cat = [p](double wx, double wy) { return categorizeV2Node(p, wx, wy); };

  ScoreboardSpec spec;
  spec.stride = a.stride;
  spec.methods = {true, false, false, false, false, a.case1}; // naive: the TIN itself IS the product move
  spec.categorize = cat;

  const std::vector<std::pair<double, double>> snd = bedSoundings(sc.mesh, cat);
  const std::vector<Point> pts = axisPicks(sc.mesh, p, cat, a);
  std::vector<double> z;
  z.reserve(pts.size());
  for (const Point &q : pts)
  {
    z.push_back(zAlongAxis(snd, sc.mesh.quant.toWorldY(q.y)));
  }
  std::printf("=== bed_densify_lab: scene=v2 spacing=%.1fm cross=%d stride=%d bedSoundings=%zu inserted=%zu ===\n",
              a.spacingM, a.cross, a.stride, snd.size(), pts.size());

  const WallField wfB = buildWallField(sc.mesh.dcel, sc.mesh.tin);
  const LevelLines ll = buildLevelLines(sc.mesh.chart);
  const ScoreboardGrid before = scoreNaive(sc, wfB, ll, spec);

  LabScene after{insertBatch(sc.mesh, pts, z), sc.truth};
  printConsistency(sc.mesh, after.mesh);
  printClassifierChannelRow(sc.mesh, after.mesh, cat);
  const WallField wfA = buildWallField(after.mesh.dcel, after.mesh.tin);
  const ScoreboardGrid post = scoreNaive(after, wfA, ll, spec);

  std::printf("=== naive mean|err| before -> after (R category n before after delta | worst | bracketViol) ===\n");
  for (int c = 0; c < kGeoCatCount; ++c)
  {
    printBoardRow(c, before, post, a.case1);
  }
  return 0;
}
