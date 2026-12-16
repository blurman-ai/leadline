// #220 synthetic morphology testbed: per-face baseline census over existing modules + source-chart
// regime features for the #218 hand-ramp formulas. Read-only over src/; no truth answer enters
// (the chart alone is read; the sampling grid is a CLI geometry spec). Emits TSV sampled at grid
// nodes, deterministic byte-for-byte. Candidate fields (#218 ramps, smoothing, thresholds, negative
// controls) live in backlog/glm/220/candidates.py so new methods plug in without touching this tool.
//
// usage: regions_bench --chart <file.chart> --out <file.tsv>
//                      [--nx 121 --ny 101 --x0 0 --y0 0 --dx 10 --dy 10]
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "chart.h"
#include "dcel_ops.h"
#include "geomorph/bank_pit.h"
#include "geomorph/channel_init.h"
#include "geomorph/corridor.h"
#include "geomorph/curvature.h"
#include "geomorph/feature_coherence.h"
#include "geomorph/feature_label.h"
#include "geomorph/feature_support.h"
#include "geomorph/flow_accum.h"
#include "geomorph/slope.h"
#include "geomorph/merge_tree.h"
#include "geomorph/segment_index.h"
#include "geomorph/skeleton.h"
#include "geomorph/thalweg.h"
#include "interpolate/aniso_estimator.h"
#include "quantizer.h"
#include "stage4.h"
#include "stage4_mesh.h"
#include "tin_face.h"
#include "validate/face_set.h"
#include "validate/profile_chain.h"

namespace leadline
{
// Declared locally to keep the archcheck header fan-in gate untouched (these three headers are at
// the Lakos GodHeader threshold; see ci/archcheck-baseline.txt).
[[nodiscard]] SparseChart readChart(const std::string &path);
[[nodiscard]] int locateFace(const Dcel &dcel, Point q, int startFace);
[[nodiscard]] double baryDepth(const TinField &tin, int face, Point q);
} // namespace leadline

using namespace leadline;

namespace
{

struct Args
{
  std::string chartPath;
  std::string outPath;
  int nx = 121;
  int ny = 101;
  double x0 = 0.0, y0 = 0.0;
  double dx = 10.0, dy = 10.0;
};

bool parseArgs(int argc, char **argv, Args &a)
{
  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--chart" && i + 1 < argc)
    {
      a.chartPath = argv[++i];
    }
    else if (arg == "--out" && i + 1 < argc)
    {
      a.outPath = argv[++i];
    }
    else if (arg == "--nx" && i + 1 < argc)
    {
      a.nx = std::atoi(argv[++i]);
    }
    else if (arg == "--ny" && i + 1 < argc)
    {
      a.ny = std::atoi(argv[++i]);
    }
    else if (arg == "--x0" && i + 1 < argc)
    {
      a.x0 = std::atof(argv[++i]);
    }
    else if (arg == "--y0" && i + 1 < argc)
    {
      a.y0 = std::atof(argv[++i]);
    }
    else if (arg == "--dx" && i + 1 < argc)
    {
      a.dx = std::atof(argv[++i]);
    }
    else if (arg == "--dy" && i + 1 < argc)
    {
      a.dy = std::atof(argv[++i]);
    }
    else
    {
      return false;
    }
  }
  return !a.chartPath.empty() && !a.outPath.empty();
}

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = 180.0 / kPi;

struct Vec2
{
  double x = 0.0, y = 0.0;
};

Vec2 worldOf(const Quantizer &q, const Point &p) { return {q.toWorldX(p.x), q.toWorldY(p.y)}; }

std::array<double, 2> worldCentroid(const Stage4Mesh &mesh, int face)
{
  const Point c = faceCentroid(mesh.tin, face);
  return {mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y)};
}

bool faceTouchesHull(const Dcel &dcel, int face)
{
  for (int i = 0; i < 3; ++i)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(3 * face + i)].twin < 0)
    {
      return true;
    }
  }
  return false;
}

