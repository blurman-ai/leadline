// #217 diagnostic audit: existing #142/#143 channel classifiers + source-chart-only local regime
// features on real charts and lab scenes. Read-only over production modules (links leadline_lab /
// leadline_product); NUMBERS ONLY. Deterministic.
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
#include "chart_quantizer.h"
#include "chart_reader.h"
#include "dcel.h"
#include "geomorph/corridor.h"
#include "geomorph/feature_label.h"
#include "geomorph/feature_support.h"
#include "geomorph/flat_correct.h"
#include "geomorph/segment_index.h"
#include "geomorph/skeleton.h"
#include "geomorph/thalweg.h"
#include "interpolate/sample.h"
#include "point.h"
#include "quantizer.h"
#include "stage4.h"
#include "stage4_mesh.h"
#include "tin_face.h"
#include "validate/face_set.h"
#include "validate/lab_scene.h"
#include "validate/profile_chain.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = 180.0 / kPi;
constexpr double kChainH = 200.0;
constexpr double kChainRimTol = 2.0;
constexpr double kChainMinCut = 1.0;
constexpr double kChainStep = 50.0;
constexpr double kCorridorProbes[3] = {1.0, 1.5, 2.0};
constexpr double kSndRadiusM = 1000.0;
constexpr double kSndSearchM = 3000.0;
constexpr double kSndCellM = 1000.0;
constexpr double kBendRadiusM = 500.0;
constexpr double kPersistenceFrac = 0.05;

struct Vec2
{
  double x = 0.0, y = 0.0;
};

Vec2 worldOf(const Quantizer &q, const Point &p) { return {q.toWorldX(p.x), q.toWorldY(p.y)}; }

double quantile(std::vector<double> v, double q)
{
  if (v.empty())
  {
    return 0.0;
  }
  std::sort(v.begin(), v.end());
  const std::size_t i = static_cast<std::size_t>(q * static_cast<double>(v.size() - 1) + 0.5);
  return v[std::min(i, v.size() - 1)];
}

int idx(BathyFeature f) { return static_cast<int>(f); }

const std::array<BathyFeature, 8> kEnumOrder{BathyFeature::Unknown, BathyFeature::Flat, BathyFeature::Slope,
                                             BathyFeature::Pit,     BathyFeature::Bank, BathyFeature::Channel,
                                             BathyFeature::Ridge,   BathyFeature::Wall};

// ---------------------------------------------------------------------------------------------
// Source-chart geometry (world metres): per-level contour indices, sounding grid, wall/land index.
// ---------------------------------------------------------------------------------------------

struct SegW
{
  Vec2 a, b, mid;
  double dx = 0.0, dy = 0.0, len = 0.0, theta = 0.0;
};

struct LevelGeom
{
  double level = 0.0;
  std::vector<SegW> segs;
  SegmentIndex index;
};

LevelGeom makeLevelGeom(double level, const std::vector<SegW> &segs)
{
  LevelGeom g;
  g.level = level;
  g.segs = segs;
  std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>> raw;
  raw.reserve(segs.size());
  for (const SegW &s : segs)
  {
    raw.push_back({std::array<double, 2>{s.a.x, s.a.y}, std::array<double, 2>{s.b.x, s.b.y}});
  }
  g.index.build(raw);
  return g;
}

struct ChartGeom
{
  std::vector<LevelGeom> levels;
  std::vector<double> levelValues;
  double medianLinkM = 100.0;
  SegmentIndex wallIndex;
  SegmentIndex landIndex;
  bool hasWall = false;
  bool hasLand = false;
};

std::vector<SegW> worldContourSegs(const SparseChart &chart, const Quantizer &quant, double level, int *countOut)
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
      out.push_back({a, b, {0.5 * (a.x + b.x), 0.5 * (a.y + b.y)}, dx, dy, len, std::atan2(dy, dx)});
    }
    if (countOut != nullptr)
    {
      *countOut += static_cast<int>(c.segments.size());
    }
  }
  return out;
}

