// WRINKLE LAB (#232): cheapest separating tests on frozen #207 x-ray wrinkle sites.
//   wrinkle_lab flip   <chart> <minGain> <out.iso>
//   wrinkle_lab forced <chart> <sites.tsv> <out.iso>
// `flip` runs the frozen mode-0 canonical + local-QP surface, then applies the existing DDT edge-swap
// operator (data-dependent triangulation, ABN criterion, alignWeight 0) and writes the same form of
// .iso as `leadline densify`. Vertex count, constraints and depths are unchanged.
// `forced` runs the same baseline scheduler with a poll source that inserts one forced vertex per site
// (tag level x y) by the #232 author criterion (Bowyer-Watson overlap of thin circumcircles at the
// isobath), counting those vertices inside the 4096 budget so the total vertex count is equal.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "chart.h"
#include "chart_quantizer.h"
#include "chart_reader.h"
#include "densify.h"
#include "interpolate/ddt.h"
#include "interpolate/insert_generators.h"
#include "interpolate/insert_scheduler.h"
#include "interpolate/sample.h"
#include "land_mask.h"
#include "predicates.h"
#include "tin_build.h"
#include "validate/isobath_invariants.h"

using namespace leadline;

namespace
{

constexpr double kPi = 3.14159265358979323846;

struct Site
{
  std::string tag;
  double level = 0.0;
  double x = 0.0;
  double y = 0.0;
};

bool readSites(const char *path, std::vector<Site> &out)
{
  std::ifstream in(path);
  if (!in)
  {
    return false;
  }
  std::string tag;
  double level = 0.0, x = 0.0, y = 0.0;
  while (in >> tag >> level >> x >> y)
  {
    out.push_back(Site{tag, level, x, y});
  }
  return true;
}

SchedulerParams baselineParams()
{
  SchedulerParams p;
  p.budget = 4096;
  p.localRelax = true;
  p.localRelaxChartBracket = true;
  p.localRelaxQp = true;
  return p;
}

void writeSurfaceIso(const SparseChart &chart, const TinField &tin, const char *path)
{
  const std::vector<double> levels = densifiedLevels(chart, DensifyParams{});
  const std::vector<IsoLevel> isos =
      densifyAdaptive(tin, chart.scaleX, DensifyParams{}, levels, landFaceMask(tin, chart));
  const IsobathInvariantStats inv = checkIsobathInvariants(tin, chart, isos);
  std::ofstream out(path);
  writeIso(out, isos, chart);
  std::fprintf(stderr, "wrinkle_lab wrote %s levels=%zu segments=", path, levels.size());
  std::size_t segs = 0;
  for (const IsoLevel &lv : isos)
  {
    segs += lv.segs.size();
  }
  std::fprintf(stderr, "%zu dangling=%ld land=%ld nodes=%zu faces=%zu\n", segs, inv.danglingInteriorEnds,
               inv.isobathOnLand, tin.ct.mesh.vertices.size(), tin.ct.mesh.triangles.size());
}

int runFlip(const SparseChart &chart, double minGain, double align, const char *outPath)
{
  const CanonicalSurface base = buildCanonicalSurface(chart, baselineParams());
  const DdtResult r = ddtSwap(base.tin, chart.scaleX, minGain, align);
  std::fprintf(stderr, "wrinkle_lab flip minGain=%.6g align=%.6g abn %.9g -> %.9g flips=%d\n", minGain, align,
               r.abnBefore, r.abnAfter, r.flips);
  writeSurfaceIso(chart, r.tin, outPath);
  return 0;
}

double worldAngleDeg(const Quantizer &q, const P1Triangle &t, int at)
{
  const Point *p[3] = {&t.a, &t.b, &t.c};
  const int i = at;
  const int j = (at + 1) % 3;
  const int k = (at + 2) % 3;
  const double ax = q.toWorldX(p[j]->x) - q.toWorldX(p[i]->x);
  const double ay = q.toWorldY(p[j]->y) - q.toWorldY(p[i]->y);
  const double bx = q.toWorldX(p[k]->x) - q.toWorldX(p[i]->x);
  const double by = q.toWorldY(p[k]->y) - q.toWorldY(p[i]->y);
  const double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
  if (!(la > 0.0 && lb > 0.0))
  {
    return 0.0;
  }
  return std::acos(std::clamp((ax * bx + ay * by) / (la * lb), -1.0, 1.0)) * 180.0 / kPi;
}

struct FaceShape
{
  double minAngle = 0.0;
  double maxAngle = 0.0;
  double narrow = 0.0;
};

FaceShape shapeOf(const Quantizer &q, const P1Triangle &t)
{
  const double a0 = worldAngleDeg(q, t, 0);
  const double a1 = worldAngleDeg(q, t, 1);
  const double a2 = worldAngleDeg(q, t, 2);
  FaceShape s;
  s.minAngle = std::min({a0, a1, a2});
  s.maxAngle = std::max({a0, a1, a2});
  const double obtuse = std::max(0.0, (s.maxAngle - 90.0) / 90.0);
  const double sharp = std::max(0.0, 1.0 - s.minAngle / 60.0);
  s.narrow = obtuse + sharp;
  return s;
}

double meanEdgeWorld(const Quantizer &q, const P1Triangle &t)
{
  const double ab = std::hypot(q.toWorldX(t.b.x) - q.toWorldX(t.a.x), q.toWorldY(t.b.y) - q.toWorldY(t.a.y));
  const double bc = std::hypot(q.toWorldX(t.c.x) - q.toWorldX(t.b.x), q.toWorldY(t.c.y) - q.toWorldY(t.b.y));
  const double ca = std::hypot(q.toWorldX(t.a.x) - q.toWorldX(t.c.x), q.toWorldY(t.a.y) - q.toWorldY(t.c.y));
  return (ab + bc + ca) / 3.0;
}

double minEdgeWorld(const Quantizer &q, const P1Triangle &t)
{
  const double ab = std::hypot(q.toWorldX(t.b.x) - q.toWorldX(t.a.x), q.toWorldY(t.b.y) - q.toWorldY(t.a.y));
  const double bc = std::hypot(q.toWorldX(t.c.x) - q.toWorldX(t.b.x), q.toWorldY(t.c.y) - q.toWorldY(t.b.y));
  const double ca = std::hypot(q.toWorldX(t.a.x) - q.toWorldX(t.c.x), q.toWorldY(t.a.y) - q.toWorldY(t.c.y));
  return std::min({ab, bc, ca});
}

double pointSegDist(double px, double py, double ax, double ay, double bx, double by)
{
  const double dx = bx - ax, dy = by - ay;
  const double l2 = dx * dx + dy * dy;
  const double t = l2 > 0.0 ? std::clamp(((px - ax) * dx + (py - ay) * dy) / l2, 0.0, 1.0) : 0.0;
  return std::hypot(px - (ax + t * dx), py - (ay + t * dy));
}

double pointTriDist(const Quantizer &q, const P1Triangle &t, double x, double y)
{
  const double ax = q.toWorldX(t.a.x), ay = q.toWorldY(t.a.y);
  const double bx = q.toWorldX(t.b.x), by = q.toWorldY(t.b.y);
  const double cx = q.toWorldX(t.c.x), cy = q.toWorldY(t.c.y);
  const double s = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
  const double s1 = (bx - x) * (cy - y) - (by - y) * (cx - x);
  const double s2 = (cx - x) * (ay - y) - (cy - y) * (ax - x);
  const double s3 = (ax - x) * (by - y) - (ay - y) * (bx - x);
  if (s != 0.0 && ((s1 >= 0.0 && s2 >= 0.0 && s3 >= 0.0) || (s1 <= 0.0 && s2 <= 0.0 && s3 <= 0.0)))
  {
    return 0.0;
  }
  return std::min(
      {pointSegDist(x, y, ax, ay, bx, by), pointSegDist(x, y, bx, by, cx, cy), pointSegDist(x, y, cx, cy, ax, ay)});
}

// Owner face of a site on the live mesh: nearest level-straddling face; ties prefer the thinner face.
int ownerFaceForSite(const LiveCdt &tin, const Quantizer &q, const Site &site, double &bestDist)
{
  double best = 1e300;
  double bestNarrow = -1.0;
  int bestFace = -1;
  for (int f = 0; f < tin.faceCount(); ++f)
  {
    const P1Triangle t = tin.faceP1(f);
    const double zmin = std::min({t.za, t.zb, t.zc});
    const double zmax = std::max({t.za, t.zb, t.zc});
    if (site.level < zmin - 1e-9 || site.level > zmax + 1e-9)
    {
      continue;
    }
    const double d = pointTriDist(q, t, site.x, site.y);
    const double narrow = shapeOf(q, t).narrow;
    if (d < best - 1e-6 || (std::fabs(d - best) <= 1e-6 && narrow > bestNarrow))
    {
      best = d;
      bestNarrow = narrow;
      bestFace = f;
    }
  }
  bestDist = best;
  return bestFace;
}

struct CavityFace
{
  P1Triangle tri;
  double weight = 0.0;
};

void addCavityFaces(const LiveCdt &tin, const Quantizer &q, int owner, std::vector<CavityFace> &out)
{
  const Triangle ot = tin.face(owner);
  std::set<int> verts = {ot.a, ot.b, ot.c};
  for (int hop = 0; hop < 2; ++hop)
  {
    const std::vector<int> current(verts.begin(), verts.end());
    for (const int v : current)
    {
      for (const int w : tin.ringVertices(v))
      {
        verts.insert(w);
      }
    }
  }
  std::set<int> faces;
  for (const int v : verts)
  {
    for (const int f : tin.incidentFaces(v))
    {
      faces.insert(f);
    }
  }
  for (const int f : faces)
  {
    const P1Triangle t = tin.faceP1(f);
    const double w = shapeOf(q, t).narrow;
    if (w > 0.0)
    {
      out.push_back(CavityFace{t, w});
    }
  }
}

bool insideCircum(const Point &a, const Point &b, const Point &c, const Point &p)
{
  const int o = orient2d(a, b, c);
  if (o > 0)
  {
    return inCircle(a, b, c, p) > 0;
  }
  if (o < 0)
  {
    return inCircle(b, a, c, p) > 0;
  }
  return false;
}

double destroyedWeight(const std::vector<CavityFace> &cav, const Point &p)
{
  double sum = 0.0;
  for (const CavityFace &cf : cav)
  {
    if (insideCircum(cf.tri.a, cf.tri.b, cf.tri.c, p))
    {
      sum += cf.weight;
    }
  }
  return sum;
}

struct CandidateScore
{
  double destroyed = -1.0;
  double maxAngle = 1e300;
  double minAngle = -1e300;
  Point p{};
};

bool betterScore(const CandidateScore &a, const CandidateScore &b)
{
  constexpr double eps = 1e-9;
  if (a.destroyed > b.destroyed + eps)
  {
    return true;
  }
  if (std::fabs(a.destroyed - b.destroyed) > eps)
  {
    return false;
  }
  if (a.maxAngle < b.maxAngle - eps)
  {
    return true;
  }
  if (std::fabs(a.maxAngle - b.maxAngle) > eps)
  {
    return false;
  }
  if (a.minAngle > b.minAngle + eps)
  {
    return true;
  }
  return a.p.x < b.p.x || (a.p.x == b.p.x && a.p.y < b.p.y);
}

double childMaxAngle(const Quantizer &q, const P1Triangle &t, const Point &p)
{
  const P1Triangle t1{p, t.b, t.c, 0.0, 0.0, 0.0};
  const P1Triangle t2{t.a, p, t.c, 0.0, 0.0, 0.0};
  const P1Triangle t3{t.a, t.b, p, 0.0, 0.0, 0.0};
  return std::max({shapeOf(q, t1).maxAngle, shapeOf(q, t2).maxAngle, shapeOf(q, t3).maxAngle});
}

double childMinAngle(const Quantizer &q, const P1Triangle &t, const Point &p)
{
  const P1Triangle t1{p, t.b, t.c, 0.0, 0.0, 0.0};
  const P1Triangle t2{t.a, p, t.c, 0.0, 0.0, 0.0};
  const P1Triangle t3{t.a, t.b, p, 0.0, 0.0, 0.0};
  return std::min({shapeOf(q, t1).minAngle, shapeOf(q, t2).minAngle, shapeOf(q, t3).minAngle});
}

std::optional<Point> chooseForcedPoint(const LiveCdt &tin, const Quantizer &q, int owner,
                                       const std::vector<CavityFace> &cav, double spacingM, double &bestDestroyed)
{
  const P1Triangle t = tin.faceP1(owner);
  const Point corners[3] = {t.a, t.b, t.c};
  std::set<std::pair<std::int64_t, std::int64_t>> seen;
  std::optional<CandidateScore> best;
  constexpr int kGrid = 10;
  for (int i = 1; i < kGrid; ++i)
  {
    for (int j = 1; j < kGrid - i; ++j)
    {
      const int k = kGrid - i - j;
      const double x = (i * static_cast<double>(corners[0].x) + j * static_cast<double>(corners[1].x) +
                        k * static_cast<double>(corners[2].x)) /
                       kGrid;
      const double y = (i * static_cast<double>(corners[0].y) + j * static_cast<double>(corners[1].y) +
                        k * static_cast<double>(corners[2].y)) /
                       kGrid;
      const Point p{static_cast<std::int64_t>(std::llround(x)), static_cast<std::int64_t>(std::llround(y))};
      if (!seen.insert({p.x, p.y}).second || !strictlyInsideTriangle(t.a, t.b, t.c, p))
      {
        continue;
      }
      const double dmin =
          std::min({std::hypot(q.toWorldX(p.x) - q.toWorldX(t.a.x), q.toWorldY(p.y) - q.toWorldY(t.a.y)),
                    std::hypot(q.toWorldX(p.x) - q.toWorldX(t.b.x), q.toWorldY(p.y) - q.toWorldY(t.b.y)),
                    std::hypot(q.toWorldX(p.x) - q.toWorldX(t.c.x), q.toWorldY(p.y) - q.toWorldY(t.c.y))});
      if (dmin < spacingM)
      {
        continue;
      }
      const CandidateScore s{destroyedWeight(cav, p), childMaxAngle(q, t, p), childMinAngle(q, t, p), p};
      if (!best.has_value() || betterScore(s, *best))
      {
        best = s;
      }
    }
  }
  if (!best.has_value())
  {
    return std::nullopt;
  }
  bestDestroyed = best->destroyed;
  return best->p;
}

int makeForcedCandidate(const LiveCdt &tin, const Quantizer &q, const Site &site, int &ownerOut, double &distOut,
                        double &destroyedOut, InsertCandidate &cand)
{
  const int owner = ownerFaceForSite(tin, q, site, distOut);
  if (owner < 0)
  {
    return -1;
  }
  const P1Triangle t = tin.faceP1(owner);
  const double spacingM = std::max(0.05 * minEdgeWorld(q, t), 1e-3);
  std::vector<CavityFace> cav;
  addCavityFaces(tin, q, owner, cav);
  const std::optional<Point> p = chooseForcedPoint(tin, q, owner, cav, spacingM, destroyedOut);
  if (!p.has_value())
  {
    ownerOut = owner;
    return -2;
  }
  const double z = std::clamp(baryDepth(t, *p), std::min({t.za, t.zb, t.zc}), std::max({t.za, t.zb, t.zc}));
  cand.kind = InsertKind::CoarseFace;
  cand.owner = owner;
  cand.ownerVersion = tin.version(owner);
  cand.point = InsertPoint{*p, z};
  cand.bracketLo = std::min({t.za, t.zb, t.zc});
  cand.bracketHi = std::max({t.za, t.zb, t.zc});
  cand.benefitM = 1e12;
  cand.priority = meanEdgeWorld(q, t);
  cand.meanEdgeM = meanEdgeWorld(q, t);
  cand.targetM = spacingM;
  cand.spacingM = spacingM;
  cand.rank = 1e12;
  cand.forced = true;
  ownerOut = owner;
  return 0;
}

int runForced(const SparseChart &chart, const char *sitesPath, const char *outPath)
{
  std::vector<Site> sites;
  if (!readSites(sitesPath, sites))
  {
    std::fprintf(stderr, "wrinkle_lab: cannot read sites %s\n", sitesPath);
    return 2;
  }
  const SchedulerParams params = baselineParams();
  const CdtInput in = cdtInputFromChart(chart);
  const Quantizer q = quantizerFromChart(chart);
  ChartEvidence evidence(chart, in, params);
  std::vector<EvidenceSource> sources = evidence.sources();
  std::size_t nextSite = 0;
  EvidenceSource forcedSource;
  forcedSource.kind = InsertKind::CoarseFace;
  forcedSource.poll = [&](const LiveCdt &tin, const CandidateGate &gate) -> std::optional<InsertCandidate>
  {
    if (nextSite >= sites.size())
    {
      return std::nullopt;
    }
    InsertCandidate cand;
    int owner = -1;
    double dist = 0.0;
    double destroyed = 0.0;
    const int rc = makeForcedCandidate(tin, q, sites[nextSite], owner, dist, destroyed, cand);
    const Site s = sites[nextSite];
    if (rc != 0)
    {
      std::fprintf(stderr, "wrinkle_lab forced %s rc=%d owner=%d\n", s.tag.c_str(), rc, owner);
      ++nextSite;
      return std::nullopt;
    }
    const RejectReason reason = gate(cand);
    const P1Triangle t = tin.faceP1(owner);
    const FaceShape sh = shapeOf(q, t);
    std::fprintf(stderr,
                 "wrinkle_lab forced %s owner=%d dist=%.1f p=(%.1f,%.1f) z=%.3f bracket=[%.3f,%.3f] "
                 "spacing=%.2f destroyed=%.3f face minA=%.1f maxA=%.1f meanE=%.1f gate=%s\n",
                 s.tag.c_str(), owner, dist, q.toWorldX(cand.point.p.x), q.toWorldY(cand.point.p.y), cand.point.z,
                 cand.bracketLo, cand.bracketHi, cand.spacingM, destroyed, sh.minAngle, sh.maxAngle,
                 meanEdgeWorld(q, t), rejectReasonName(reason));
    if (reason != RejectReason::None)
    {
      ++nextSite;
      return std::nullopt;
    }
    ++nextSite;
    return cand;
  };
  sources.push_back(forcedSource);
  InsertScheduler sched(in, sources, chart, params);
  sched.run();
  CanonicalSurface surface;
  surface.tin = sched.tin();
  surface.input = sched.input();
  surface.originalNodeCount = sched.originalNodeCount();
  surface.stats = sched.stats();
  surface.audit = sched.audit();
  std::fprintf(stderr, "wrinkle_lab forced inserted=%d forced=%d sites=%zu\n", sched.stats().inserted,
               sched.stats().insertedForced, sites.size());
  writeSurfaceIso(chart, surface.tin, outPath);
  return 0;
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "usage: wrinkle_lab flip <chart> <minGain> <out.iso> [alignWeight]\n"
                         "       wrinkle_lab forced <chart> <sites.tsv> <out.iso>\n");
    return 2;
  }
  const std::string mode = argv[1];
  const SparseChart chart = readChart(argv[2]);
  if (mode == "flip")
  {
    if (argc < 5)
    {
      return 2;
    }
    const double minGain = std::atof(argv[3]);
    const double align = argc > 5 ? std::atof(argv[5]) : 0.0;
    return runFlip(chart, minGain, align, argv[4]);
  }
  if (mode == "forced")
  {
    return runForced(chart, argv[3], argv[4]);
  }
  std::fprintf(stderr, "wrinkle_lab: unknown mode %s\n", mode.c_str());
  return 2;
}