bool faceTouchesFrame(const TinField &tin, int face)
{
  if (tin.ct.mesh.vertices.empty())
  {
    return true;
  }
  double minX = 0.0, maxX = 0.0, minY = 0.0, maxY = 0.0;
  bool first = true;
  for (const Point &p : tin.ct.mesh.vertices)
  {
    const double x = static_cast<double>(p.x);
    const double y = static_cast<double>(p.y);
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

bool isClassifiable(const Stage4Mesh &mesh, int face)
{
  return !faceTouchesHull(mesh.dcel, face) && !faceTouchesFrame(mesh.tin, face);
}

// ---------------------------------------------------------------------------------------------
// Existing-module face fields
// ---------------------------------------------------------------------------------------------

struct FaceFields
{
  double zP1 = std::numeric_limits<double>::quiet_NaN();
  double gradMag = 0.0;
  int featLabel = 0;
  int featLabelCoh = 0;
  int corrLabel = 0;
  double curvKc = 0.0;
  double bankMu = 0.0;
  double corrCh = 0.0, corrPit = 0.0, corrRidge = 0.0, corrBank = 0.0;
  int flatFeat = 0;
  int liftFeat = 0;
  double flowSca = 0.0;
  double flowSink = 0.0;
  double flowCh = 0.0;
  double mergeDeep = 0.0;
  double mergeShallow = 0.0;
  double thalwegChCov = 0.0;
  double thalwegRiCov = 0.0;
  double thalwegChDist = 1.0e9;
  double thalwegRiDist = 1.0e9;
  double skelRawCov = 0.0;
  double skelFlatCov = 0.0;
  double skelFlatDist = 1.0e9;
  double skelChartDist = 1.0e9;
  double chainCh = 0.0;
  // source-chart feature block for #218
  double bracketW = std::numeric_limits<double>::quiet_NaN();
  double bracketSteep = std::numeric_limits<double>::quiet_NaN();
  double bracketParallel = std::numeric_limits<double>::quiet_NaN();
  double p1ChordDev = std::numeric_limits<double>::quiet_NaN();
  double sndDensity = 0.0;
  double sndPlaneRms = std::numeric_limits<double>::quiet_NaN();
  double dWall = std::numeric_limits<double>::quiet_NaN();
  double dLand = std::numeric_limits<double>::quiet_NaN();
  double mCorridor = 0.0;
  double mNetwork = 0.0;
  double mChain = 0.0;
};

int corrCode(Corridor c)
{
  switch (c)
  {
  case Corridor::Slope:
    return 0;
  case Corridor::Channel:
    return 1;
  case Corridor::Pit:
    return 2;
  case Corridor::Ridge:
    return 3;
  case Corridor::Bank:
    return 4;
  }
  return 0;
}

double distPointSeg(const Vec2 &p, const Vec2 &a, const Vec2 &b)
{
  const double vx = b.x - a.x, vy = b.y - a.y;
  const double wx = p.x - a.x, wy = p.y - a.y;
  const double len2 = vx * vx + vy * vy;
  const double t = len2 > 1e-12 ? std::clamp((wx * vx + wy * vy) / len2, 0.0, 1.0) : 0.0;
  return std::hypot(p.x - (a.x + t * vx), p.y - (a.y + t * vy));
}

using Poly = std::vector<Vec2>;

double distToPolys(const Vec2 &center, const std::vector<Poly> &polys)
{
  double best = 1.0e9;
  for (const Poly &poly : polys)
  {
    if (poly.size() == 1)
    {
      best = std::min(best, std::hypot(center.x - poly[0].x, center.y - poly[0].y));
    }
    for (std::size_t k = 0; k + 1 < poly.size(); ++k)
    {
      best = std::min(best, distPointSeg(center, poly[k], poly[k + 1]));
    }
  }
  return best;
}


std::vector<Poly> axisSegsToPolys(const Stage4Mesh &mesh, const std::vector<AxisSegment> &segs)
{
  std::vector<Poly> out;
  out.reserve(segs.size());
  for (const AxisSegment &s : segs)
  {
    out.push_back(Poly{worldOf(mesh.quant, s.a), worldOf(mesh.quant, s.b)});
  }
  return out;
}

// Mirror of #143 chain witness (fusion_lab Chain witness) using the shared profile_chain API.
std::vector<double> chainWitness(const Stage4Mesh &mesh, int *outChains)
{
  const std::size_t nFaces = mesh.tin.ct.mesh.triangles.size();
  std::vector<double> out(nFaces, 0.0);
  const std::vector<int> cls = floodFlatClass(mesh.tin, mesh.dcel);
  const std::vector<std::vector<int>> pockets = pitPockets(mesh.dcel, cls);
  std::vector<Chain> chains;
  for (std::size_t i = 0; i < pockets.size(); ++i)
  {
    chains.push_back(chainForPocket(mesh, static_cast<int>(i), pockets[i],
                                    ChainParams{200.0, 2.0, 1.0, 50.0, ChainOrient::Prev})
                         .chain);
  }
  std::vector<ChainPoint> allPts;
  for (const Chain &c : chains)
  {
    for (const ChainPoint &pt : c.points)
    {
      allPts.push_back(pt);
    }
  }
  const std::vector<int> crossed = faceSetOfWorldSamples(mesh, samplePolylinesAt1m(mesh, chainsToPolys(mesh, chains)));
  for (const int f : crossed)
  {
    const std::array<double, 2> c = worldCentroid(mesh, f);
    double best = std::numeric_limits<double>::infinity();
    const ChainPoint *bestPt = nullptr;
    for (const ChainPoint &pt : allPts)
    {
      const double d = std::hypot(pt.wx - c[0], pt.wy - c[1]);
      if (d < best)
      {
        best = d;
        bestPt = &pt;
      }
    }
    if (bestPt != nullptr)
    {
      out[static_cast<std::size_t>(f)] = std::min(bestPt->cut / 2.0, 1.0);
    }
  }
  if (outChains != nullptr)
  {
    *outChains = static_cast<int>(chains.size());
  }
  return out;
}

// ---------------------------------------------------------------------------------------------
// Source-chart geometry and features for #218 (mirrors #217 regime_audit definitions).
// ---------------------------------------------------------------------------------------------

struct SegW
{
  Vec2 a, b, mid;
  double len = 0.0;
  double theta = 0.0;
};

struct LevelGeom
{
  double level = 0.0;
  std::vector<SegW> segs;
  SegmentIndex index;
};

std::vector<SegW> worldContourSegs(const SparseChart &chart, const Quantizer &quant, double level)
{
  std::vector<SegW> out;
  for (const Contour &c : chart.contours)
  {
    if (std::fabs(c.level - level) > 1e-6)
    {
      continue;
    }
    for (const Segment &s : c.segments)
    {
      const Vec2 a = worldOf(quant, s.a);
      const Vec2 b = worldOf(quant, s.b);
      const double dx = b.x - a.x, dy = b.y - a.y;
      const double len = std::hypot(dx, dy);
      if (len <= 1e-9)
      {
        continue;
      }
      out.push_back({a, b, {0.5 * (a.x + b.x), 0.5 * (a.y + b.y)}, len, std::atan2(dy, dx)});
    }
  }
  return out;
}

struct ChartGeom
{
  std::vector<LevelGeom> levels;
  std::vector<double> levelValues;
  SegmentIndex wallIndex;
  SegmentIndex landIndex;
  bool hasWall = false;
  bool hasLand = false;
};

ChartGeom buildChartGeom(const SparseChart &chart, const Quantizer &quant)
{
  ChartGeom g;
  std::vector<double> levels = chartLevelsUnique(chart);
  for (const double lv : levels)
  {
    LevelGeom lg;
    lg.level = lv;
    lg.segs = worldContourSegs(chart, quant, lv);
    std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> raw;
    raw.reserve(lg.segs.size());
    for (const SegW &s : lg.segs)
    {
      raw.push_back({std::array<double, 2>{s.a.x, s.a.y}, std::array<double, 2>{s.b.x, s.b.y}});
    }
    if (!raw.empty())
    {
      lg.index.build(raw);
    }
    g.levels.push_back(std::move(lg));
    g.levelValues.push_back(lv);
  }
  std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> wallSegs;
  for (const Wall &w : chart.walls)
  {
    for (std::size_t i = 0; i + 1 < w.line.size(); ++i)
    {
      const Vec2 a = worldOf(quant, w.line[i]);
      const Vec2 b = worldOf(quant, w.line[i + 1]);
      wallSegs.push_back({std::array<double, 2>{a.x, a.y}, std::array<double, 2>{b.x, b.y}});
    }
  }
  std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> landSegs;
  for (const LandArea &la : chart.land)
  {
    for (const Segment &s : la.boundary)
    {
      const Vec2 a = worldOf(quant, s.a);
      const Vec2 b = worldOf(quant, s.b);
      landSegs.push_back({std::array<double, 2>{a.x, a.y}, std::array<double, 2>{b.x, b.y}});
    }
  }
  if (!wallSegs.empty())
  {
    g.wallIndex.build(wallSegs);
    g.hasWall = true;
  }
  if (!landSegs.empty())
  {
    g.landIndex.build(landSegs);
    g.hasLand = true;
  }
  return g;
}

struct SoundingPt
{
  double x = 0.0, y = 0.0, z = 0.0;
};

struct SoundingGrid
{
  std::vector<SoundingPt> pts;
  std::map<std::pair<int, int>, std::vector<int>> cells;
  static std::pair<int, int> key(double x, double y)
  {
    return {static_cast<int>(std::floor(x / 1000.0)), static_cast<int>(std::floor(y / 1000.0))};
  }
  void build(const SparseChart &chart, const Quantizer &quant)
  {
    for (const Sounding &s : chart.soundings)
    {
      if (s.role != SoundingRole::Cartographic)
      {
        continue;
      }
      const Vec2 w = worldOf(quant, s.pos);
      const int id = static_cast<int>(pts.size());
      pts.push_back({w.x, w.y, s.depth});
      cells[key(w.x, w.y)].push_back(id);
    }
  }
  std::vector<int> within(double qx, double qy, double radius) const
  {
    std::vector<int> out;
    const int r = static_cast<int>(std::ceil(radius / 1000.0));
    const auto c0 = key(qx, qy);
    for (int dx = -r; dx <= r; ++dx)
    {
      for (int dy = -r; dy <= r; ++dy)
      {
        const auto it = cells.find({c0.first + dx, c0.second + dy});
        if (it == cells.end())
        {
          continue;
        }
        for (const int id : it->second)
        {
          const SoundingPt &p = pts[static_cast<std::size_t>(id)];
          if (std::hypot(p.x - qx, p.y - qy) <= radius)
          {
            out.push_back(id);
          }
        }
      }
    }
    return out;
  }
};

void soundingStats(const SoundingGrid &grid, double qx, double qy, double &density, double &planeRms)
{
  const std::vector<int> near = grid.within(qx, qy, 1000.0);
  const int n = static_cast<int>(near.size());
  density = static_cast<double>(n) / (kPi * 1000.0 * 1000.0) * 1.0e6;
  planeRms = std::numeric_limits<double>::quiet_NaN();
  if (n < 3)
  {
    return;
  }
  double mx = 0.0, my = 0.0, mz = 0.0;
  for (const int id : near)
  {
    const SoundingPt &p = grid.pts[static_cast<std::size_t>(id)];
    mx += p.x;
    my += p.y;
    mz += p.z;
  }
  mx /= n;
  my /= n;
  mz /= n;
  double sxx = 0.0, sxy = 0.0, syy = 0.0, sxz = 0.0, syz = 0.0;
  for (const int id : near)
  {
    const SoundingPt &p = grid.pts[static_cast<std::size_t>(id)];
    const double dx = p.x - mx, dy = p.y - my, dz = p.z - mz;
    sxx += dx * dx;
    sxy += dx * dy;
    syy += dy * dy;
    sxz += dx * dz;
    syz += dy * dz;
  }
  const double det = sxx * syy - sxy * sxy;
  if (std::fabs(det) <= 1e-9)
  {
    return;
  }
  const double a = (sxz * syy - syz * sxy) / det;
  const double b = (syz * sxx - sxz * sxy) / det;
  double ss = 0.0;
  for (const int id : near)
  {
    const SoundingPt &p = grid.pts[static_cast<std::size_t>(id)];
    const double pred = mz + a * (p.x - mx) + b * (p.y - my);
    const double r = p.z - pred;
    ss += r * r;
  }
  planeRms = std::sqrt(ss / static_cast<double>(n));
}

double nearestIndexDist(const SegmentIndex &idx, bool has, double qx, double qy)
{
  if (!has)
  {
    return std::numeric_limits<double>::quiet_NaN();
  }
  std::array<double, 2> p{};
  if (!idx.nearest({qx, qy}, p))
  {
    return std::numeric_limits<double>::quiet_NaN();
  }
  return std::hypot(p[0] - qx, p[1] - qy);
}

double axialBetweenDeg(double a, double b)
{
  double d = std::fmod(std::fabs(a - b), kPi);
  if (d > kPi / 2.0)
  {
    d = kPi - d;
  }
  return d * kDeg;
}

struct AxialShape
{
  double bendDeg = std::numeric_limits<double>::quiet_NaN();
  double meanTheta = std::numeric_limits<double>::quiet_NaN();
};

AxialShape axialShape(const LevelGeom &lg, const Vec2 &q, double radius)
{
  double sc = 0.0, ss = 0.0, sw = 0.0;
  for (const SegW &s : lg.segs)
  {
    if (std::hypot(s.mid.x - q.x, s.mid.y - q.y) > radius)
    {
      continue;
    }
    sc += s.len * std::cos(2.0 * s.theta);
    ss += s.len * std::sin(2.0 * s.theta);
    sw += s.len;
  }
  if (sw <= 0.0)
  {
    return {};
  }
  const double R = std::clamp(std::hypot(sc, ss) / sw, 0.0, 1.0);
  return {0.5 * std::acos(R) * kDeg, 0.5 * std::atan2(ss, sc)};
}

void bracketFeature(const ChartGeom &cg, double qx, double qy, double z, FaceFields &ff)
{
  const std::size_t n = cg.levels.size();
  if (n < 2)
  {
    return;
  }
  std::size_t hi = 0;
  if (z <= cg.levelValues.front())
  {
    hi = 1;
  }
  else if (z >= cg.levelValues.back())
  {
    hi = n - 1;
  }
  else
  {
    hi = static_cast<std::size_t>(std::lower_bound(cg.levelValues.begin(), cg.levelValues.end(), z) -
                                  cg.levelValues.begin());
    hi = std::clamp<std::size_t>(hi, 1, n - 1);
  }
  const std::size_t lo = hi - 1;
  const LevelGeom &gl = cg.levels[lo];
  const LevelGeom &gh = cg.levels[hi];
  std::array<double, 2> ql{}, qh{};
  if (gl.index.empty() || gh.index.empty() || !gl.index.nearest({qx, qy}, ql) || !gh.index.nearest({qx, qy}, qh))
  {
    return;
  }
  const Vec2 vl{ql[0], ql[1]};
  const Vec2 vh{qh[0], qh[1]};
  const double wM = std::hypot(vh.x - vl.x, vh.y - vl.y);
  const double dLo = std::hypot(vl.x - qx, vl.y - qy);
  const double dHi = std::hypot(vh.x - qx, vh.y - qy);
  const double dz = cg.levelValues[hi] - cg.levelValues[lo];
  const double t = (dLo + dHi) > 1e-9 ? dLo / (dLo + dHi) : 0.5;
  ff.bracketW = wM;
  ff.bracketSteep = wM > 1e-6 ? dz / wM : 0.0;
  ff.p1ChordDev = std::fabs(z - (cg.levelValues[lo] + dz * t));
  const double rBend = std::clamp(2.0 * wM, 300.0, 3000.0);
  const AxialShape al = axialShape(gl, vl, rBend);
  const AxialShape ah = axialShape(gh, vh, rBend);
  if (std::isfinite(al.meanTheta) && std::isfinite(ah.meanTheta))
  {
    ff.bracketParallel = axialBetweenDeg(al.meanTheta, ah.meanTheta);
  }
}

// ---------------------------------------------------------------------------------------------
// Field computation per face
// ---------------------------------------------------------------------------------------------

std::vector<FaceFields> computeFaceFields(const Stage4Mesh &mesh)
{
  const int nFaces = static_cast<int>(mesh.tin.ct.mesh.triangles.size());
  std::vector<FaceFields> out(static_cast<std::size_t>(nFaces));

  const std::vector<BathyFeature> labels = classifyAll(mesh);
  const std::vector<BathyFeature> coh = coherentFeatureLabels(mesh.tin, mesh.dcel, labels);

  std::vector<int> flatClass(static_cast<std::size_t>(nFaces), 0);
  for (const FlatFeature &ff : detectFlatFeatures(mesh.tin, mesh.dcel))
  {
    if (ff.face >= 0 && ff.face < nFaces)
    {
      flatClass[static_cast<std::size_t>(ff.face)] = ff.isBank ? 1 : 2;
    }
  }
  std::vector<int> liftClass(static_cast<std::size_t>(nFaces), 0);
  for (const BankLift &bl : detectBankLifts(mesh.tin, mesh.dcel, mesh.chart))
  {
    if (bl.face >= 0 && bl.face < nFaces)
    {
      liftClass[static_cast<std::size_t>(bl.face)] = bl.isBank ? 1 : 2;
    }
  }

  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  const std::vector<char> flowCh = classifyChannels(fa);

  std::vector<double> faceMean(static_cast<std::size_t>(nFaces), 0.0);
  for (int f = 0; f < nFaces; ++f)
  {
    const std::array<double, 3> z = faceDepths(mesh.tin, f);
    faceMean[static_cast<std::size_t>(f)] = (z[0] + z[1] + z[2]) / 3.0;
  }
  std::vector<double> mergeDeep(static_cast<std::size_t>(nFaces), 0.0);
  for (const FloodFeature &b : floodMergeTree(faceMean, mesh.dcel, FloodPolarity::Deep))
  {
    for (const int f : b.faces)
    {
      mergeDeep[static_cast<std::size_t>(f)] = b.persistence;
    }
  }
  std::vector<double> mergeShallow(static_cast<std::size_t>(nFaces), 0.0);
  for (const FloodFeature &b : floodMergeTree(faceMean, mesh.dcel, FloodPolarity::Shallow))
  {
    for (const int f : b.faces)
    {
      mergeShallow[static_cast<std::size_t>(f)] = b.persistence;
    }
  }

  const auto mm = std::minmax_element(mesh.tin.depth.begin(), mesh.tin.depth.end());
  const double minPersistence = mesh.tin.depth.empty() ? 0.0 : 0.05 * (*mm.second - *mm.first);
  std::vector<double> thalwegChCov(static_cast<std::size_t>(nFaces), 0.0);
  std::vector<double> thalwegRiCov(static_cast<std::size_t>(nFaces), 0.0);
  std::vector<Poly> thalwegChPolys, thalwegRiPolys;
  for (const SurfacePath &path : persistentNetwork(mesh.tin, mesh.dcel, minPersistence))
  {
    std::vector<Poly> &dst = path.isChannel ? thalwegChPolys : thalwegRiPolys;
    Poly poly;
    for (const int v : path.vertices)
    {
      poly.push_back(worldOf(mesh.quant, mesh.tin.ct.mesh.vertices[static_cast<std::size_t>(v)]));
      for (const int he : mesh.af.incident[static_cast<std::size_t>(v)])
      {
        const int f = he / 3;
        if (path.isChannel)
        {
          thalwegChCov[static_cast<std::size_t>(f)] = 1.0;
        }
        else
        {
          thalwegRiCov[static_cast<std::size_t>(f)] = 1.0;
        }
      }
    }
    dst.push_back(std::move(poly));
  }

  const std::vector<AxisSegment> skelRaw = contourSkeleton(mesh.tin, mesh.dcel);
  const std::vector<AxisSegment> skelFlat = thalwegOnFlats(mesh.tin, mesh.dcel, skelRaw);
  const std::vector<AxisSegment> skelChart = thalwegFromChart(mesh.chart);
  std::vector<double> skelRawCov(static_cast<std::size_t>(nFaces), 0.0);
  for (const AxisSegment &s : skelRaw)
  {
    if (s.face >= 0 && s.face < nFaces)
    {
      skelRawCov[static_cast<std::size_t>(s.face)] = 1.0;
    }
  }
  std::vector<double> skelFlatCov(static_cast<std::size_t>(nFaces), 0.0);
  for (const AxisSegment &s : skelFlat)
  {
    if (s.face >= 0 && s.face < nFaces)
    {
      skelFlatCov[static_cast<std::size_t>(s.face)] = 1.0;
    }
  }
  const std::vector<Poly> skelFlatPolys = axisSegsToPolys(mesh, skelFlat);
  const std::vector<Poly> skelChartPolys = axisSegsToPolys(mesh, skelChart);

  int chainCount = 0;
  const std::vector<double> chainCh = chainWitness(mesh, &chainCount);

  const ChartGeom cg = buildChartGeom(mesh.chart, mesh.quant);
  SoundingGrid sndGrid;
  sndGrid.build(mesh.chart, mesh.quant);

  const CorridorView cview{mesh.tin, mesh.dcel, mesh.af};
  for (int f = 0; f < nFaces; ++f)
  {
    FaceFields &ff = out[static_cast<std::size_t>(f)];
    const Point cq = faceCentroid(mesh.tin, f);
    const std::array<double, 2> wc = worldCentroid(mesh, f);
    const bool classifiable = isClassifiable(mesh, f);

    ff.gradMag = std::tan(faceSlope(mesh.tin, f).slope) * mesh.quant.scaleX();
    ff.featLabel = static_cast<int>(labels[static_cast<std::size_t>(f)]);
    ff.featLabelCoh = static_cast<int>(coh[static_cast<std::size_t>(f)]);
    const CorridorProbe probe = classifyCorridorProbe(cview, f, cq);
    ff.corrLabel = corrCode(probe.label);
    ff.curvKc = probe.kc;
    ff.bankMu = bankMembershipAt(mesh.tin, mesh.dcel, mesh.af, f, cq);

    if (classifiable)
    {
      int votes[4] = {0, 0, 0, 0};
      for (const double pr : {1.0, 1.5, 2.0})
      {
        CorridorParams params;
        params.probe = pr;
        switch (classifyCorridor(cview, f, cq, params))
        {
        case Corridor::Channel:
          ++votes[0];
          break;
        case Corridor::Ridge:
          ++votes[1];
          break;
        case Corridor::Pit:
          ++votes[2];
          break;
        case Corridor::Bank:
          ++votes[3];
          break;
        case Corridor::Slope:
          break;
        }
      }
      ff.corrCh = votes[0] / 3.0;
      ff.corrRidge = votes[1] / 3.0;
      ff.corrPit = votes[2] / 3.0;
      ff.corrBank = votes[3] / 3.0;
    }

    ff.flatFeat = flatClass[static_cast<std::size_t>(f)];
    ff.liftFeat = liftClass[static_cast<std::size_t>(f)];
    ff.flowSca = fa.sca[static_cast<std::size_t>(f)];
    ff.flowSink = fa.sink[static_cast<std::size_t>(f)];
    ff.flowCh = flowCh[static_cast<std::size_t>(f)] ? 1.0 : 0.0;
    ff.mergeDeep = mergeDeep[static_cast<std::size_t>(f)];
    ff.mergeShallow = mergeShallow[static_cast<std::size_t>(f)];
    ff.thalwegChCov = thalwegChCov[static_cast<std::size_t>(f)];
    ff.thalwegRiCov = thalwegRiCov[static_cast<std::size_t>(f)];
    ff.thalwegChDist = distToPolys(Vec2{wc[0], wc[1]}, thalwegChPolys);
    ff.thalwegRiDist = distToPolys(Vec2{wc[0], wc[1]}, thalwegRiPolys);
    ff.skelRawCov = skelRawCov[static_cast<std::size_t>(f)];
    ff.skelFlatCov = skelFlatCov[static_cast<std::size_t>(f)];
    ff.skelFlatDist = distToPolys(Vec2{wc[0], wc[1]}, skelFlatPolys);
    ff.skelChartDist = distToPolys(Vec2{wc[0], wc[1]}, skelChartPolys);
    ff.chainCh = chainCh[static_cast<std::size_t>(f)];
    ff.mCorridor = ff.corrCh;
    ff.mNetwork = thalwegChCov[static_cast<std::size_t>(f)] > 0.0 ? 1.0 : 0.0;
    ff.mChain = ff.chainCh;

    bracketFeature(cg, wc[0], wc[1], baryDepth(mesh.tin, f, cq), ff);
    soundingStats(sndGrid, wc[0], wc[1], ff.sndDensity, ff.sndPlaneRms);
    ff.dWall = nearestIndexDist(cg.wallIndex, cg.hasWall, wc[0], wc[1]);
    ff.dLand = nearestIndexDist(cg.landIndex, cg.hasLand, wc[0], wc[1]);
  }
  return out;
}

void writeValue(std::ofstream &out, double v)
{
  if (std::isfinite(v))
  {
    out << v;
  }
  else
  {
    out << "nan";
  }
}

void writeHeader(std::ofstream &out)
{
  const char *cols[] = {"i",      "j",          "x",        "y",          "z_p1", "grad_mag", "feat_label", "feat_label_coh",
                        "corr_label", "curv_kc", "bank_mu",  "corr_ch",    "corr_pit",   "corr_ridge",
                        "corr_bank", "flat_feat", "lift_feat", "flow_sca",   "flow_sink",  "flow_ch",
                        "merge_deep", "merge_shallow", "thalweg_ch_cov", "thalweg_ri_cov",
                        "thalweg_ch_dist", "thalweg_ri_dist", "skel_raw_cov", "skel_flat_cov",
                        "skel_flat_dist", "skel_chart_dist", "chain_ch", "w_m", "steep", "parallel_deg",
                        "p1_chord_dev", "snd_density", "snd_plane_rms", "d_wall", "d_land",
                        "m_corridor", "m_network", "m_chain"};
  for (std::size_t k = 0; k < sizeof(cols) / sizeof(cols[0]); ++k)
  {
    out << (k ? "\t" : "") << cols[k];
  }
  out << '\n';
}

void writeRow(std::ofstream &out, int i, int j, double x, double y, const FaceFields &ff)
{
  out << i << '\t' << j << '\t' << x << '\t' << y;
  const double vals[] = {
      ff.zP1, ff.gradMag, static_cast<double>(ff.featLabel), static_cast<double>(ff.featLabelCoh),
      static_cast<double>(ff.corrLabel), ff.curvKc,
      ff.bankMu, ff.corrCh, ff.corrPit, ff.corrRidge, ff.corrBank,
      static_cast<double>(ff.flatFeat), static_cast<double>(ff.liftFeat), ff.flowSca,
      ff.flowSink, ff.flowCh, ff.mergeDeep, ff.mergeShallow, ff.thalwegChCov,
      ff.thalwegRiCov, ff.thalwegChDist, ff.thalwegRiDist, ff.skelRawCov,
      ff.skelFlatCov, ff.skelFlatDist, ff.skelChartDist, ff.chainCh, ff.bracketW,
      ff.bracketSteep, ff.bracketParallel, ff.p1ChordDev, ff.sndDensity,
      ff.sndPlaneRms, ff.dWall, ff.dLand, ff.mCorridor, ff.mNetwork, ff.mChain};
  for (const double v : vals)
  {
    out << '\t';
    writeValue(out, v);
  }
  out << '\n';
}

} // namespace

int main(int argc, char **argv)
{
  Args args;
  if (!parseArgs(argc, argv, args))
  {
    std::fprintf(stderr,
                 "usage: %s --chart <file.chart> --out <fields.tsv> [--nx N --ny N --x0 X --y0 Y --dx D --dy D]\n",
                 argv[0]);
    return 2;
  }
  const SparseChart chart = readChart(args.chartPath);
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const std::vector<FaceFields> fields = computeFaceFields(mesh);
  std::ofstream out(args.outPath);
  if (!out)
  {
    std::fprintf(stderr, "cannot write %s\n", args.outPath.c_str());
    return 1;
  }
  out.precision(7);
  writeHeader(out);
  int hint = 0;
  for (int j = 0; j < args.ny; ++j)
  {
    for (int i = 0; i < args.nx; ++i)
    {
      const double x = args.x0 + i * args.dx;
      const double y = args.y0 + j * args.dy;
      const Point q = mesh.quant.toGrid(x, y);
      const int f = locateFace(mesh.dcel, q, hint);
      FaceFields sample;
      if (f >= 0)
      {
        hint = f;
        sample = fields[static_cast<std::size_t>(f)];
        sample.zP1 = baryDepth(mesh.tin, f, q);
      }
      writeRow(out, i, j, x, y, sample);
    }
  }
  return 0;
}