ChartGeom buildChartGeom(const SparseChart &chart, const Quantizer &quant)
{
  ChartGeom g;
  const std::vector<double> levels = chartLevelsUnique(chart);
  std::vector<double> allLens;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      const Vec2 a = worldOf(quant, s.a);
      const Vec2 b = worldOf(quant, s.b);
      allLens.push_back(std::hypot(b.x - a.x, b.y - a.y));
    }
  }
  if (!allLens.empty())
  {
    g.medianLinkM = quantile(allLens, 0.5);
  }
  for (double lv : levels)
  {
    int ignored = 0;
    g.levels.push_back(makeLevelGeom(lv, worldContourSegs(chart, quant, lv, &ignored)));
    g.levelValues.push_back(lv);
  }
  try
  {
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
  }
  catch (...)
  {
    g.hasWall = false;
    g.hasLand = false;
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
    return {static_cast<int>(std::floor(x / kSndCellM)), static_cast<int>(std::floor(y / kSndCellM))};
  }
  void build(const SparseChart &chart, const Quantizer &quant)
  {
    pts.clear();
    cells.clear();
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
    const int r = static_cast<int>(std::ceil(radius / kSndCellM));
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
        for (int id : it->second)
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

struct SoundingStats
{
  int n = 0;
  double densityKm2 = 0.0;
  double nearestM = std::numeric_limits<double>::quiet_NaN();
  double planeRmsM = std::numeric_limits<double>::quiet_NaN();
};

SoundingStats soundingStats(const SoundingGrid &grid, double qx, double qy)
{
  SoundingStats st;
  const std::vector<int> near = grid.within(qx, qy, kSndRadiusM);
  st.n = static_cast<int>(near.size());
  st.densityKm2 = static_cast<double>(st.n) / (kPi * kSndRadiusM * kSndRadiusM) * 1.0e6;
  const std::vector<int> wide = grid.within(qx, qy, kSndSearchM);
  double best = std::numeric_limits<double>::infinity();
  for (int id : wide)
  {
    const SoundingPt &p = grid.pts[static_cast<std::size_t>(id)];
    best = std::min(best, std::hypot(p.x - qx, p.y - qy));
  }
  if (std::isfinite(best))
  {
    st.nearestM = best;
  }
  if (st.n >= 3)
  {
    double mx = 0.0, my = 0.0, mz = 0.0;
    for (int id : near)
    {
      const SoundingPt &p = grid.pts[static_cast<std::size_t>(id)];
      mx += p.x;
      my += p.y;
      mz += p.z;
    }
    mx /= st.n;
    my /= st.n;
    mz /= st.n;
    double sxx = 0.0, sxy = 0.0, syy = 0.0, sxz = 0.0, syz = 0.0;
    for (int id : near)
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
    if (std::fabs(det) > 1e-9)
    {
      const double a = (sxz * syy - syz * sxy) / det;
      const double b = (syz * sxx - sxz * sxy) / det;
      double ss = 0.0;
      for (int id : near)
      {
        const SoundingPt &p = grid.pts[static_cast<std::size_t>(id)];
        const double pred = mz + a * (p.x - mx) + b * (p.y - my);
        const double r = p.z - pred;
        ss += r * r;
      }
      st.planeRmsM = std::sqrt(ss / static_cast<double>(st.n));
    }
  }
  return st;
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

double axialBetweenDeg(double a, double b)
{
  double d = std::fmod(std::fabs(a - b), kPi);
  if (d > kPi / 2.0)
  {
    d = kPi - d;
  }
  return d * kDeg;
}

double nearestIndexM(const SegmentIndex &idx, bool has, double qx, double qy)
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

struct BracketFeature
{
  bool ok = false;
  double wM = 0.0;
  double steep = 0.0;
  double p1ChordDevM = 0.0;
  double bendLoDeg = 0.0, bendHiDeg = 0.0, parallelDeg = 0.0;
  double dLoM = 0.0, dHiM = 0.0;
};

BracketFeature bracketFeature(const ChartGeom &cg, const Stage4Mesh &mesh, double qx, double qy, double z)
{
  BracketFeature f;
  const std::size_t n = cg.levels.size();
  if (n < 2)
  {
    return f;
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
    if (hi == 0)
    {
      hi = 1;
    }
    if (hi >= n)
    {
      hi = n - 1;
    }
  }
  const std::size_t lo = hi - 1;
  const LevelGeom &gl = cg.levels[lo];
  const LevelGeom &gh = cg.levels[hi];
  std::array<double, 2> ql{}, qh{};
  std::size_t idL = 0, idH = 0;
  if (!gl.index.nearestWithId({qx, qy}, ql, idL) || !gh.index.nearestWithId({qx, qy}, qh, idH))
  {
    return f;
  }
  const Vec2 vl{ql[0], ql[1]};
  const Vec2 vh{qh[0], qh[1]};
  f.wM = std::hypot(vh.x - vl.x, vh.y - vl.y);
  f.dLoM = std::hypot(vl.x - qx, vl.y - qy);
  f.dHiM = std::hypot(vh.x - qx, vh.y - qy);
  f.steep = f.wM > 1e-6 ? (cg.levelValues[hi] - cg.levelValues[lo]) / f.wM : 0.0;
  const double t = (f.dLoM + f.dHiM) > 1e-9 ? f.dLoM / (f.dLoM + f.dHiM) : 0.5;
  const double zlin = cg.levelValues[lo] + (cg.levelValues[hi] - cg.levelValues[lo]) * t;
  f.p1ChordDevM = std::fabs(z - zlin);
  const double rBend = std::clamp(2.0 * f.wM, 300.0, 3000.0);
  const AxialShape al = axialShape(gl, vl, rBend);
  const AxialShape ah = axialShape(gh, vh, rBend);
  f.bendLoDeg = al.bendDeg;
  f.bendHiDeg = ah.bendDeg;
  if (std::isfinite(al.meanTheta) && std::isfinite(ah.meanTheta))
  {
    f.parallelDeg = axialBetweenDeg(al.meanTheta, ah.meanTheta);
  }
  (void)idL;
  (void)idH;
  f.ok = true;
  return f;
}

// ---------------------------------------------------------------------------------------------
// #143 witnesses on any mesh (same mechanisms as tools/fusion_lab.cpp; local to this audit tool).
// ---------------------------------------------------------------------------------------------

struct FaceWitness
{
  std::array<double, 4> corridor{}; // Channel, Ridge, Pit, Bank
  double networkCh = 0.0, networkRi = 0.0;
  double chainCh = 0.0;
  BathyFeature chainLabel = BathyFeature::Unknown;
  double chainAxisDeg = std::numeric_limits<double>::quiet_NaN();
  double floodCh = 0.0, floodPit = 0.0, floodBank = 0.0;
  bool floodPitFace = false;
};

struct AuditData
{
  std::vector<FaceWitness> fw;
  std::vector<BathyFeature> netMarks;
  std::vector<int> floodCls;
  std::vector<int> pockets;
  int pocketGe2 = 0;
  int chainPockets = 0, chainChains = 0, chainSeedPass = 0, chainVertices = 0, chainCrossed = 0;
  double chainMaxLenM = 0.0;
  int networkPaths = 0, netChannelPaths = 0, netRidgePaths = 0;
  int netChannelVerts = 0, netRidgeVerts = 0, netChannelFaces = 0, netRidgeFaces = 0;
};

std::vector<BathyFeature> networkMarks(const Stage4Mesh &mesh, AuditData &ad)
{
  std::vector<BathyFeature> mark(mesh.tin.ct.mesh.triangles.size(), BathyFeature::Unknown);
  if (mesh.tin.depth.empty())
  {
    return mark;
  }
  const auto mm = std::minmax_element(mesh.tin.depth.begin(), mesh.tin.depth.end());
  const double minPersistence = kPersistenceFrac * (*mm.second - *mm.first);
  for (const SurfacePath &p : persistentNetwork(mesh.tin, mesh.dcel, minPersistence))
  {
    ++ad.networkPaths;
    const BathyFeature feat = p.isChannel ? BathyFeature::Channel : BathyFeature::Ridge;
    if (p.isChannel)
    {
      ++ad.netChannelPaths;
      ad.netChannelVerts += static_cast<int>(p.vertices.size());
    }
    else
    {
      ++ad.netRidgePaths;
      ad.netRidgeVerts += static_cast<int>(p.vertices.size());
    }
    for (const int v : p.vertices)
    {
      for (const int he : mesh.af.incident[static_cast<std::size_t>(v)])
      {
        const int face = he / 3;
        if (mark[static_cast<std::size_t>(face)] == BathyFeature::Unknown)
        {
          mark[static_cast<std::size_t>(face)] = feat;
          if (feat == BathyFeature::Channel)
          {
            ++ad.netChannelFaces;
          }
          else
          {
            ++ad.netRidgeFaces;
          }
        }
      }
    }
  }
  return mark;
}

std::array<double, 2> faceCentroidWorld(const Stage4Mesh &mesh, int f)
{
  const Point c = faceCentroid(mesh.tin, f);
  return {mesh.quant.toWorldX(c.x), mesh.quant.toWorldY(c.y)};
}

double chainAxisAt(const Chain &chain, double wx, double wy, double *cutOut)
{
  double best = std::numeric_limits<double>::infinity();
  double cut = 0.0;
  double angle = std::numeric_limits<double>::quiet_NaN();
  for (const ChainPoint &pt : chain.points)
  {
    const double d = std::hypot(pt.wx - wx, pt.wy - wy);
    if (d < best)
    {
      best = d;
      cut = pt.cut;
      angle = pt.anglePrevDeg;
    }
  }
  if (cutOut != nullptr)
  {
    *cutOut = cut;
  }
  return angle;
}

void buildChainWitness(const Stage4Mesh &mesh, AuditData &ad)
{
  const std::size_t nFaces = mesh.tin.ct.mesh.triangles.size();
  const std::vector<std::vector<int>> pockets = pitPockets(mesh.dcel, ad.floodCls);
  ad.chainPockets = static_cast<int>(pockets.size());
  ad.pocketGe2 = 0;
  for (const std::vector<int> &pk : pockets)
  {
    if (pk.size() >= 2)
    {
      ++ad.pocketGe2;
    }
  }
  std::vector<Chain> chains;
  std::vector<SeedOutcome> outcomes(pockets.size());
#pragma omp parallel for schedule(static)
  for (std::size_t i = 0; i < pockets.size(); ++i)
  {
    outcomes[i] = chainForPocket(mesh, static_cast<int>(i), pockets[i],
                                 ChainParams{kChainH, kChainRimTol, kChainMinCut, kChainStep, ChainOrient::Prev});
  }
  for (std::size_t i = 0; i < pockets.size(); ++i)
  {
    const SeedOutcome &o = outcomes[i];
    ad.chainSeedPass += o.scan.pass ? 1 : 0;
    const Chain &c = o.chain;
    if (!c.points.empty())
    {
      ++ad.chainChains;
      ad.chainVertices += static_cast<int>(c.points.size());
      double len = 0.0;
      for (std::size_t k = 0; k + 1 < c.points.size(); ++k)
      {
        len += std::hypot(c.points[k + 1].wx - c.points[k].wx, c.points[k + 1].wy - c.points[k].wy);
      }
      ad.chainMaxLenM = std::max(ad.chainMaxLenM, len);
    }
    chains.push_back(c);
  }
  const std::vector<int> crossed =
      faceSetOfWorldSamples(mesh, samplePolylinesAt1m(mesh, chainsToPolys(mesh, chains)));
  ad.chainCrossed = static_cast<int>(crossed.size());
  for (int f : crossed)
  {
    const std::array<double, 2> c = faceCentroidWorld(mesh, f);
    double best = std::numeric_limits<double>::infinity();
    double bestCut = 0.0;
    double bestAngle = std::numeric_limits<double>::quiet_NaN();
    for (const Chain &ch : chains)
    {
      for (const ChainPoint &pt : ch.points)
      {
        const double d = std::hypot(pt.wx - c[0], pt.wy - c[1]);
        if (d < best)
        {
          best = d;
          bestCut = pt.cut;
          bestAngle = pt.anglePrevDeg;
        }
      }
    }
    if (std::isfinite(best))
    {
      FaceWitness &fw = ad.fw[static_cast<std::size_t>(f)];
      fw.chainCh = std::clamp(bestCut / (2.0 * kChainMinCut), 0.0, 1.0);
      fw.chainLabel = BathyFeature::Channel;
      fw.chainAxisDeg = bestAngle;
    }
  }
  (void)nFaces;
}

std::array<double, 4> corridorWitness(const Stage4Mesh &mesh, int face, Point q, bool classifiable)
{
  std::array<double, 4> out{};
  if (!classifiable)
  {
    return out;
  }
  const CorridorView view{mesh.tin, mesh.dcel, mesh.af};
  int votes[4] = {0, 0, 0, 0};
  for (double probe : kCorridorProbes)
  {
    CorridorParams params;
    params.probe = probe;
    switch (classifyCorridor(view, face, q, params))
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
  for (int i = 0; i < 4; ++i)
  {
    out[static_cast<std::size_t>(i)] = votes[i] / 3.0;
  }
  return out;
}

bool faceTouchesHullLocal(const Dcel &dcel, int face)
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

void buildAllWitnesses(const Stage4Mesh &mesh, AuditData &ad)
{
  const std::size_t nFaces = mesh.tin.ct.mesh.triangles.size();
  ad.fw.assign(nFaces, FaceWitness{});
  ad.netMarks = networkMarks(mesh, ad);
  ad.floodCls = floodFlatClass(mesh.tin, mesh.dcel);
  int floodPit = 0, floodBank = 0;
  for (std::size_t f = 0; f < nFaces; ++f)
  {
    const int c = ad.floodCls[f];
    if (c == 1)
    {
      ++floodPit;
      ad.fw[f].floodCh = 0.5;
      ad.fw[f].floodPit = 0.5;
      ad.fw[f].floodPitFace = true;
    }
    else if (c == 2)
    {
      ++floodBank;
      ad.fw[f].floodBank = 1.0;
    }
    if (ad.netMarks[f] == BathyFeature::Channel)
    {
      ad.fw[f].networkCh = 1.0;
    }
    else if (ad.netMarks[f] == BathyFeature::Ridge)
    {
      ad.fw[f].networkRi = 1.0;
    }
  }
  ad.fw[0].floodPit = ad.fw[0].floodPit; // keep field for potential diagnostics
  buildChainWitness(mesh, ad);
#pragma omp parallel for schedule(static)
  for (long long ff = 0; ff < static_cast<long long>(nFaces); ++ff)
  {
    const int face = static_cast<int>(ff);
    const Point q = faceCentroid(mesh.tin, face);
    const bool classifiable = !faceTouchesHullLocal(mesh.dcel, face);
    ad.fw[static_cast<std::size_t>(ff)].corridor = corridorWitness(mesh, face, q, classifiable);
  }
  (void)floodPit;
  (void)floodBank;
}

struct FusedLabel
{
  BathyFeature label = BathyFeature::Unknown;
  double weight = 0.0;
  double mChannel = 0.0;
};

FusedLabel fuse(const Stage4Mesh &mesh, int f, const FaceWitness &fw, double wn, double wc, double theta)
{
  const double c = fw.corridor[0] + wn * fw.networkCh + wc * fw.chainCh + fw.floodCh;
  const double r = fw.corridor[1] + wn * fw.networkRi;
  const double p = fw.corridor[2] + fw.floodPit;
  const double b = fw.corridor[3] + fw.floodBank;
  const std::array<double, 4> sc{c, r, p, b};
  const std::array<BathyFeature, 4> labels{BathyFeature::Channel, BathyFeature::Ridge, BathyFeature::Pit, BathyFeature::Bank};
  int best = 0;
  for (int i = 1; i < 4; ++i)
  {
    if (sc[static_cast<std::size_t>(i)] > sc[static_cast<std::size_t>(best)])
    {
      best = i;
    }
  }
  double sum = c + r + p + b;
  FusedLabel out;
  out.mChannel = std::clamp(c / 4.0, 0.0, 1.0); // max raw Channel score = 1+0.5+2+0.5 = 4
  if (sc[static_cast<std::size_t>(best)] < theta)
  {
    out.label = isFlatFace(mesh.tin, f) ? BathyFeature::Flat : BathyFeature::Slope;
    out.weight = 0.0;
  }
  else
  {
    out.label = labels[static_cast<std::size_t>(best)];
    out.weight = sum > 0.0 ? sc[static_cast<std::size_t>(best)] / sum : 0.0;
  }
  return out;
}

// ---------------------------------------------------------------------------------------------
// Audit printers and zone sampling.
// ---------------------------------------------------------------------------------------------

void printCensus(const char *name, const char *tag, const std::vector<BathyFeature> &labels)
{
  std::array<int, 8> counts{};
  for (BathyFeature l : labels)
  {
    ++counts[static_cast<std::size_t>(idx(l))];
  }
  std::printf("AUDIT\t%s\t%s", name, tag);
  for (int l = 0; l < 8; ++l)
  {
    std::printf("\t%s=%d", featureName(static_cast<BathyFeature>(l)), counts[static_cast<std::size_t>(l)]);
  }
  std::printf("\n");
}

void printFusionCensus(const Stage4Mesh &mesh, const AuditData &ad, const char *name, const char *tag, double wn,
                       double wc, double theta, double *changedVsProd, const std::vector<BathyFeature> &prod)
{
  std::array<int, 8> counts{};
  int changed = 0;
  for (std::size_t f = 0; f < ad.fw.size(); ++f)
  {
    const FusedLabel fl = fuse(mesh, static_cast<int>(f), ad.fw[f], wn, wc, theta);
    ++counts[static_cast<std::size_t>(idx(fl.label))];
    if (prod[f] != fl.label)
    {
      ++changed;
    }
  }
  if (changedVsProd != nullptr)
  {
    *changedVsProd = changed;
  }
  std::printf("AUDIT\t%s\t%s", name, tag);
  for (int l = 0; l < 8; ++l)
  {
    std::printf("\t%s=%d", featureName(static_cast<BathyFeature>(l)), counts[static_cast<std::size_t>(l)]);
  }
  std::printf("\tchangedVsClassifyAll=%d/%zu\n", changed, ad.fw.size());
}

// Exact mirror of feature_support.cpp classifyAll, parallel over faces for audit throughput.
// Uses the same production classifyFace + netMark arbitration/demotion rule.
std::vector<BathyFeature> classifyAllParallel(const Stage4Mesh &mesh, const std::vector<BathyFeature> &netMarks)
{
  const int nFaces = static_cast<int>(mesh.tin.ct.mesh.triangles.size());
  std::vector<BathyFeature> labels(static_cast<std::size_t>(nFaces), BathyFeature::Unknown);
  const FeatureLabelView view{mesh.tin, mesh.dcel, mesh.af};
#pragma omp parallel for schedule(static)
  for (int f = 0; f < nFaces; ++f)
  {
    if (netMarks[static_cast<std::size_t>(f)] != BathyFeature::Unknown)
    {
      labels[static_cast<std::size_t>(f)] = netMarks[static_cast<std::size_t>(f)];
      continue;
    }
    const Point q = faceCentroid(mesh.tin, f);
    const BathyFeature lab = classifyFace(view, f, q);
    const bool corridorLinear = lab == BathyFeature::Channel || lab == BathyFeature::Ridge;
    labels[static_cast<std::size_t>(f)] =
        corridorLinear ? (isFlatFace(mesh.tin, f) ? BathyFeature::Flat : BathyFeature::Slope) : lab;
  }
  return labels;
}

void printWholeAudit(const Stage4Mesh &mesh, AuditData &ad, const ChartGeom &cg, const char *name)
{
  const std::size_t nFaces = mesh.tin.ct.mesh.triangles.size();
  const std::size_t nNodes = mesh.tin.ct.mesh.vertices.size();
  std::printf("CHART\t%s\tfaces=%zu\tnodes=%zu\tlevels=%zu\tcontours=%zu\tsoundings=%zu\twalls=%zu\tland=%zu\t"
              "medianLinkM=%.1f\tdepthRange=%.2f\n",
              name, nFaces, nNodes, cg.levelValues.size(), mesh.chart.contours.size(), mesh.chart.soundings.size(),
              mesh.chart.walls.size(), mesh.chart.land.size(), cg.medianLinkM,
              mesh.tin.depth.empty()
                  ? 0.0
                  : (*std::max_element(mesh.tin.depth.begin(), mesh.tin.depth.end()) -
                     *std::min_element(mesh.tin.depth.begin(), mesh.tin.depth.end())));

  const std::vector<BathyFeature> prod = classifyAllParallel(mesh, ad.netMarks);
  printCensus(name, "classifyAll", prod);
  // Mirror feature_label direct counts from corridor witness + network veto comparison.
  int prodCh = 0, netCh = 0, corridorCh = 0;
  for (std::size_t f = 0; f < nFaces; ++f)
  {
    prodCh += prod[f] == BathyFeature::Channel ? 1 : 0;
    netCh += ad.netMarks[f] == BathyFeature::Channel ? 1 : 0;
    corridorCh += ad.fw[f].corridor[0] > 0.0 ? 1 : 0;
  }
  std::printf("AUDIT\t%s\tchannelVeto\tclassifyAllChannel=%d\tnetworkChannel=%d\tcorridorChannelNonzero=%d\n", name,
              prodCh, netCh, corridorCh);

  std::printf("AUDIT\t%s\tnetwork\tpaths=%d\tchannelPaths=%d\tridgePaths=%d\tchannelVerts=%d\tridgeVerts=%d\t"
              "channelFaces=%d\tridgeFaces=%d\n",
              name, ad.networkPaths, ad.netChannelPaths, ad.netRidgePaths, ad.netChannelVerts, ad.netRidgeVerts,
              ad.netChannelFaces, ad.netRidgeFaces);

  const std::vector<AxisSegment> rawSkel = contourSkeleton(mesh.tin, mesh.dcel);
  const double minLenM = 4.0 * cg.medianLinkM;
  const std::vector<AxisSegment> pruned = pruneSkeletonComponents(rawSkel, minLenM);
  const std::vector<AxisSegment> flatsRaw = thalwegOnFlats(mesh.tin, mesh.dcel, rawSkel);
  const std::vector<AxisSegment> flatsPruned = thalwegOnFlats(mesh.tin, mesh.dcel, pruned);
  const std::vector<std::vector<Point>> polys = skeletonPolylines(pruned, cg.medianLinkM);
  std::printf("AUDIT\t%s\tskeleton\trawSegs=%zu\tpruneMinM=%.1f\tprunedSegs=%zu\tflatsRaw=%zu\tflatsPruned=%zu\t"
              "polylines=%zu\n",
              name, rawSkel.size(), minLenM, pruned.size(), flatsRaw.size(), flatsPruned.size(),
              static_cast<size_t>(polys.size()));

  int pitFaces = 0, bankFaces = 0, pocketsGE2 = 0;
  for (int c : ad.floodCls)
  {
    pitFaces += c == 1 ? 1 : 0;
    bankFaces += c == 2 ? 1 : 0;
  }
  std::printf("AUDIT\t%s\tfloodFlat\tpitFaces=%d\tbankFaces=%d\tpockets=%d\tpocketsGE2=%d\n", name, pitFaces, bankFaces,
              ad.chainPockets, ad.pocketGe2);
  std::printf("AUDIT\t%s\tchain\tpockets=%d\tseedPass=%d\tchains=%d\tvertices=%d\tcrossedFaces=%d\tmaxLenM=%.1f\t"
              "rimTol=%.1f\tminCut=%.1f\tstep=%.0f\n",
              name, ad.chainPockets, ad.chainSeedPass, ad.chainChains, ad.chainVertices, ad.chainCrossed,
              ad.chainMaxLenM, kChainRimTol, kChainMinCut, kChainStep);

  double changed = 0.0;
  printFusionCensus(mesh, ad, name, "fusionDefault", 1.0, 1.0, 0.6, nullptr, prod);
  printFusionCensus(mesh, ad, name, "fusionBest", 0.5, 2.0, 1.0, &changed, prod);
  (void)changed;
}

struct Zone
{
  std::string name;
  double x0 = 0.0, y0 = 0.0, x1 = 0.0, y1 = 0.0;
};

void sampleZone(const Stage4Mesh &mesh, const AuditData &ad, const ChartGeom &cg, const SoundingGrid &snd,
                const char *chartName, const Zone &z, int maxSamples)
{
  std::vector<int> faces;
  for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
  {
    const std::array<double, 2> c = faceCentroidWorld(mesh, f);
    if (c[0] >= z.x0 && c[0] <= z.x1 && c[1] >= z.y0 && c[1] <= z.y1)
    {
      faces.push_back(f);
    }
  }
  if (static_cast<int>(faces.size()) > maxSamples)
  {
    std::vector<int> sub;
    sub.reserve(static_cast<std::size_t>(maxSamples));
    for (int k = 0; k < maxSamples; ++k)
    {
      const std::size_t i = static_cast<std::size_t>((static_cast<long long>(k) * faces.size()) / maxSamples);
      sub.push_back(faces[i]);
    }
    faces.swap(sub);
  }
  std::printf("ZONE\t%s\t%s\tfaces=%zu\tbbox=%.1f,%.1f,%.1f,%.1f\n", chartName, z.name.c_str(), faces.size(), z.x0,
              z.y0, z.x1, z.y1);
  for (int f : faces)
  {
    const Point cgPoint = faceCentroid(mesh.tin, f);
    const std::array<double, 2> c = faceCentroidWorld(mesh, f);
    const double depth = baryDepth(mesh.tin, f, cgPoint);
    const BracketFeature bf = bracketFeature(cg, mesh, c[0], c[1], depth);
    const SoundingStats ss = soundingStats(snd, c[0], c[1]);
    const FaceWitness &fw = ad.fw[static_cast<std::size_t>(f)];
    const FusedLabel fl = fuse(mesh, f, fw, 0.5, 2.0, 1.0);
    const double dWall = nearestIndexM(cg.wallIndex, cg.hasWall, c[0], c[1]);
    const double dLand = nearestIndexM(cg.landIndex, cg.hasLand, c[0], c[1]);
    const FeatureLabelView view{mesh.tin, mesh.dcel, mesh.af};
    const BathyFeature direct = classifyFace(view, f, cgPoint);
    std::printf("SAMPLE\t%s\t%s\t%d\t%.2f\t%.2f\t%.3f\t%.2f\t%.5f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%.3f\t%.2f\t"
                "%.3f\t%.3f\t%.2f\t%.2f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.2f\t%s\t%s\n",
                chartName, z.name.c_str(), f, c[0], c[1], depth, bf.ok ? bf.wM : -1.0, bf.ok ? bf.steep : -1.0,
                bf.bendLoDeg, bf.bendHiDeg, bf.parallelDeg, bf.dLoM, bf.dHiM, ss.n, ss.densityKm2, ss.nearestM,
                ss.planeRmsM, bf.p1ChordDevM, dWall, dLand, fw.corridor[0], fw.networkCh, fw.chainCh, fw.floodCh,
                fl.mChannel, fw.chainAxisDeg, featureName(direct), featureName(fl.label));
  }
}

Zone wholeZone(const Stage4Mesh &mesh)
{
  double x0 = 1e30, y0 = 1e30, x1 = -1e30, y1 = -1e30;
  for (const Point &p : mesh.tin.ct.mesh.vertices)
  {
    const Vec2 w = worldOf(mesh.quant, p);
    x0 = std::min(x0, w.x);
    y0 = std::min(y0, w.y);
    x1 = std::max(x1, w.x);
    y1 = std::max(y1, w.y);
  }
  return Zone{"whole", x0, y0, x1, y1};
}

struct Args
{
  std::string name;
  std::string source;
  std::vector<Zone> zones;
  int maxSamples = 500;
  bool audit = true;
};

bool parseArgs(int argc, char **argv, Args &a)
{
  if (argc < 3)
  {
    return false;
  }
  a.name = argv[1];
  a.source = argv[2];
  for (int i = 3; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--zone" && i + 5 < argc)
    {
      Zone z;
      z.name = argv[++i];
      z.x0 = std::atof(argv[++i]);
      z.y0 = std::atof(argv[++i]);
      z.x1 = std::atof(argv[++i]);
      z.y1 = std::atof(argv[++i]);
      a.zones.push_back(z);
    }
    else if (arg == "--maxsamples" && i + 1 < argc)
    {
      a.maxSamples = std::atoi(argv[++i]);
    }
    else if (arg == "--zones-only")
    {
      a.audit = false;
    }
  }
  if (a.zones.empty())
  {
    a.zones.push_back(Zone{"__whole__", -1e30, -1e30, 1e30, 1e30});
  }
  return true;
}

Stage4Mesh loadSource(const std::string &src)
{
  if (src == "v1" || src == "v2")
  {
    return buildLabScene(src).mesh;
  }
  const SparseChart chart = readChart(src);
  return buildMeshFromChart(chart);
}

} // namespace

int main(int argc, char **argv)
{
  Args args;
  if (!parseArgs(argc, argv, args))
  {
    std::fprintf(stderr,
                 "usage: %s <name> <chart-path|v1|v2> [--zone name x0 y0 x1 y1 ...] [--maxsamples N] "
                 "[--zones-only]\n",
                 argv[0]);
    return 2;
  }
  Stage4Mesh mesh = loadSource(args.source);
  const Quantizer &quant = mesh.quant;
  ChartGeom cg = buildChartGeom(mesh.chart, quant);
  SoundingGrid snd;
  snd.build(mesh.chart, quant);
  AuditData ad;
  buildAllWitnesses(mesh, ad);
  if (args.audit)
  {
    printWholeAudit(mesh, ad, cg, args.name.c_str());
  }
  for (Zone z : args.zones)
  {
    if (z.name == "__whole__")
    {
      z = wholeZone(mesh);
      z.name = "whole";
    }
    sampleZone(mesh, ad, cg, snd, args.name.c_str(), z, args.maxSamples);
  }
  return 0;
}
