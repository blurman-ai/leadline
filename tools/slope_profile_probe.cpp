// SLOPE PROFILE PROBE (#195 step 1): read depth evidence along a local slope-line section instead of
// as a radial pull. At each query point the tool orients a section from the shallow bracketing rung
// toward the deep one, prints the charted contour crossings as (depth -> position) anchors, projects
// nearby cartographic soundings onto the same section, and compares three profiles at s=0:
//   base  = piecewise-linear monotone position profile through charted contour crossings only;
//   warp  = the same positional profile with soundings added as isobath-position evidence;
//   product depths = naive/canonical P1 samples, plus truth where an independent validation source exists.
// The probe deliberately does not modify any surface. stdout is the промер; TSV rows are for plotting.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "densify.h"
#include "geomorph/contour_graph.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/insert_generators.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "validate/lab_scene.h"

using namespace leadline;

namespace
{

struct Vec
{
  double x = 0.0;
  double y = 0.0;
};

struct Args
{
  std::string chartPath;
  std::string scene;
  std::vector<Vec> at;
  std::string truthChartPath;
  std::string rowsPrefix;
  double lengthM = 4000.0;
  double corridorM = 300.0;
  double stepM = 25.0;
  double truthRadiusM = 30.0;
  double powerRadiusM = 0.0;
  bool haveDir = false;
  Vec forcedDir;
};

struct Georef
{
  double lon0 = 0.0;
  double lat0 = 0.0;
  double mx = 1.0;
  double my = 1.0;
};

struct Affine
{
  double sx = 1.0;
  double tx = 0.0;
  double sy = 1.0;
  double ty = 0.0;
};

struct Anchor
{
  double depth = 0.0;
  double s = 0.0;
  double lateral = 0.0;
  double wx = 0.0;
  double wy = 0.0;
  char kind = '?';
  int index = -1;
};

struct ProfileSet
{
  std::vector<Anchor> base;
  std::vector<Anchor> warp;
  bool baseMono = false;
  bool warpMono = false;
};

struct SceneData
{
  SparseChart chart;
  Quantizer quant = Quantizer(1.0, 0.0, 0.0);
  SurfaceBuild naive;
  SurfaceBuild canonical;
  Dcel naiveDcel;
  Dcel canonicalDcel;
  std::optional<TruthField> truth;
};

double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y; }
double cross(Vec a, Vec b) { return a.x * b.y - a.y * b.x; }
double len(Vec a) { return std::hypot(a.x, a.y); }
Vec sub(Vec a, Vec b) { return {a.x - b.x, a.y - b.y}; }
Vec mul(Vec a, double k) { return {a.x * k, a.y * k}; }

Vec worldOf(const Quantizer &q, Point p) { return {q.toWorldX(p.x), q.toWorldY(p.y)}; }

void usage(const char *prog)
{
  std::fprintf(stderr,
               "usage: %s (--chart PATH | --scene v1) --at X Y [--at X Y ...] [options]\n"
               "options: --truth-chart PATH --rows PREFIX --length M --corridor M --step M --truth-radius M\n",
               prog);
}

bool parseArgs(int argc, char **argv, Args &a)
{
  for (int i = 1; i < argc; ++i)
  {
    const std::string s = argv[i];
    if (s == "--chart" && i + 1 < argc)
      a.chartPath = argv[++i];
    else if (s == "--scene" && i + 1 < argc)
      a.scene = argv[++i];
    else if (s == "--truth-chart" && i + 1 < argc)
      a.truthChartPath = argv[++i];
    else if (s == "--rows" && i + 1 < argc)
      a.rowsPrefix = argv[++i];
    else if (s == "--at" && i + 2 < argc)
    {
      a.at.push_back({std::atof(argv[i + 1]), std::atof(argv[i + 2])});
      i += 2;
    }
    else if (s == "--dir" && i + 2 < argc)
    {
      a.forcedDir = {std::atof(argv[i + 1]), std::atof(argv[i + 2])};
      a.haveDir = true;
      i += 2;
    }
    else if (s == "--length" && i + 1 < argc)
      a.lengthM = std::atof(argv[++i]);
    else if (s == "--corridor" && i + 1 < argc)
      a.corridorM = std::atof(argv[++i]);
    else if (s == "--step" && i + 1 < argc)
      a.stepM = std::atof(argv[++i]);
    else if (s == "--truth-radius" && i + 1 < argc)
      a.truthRadiusM = std::atof(argv[++i]);
    else if (s == "--power-radius" && i + 1 < argc)
      a.powerRadiusM = std::atof(argv[++i]);
    else
      return false;
  }
  return !a.at.empty() && (!a.chartPath.empty() != !a.scene.empty()) && a.lengthM > 0.0 && a.stepM > 0.0;
}

bool readGeoref(const std::string &path, Georef &g)
{
  std::ifstream in(path);
  std::string line;
  if (!std::getline(in, line))
    return false;
  const std::size_t pos = line.find("GEOREF");
  if (pos == std::string::npos)
    return false;
  return std::sscanf(line.c_str() + pos, "GEOREF lon0=%lf lat0=%lf mx=%lf my=%lf", &g.lon0, &g.lat0, &g.mx, &g.my) == 4;
}

Affine truthToCoarse(const Georef &c, const Georef &t)
{
  Affine a;
  a.sx = c.mx / t.mx;
  a.tx = (t.lon0 - c.lon0) * 1e-7 * c.mx;
  a.sy = c.my / t.my;
  a.ty = (t.lat0 - c.lat0) * 1e-7 * c.my;
  return a;
}

SceneData loadScene(const Args &a)
{
  SceneData out;
  if (!a.scene.empty())
  {
    // v1 must use the same generalized chart as the product regression pin: buildLabScene("v1") keeps
    // the raw dense fabrication contours for older estimator labs, which makes the canonical scheduler
    // the wrong (and needlessly slow) population for this probe.
    const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
    TruthField truth = sampleSeabed(SeabedParams{}, spec);
    Stage4Mesh mesh = buildStage4Mesh(truth, 3125.0);
    out.chart = mesh.chart;
    out.quant = mesh.quant;
    out.truth = std::move(truth);
  }
  else
  {
    out.chart = readChart(a.chartPath);
    out.quant = Quantizer(out.chart.scaleX, out.chart.scaleY, out.chart.originX, out.chart.originY);
  }
  out.naive = buildSurface(out.chart, surface::SurfaceMethod::Naive, SurfaceParams{});
  out.canonical = buildSurface(out.chart, surface::SurfaceMethod::Canonical, SurfaceParams{});
  out.naiveDcel = buildDcel(out.naive.tin.ct);
  out.canonicalDcel = buildDcel(out.canonical.tin.ct);
  return out;
}

std::optional<double> sampleSurface(const SurfaceBuild &surface, const Dcel &dcel, const Quantizer &q, Vec w)
{
  return sampleDepth(surface.tin, dcel, q.toGrid(w.x, w.y), 0);
}

std::vector<Anchor> truthSoundings(const Args &a, const SparseChart &coarse)
{
  std::vector<Anchor> out;
  if (a.truthChartPath.empty())
    return out;
  Georef cg;
  Georef tg;
  if (!readGeoref(a.chartPath, cg) || !readGeoref(a.truthChartPath, tg))
    return out;
  const SparseChart truth = readChart(a.truthChartPath);
  const Affine aff = truthToCoarse(cg, tg);
  int index = 0;
  for (const Sounding &s : truth.soundings)
  {
    Anchor r;
    r.wx = aff.sx * (static_cast<double>(s.pos.x) / truth.scaleX) + aff.tx;
    r.wy = aff.sy * (static_cast<double>(s.pos.y) / truth.scaleY) + aff.ty;
    r.depth = s.depth;
    r.kind = 'T';
    r.index = index++;
    out.push_back(r);
  }
  (void)coarse;
  return out;
}

Vec initialDirection(const SceneData &scene, const LevelLines &ll, Vec p)
{
  const Point gp = scene.quant.toGrid(p.x, p.y);
  const auto z = sampleSurface(scene.naive, scene.naiveDcel, scene.quant, p);
  int i1 = -1;
  if (z.has_value())
    i1 = rungPairAt(ll, *z);
  if (i1 < 0 && !ll.levels.empty())
    i1 = z.has_value() && *z > ll.levels.back() ? static_cast<int>(ll.levels.size()) - 2 : 0;
  if (i1 >= 0 && i1 + 1 < static_cast<int>(ll.levels.size()))
  {
    const std::array<double, 2> pg{static_cast<double>(gp.x), static_cast<double>(gp.y)};
    std::array<double, 2> q1{};
    std::array<double, 2> q2{};
    if (ll.nearestOnRung(i1, pg, q1) && ll.nearestOnRung(i1 + 1, pg, q2))
    {
      const Vec a{(q1[0] - gp.x) / scene.quant.scaleX(), (q1[1] - gp.y) / scene.quant.scaleY()};
      const Vec b{(q2[0] - gp.x) / scene.quant.scaleX(), (q2[1] - gp.y) / scene.quant.scaleY()};
      const Vec d{b.x - a.x, b.y - a.y};
      const double n = len(d);
      if (n > 1e-9)
        return mul(d, 1.0 / n);
    }
  }
  (void)gp;
  return {0.0, 1.0};
}

bool lineSegmentHit(Vec p, Vec dir, Vec a, Vec b, double &s, double &u)
{
  const Vec r = sub(b, a);
  const double den = cross(dir, r);
  if (std::fabs(den) < 1e-12)
    return false;
  const Vec pa = sub(p, a);
  s = -cross(pa, r) / den;
  u = -cross(pa, dir) / den;
  return u >= 0.0 && u <= 1.0;
}

std::vector<Anchor> contourHits(const SparseChart &chart, const Quantizer &quant, Vec p, Vec dir, double halfLen)
{
  std::vector<Anchor> out;
  int index = 0;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &seg : c.segments)
    {
      const Vec a = worldOf(quant, seg.a);
      const Vec b = worldOf(quant, seg.b);
      const Vec endA{p.x - dir.x * halfLen, p.y - dir.y * halfLen};
      const Vec endB{p.x + dir.x * halfLen, p.y + dir.y * halfLen};
      const double minX = std::min(endA.x, endB.x) - 1.0;
      const double maxX = std::max(endA.x, endB.x) + 1.0;
      const double minY = std::min(endA.y, endB.y) - 1.0;
      const double maxY = std::max(endA.y, endB.y) + 1.0;
      if (std::max(a.x, b.x) < minX || std::min(a.x, b.x) > maxX || std::max(a.y, b.y) < minY ||
          std::min(a.y, b.y) > maxY)
        continue;
      double s = 0.0;
      double u = 0.0;
      if (!lineSegmentHit(p, dir, a, b, s, u) || std::fabs(s) > halfLen)
        continue;
      Anchor hit;
      hit.depth = c.level;
      hit.s = s;
      hit.wx = p.x + dir.x * s;
      hit.wy = p.y + dir.y * s;
      hit.kind = 'C';
      hit.index = index++;
      out.push_back(hit);
    }
  }
  std::sort(out.begin(), out.end(),
            [](const Anchor &a, const Anchor &b) { return a.depth != b.depth ? a.depth < b.depth : a.s < b.s; });
  return out;
}

double depthSlopeSign(const std::vector<Anchor> &hits)
{
  double sum = 0.0;
  for (std::size_t i = 0; i + 1 < hits.size(); ++i)
    for (std::size_t j = i + 1; j < hits.size(); ++j)
      sum += (hits[j].depth - hits[i].depth) * (hits[j].s - hits[i].s);
  return sum;
}

std::vector<Anchor> selectedContourAnchors(const std::vector<Anchor> &hits)
{
  std::map<double, Anchor> byLevel;
  for (const Anchor &h : hits)
  {
    const auto it = byLevel.find(h.depth);
    if (it == byLevel.end() || std::fabs(h.s) < std::fabs(it->second.s))
      byLevel[h.depth] = h;
  }
  std::vector<Anchor> out;
  for (const auto &kv : byLevel)
    out.push_back(kv.second);
  return out;
}

bool positionsMonotone(const std::vector<Anchor> &anchors, double tol)
{
  for (std::size_t i = 1; i < anchors.size(); ++i)
    if (anchors[i].s + tol < anchors[i - 1].s)
      return false;
  return anchors.size() >= 2;
}

std::vector<Anchor> soundingAnchors(const SparseChart &chart, const Quantizer &quant, Vec p, Vec dir, const Args &args)
{
  std::vector<Anchor> out;
  int index = 0;
  for (const Sounding &snd : chart.soundings)
  {
    if (snd.role != SoundingRole::Cartographic)
      continue;
    const Vec w = worldOf(quant, snd.pos);
    const Vec r = sub(w, p);
    const double s = dot(r, dir);
    const double lateral = cross(dir, r);
    if (std::fabs(s) > args.lengthM * 0.5 || std::fabs(lateral) > args.corridorM)
      continue;
    out.push_back({snd.depth, s, lateral, w.x, w.y, 'S', index});
    ++index;
  }
  return out;
}

ProfileSet buildProfiles(const std::vector<Anchor> &hits, const std::vector<Anchor> &soundings)
{
  ProfileSet out;
  out.base = selectedContourAnchors(hits);
  out.warp = out.base;
  out.warp.insert(out.warp.end(), soundings.begin(), soundings.end());
  const auto byDepth = [](const Anchor &a, const Anchor &b)
  { return a.depth != b.depth ? a.depth < b.depth : a.s < b.s; };
  std::sort(out.base.begin(), out.base.end(), byDepth);
  std::sort(out.warp.begin(), out.warp.end(), byDepth);
  out.baseMono = positionsMonotone(out.base, 1.0);
  out.warpMono = positionsMonotone(out.warp, 1.0);
  return out;
}

std::optional<double> evalDepthAtS(const std::vector<Anchor> &anchors, double s, bool allowEvidenceExtrapolation)
{
  if (anchors.size() < 2 || !positionsMonotone(anchors, 1.0))
    return std::nullopt;
  std::vector<Anchor> byS = anchors;
  std::sort(byS.begin(), byS.end(), [](const Anchor &a, const Anchor &b) { return a.s < b.s; });
  std::size_t k = 0;
  bool extrapolated = false;
  if (s <= byS.front().s)
  {
    k = 0;
    extrapolated = s < byS.front().s;
  }
  else if (s >= byS.back().s)
  {
    k = byS.size() - 2;
    extrapolated = s > byS.back().s;
  }
  else
  {
    while (k + 1 < byS.size() && byS[k + 1].s < s)
      ++k;
  }
  // A contour-only end is the chart information boundary: extrapolating it would invent amplitude.
  // A sounding end is measured continuation evidence, so the probe may continue that local monotone
  // slope and prints the resulting depth as an explicit evidence extrapolation.
  if (extrapolated && (!allowEvidenceExtrapolation || (byS.front().kind != 'S' && byS.back().kind != 'S')))
    return std::nullopt;
  const Anchor a = byS[k];
  const Anchor b = byS[k + 1];
  if (std::fabs(b.s - a.s) < 1e-12)
    return std::nullopt;
  const double t = (s - a.s) / (b.s - a.s);
  return a.depth + t * (b.depth - a.depth);
}

std::optional<double> nearestTruth(const std::vector<Anchor> &truth, Vec p, double radiusM, double *distOut)
{
  double best = radiusM;
  std::optional<double> z;
  for (const Anchor &t : truth)
  {
    const double d = std::hypot(t.wx - p.x, t.wy - p.y);
    if (d <= best)
    {
      best = d;
      z = t.depth;
    }
  }
  if (distOut)
    *distOut = z.has_value() ? best : -1.0;
  return z;
}

void projectTruth(std::vector<Anchor> &truth, Vec p, Vec dir, const Args &args)
{
  for (Anchor &t : truth)
  {
    const Vec r{t.wx - p.x, t.wy - p.y};
    t.s = dot(r, dir);
    t.lateral = cross(dir, r);
    if (std::fabs(t.s) > args.lengthM * 0.5 || std::fabs(t.lateral) > args.corridorM)
      t.index = -2;
  }
}

void writeRows(const std::string &path, const SceneData &scene, Vec p, Vec dir, const ProfileSet &profiles,
               const Args &args, const std::vector<Anchor> &truth)
{
  std::ofstream out(path);
  out << "s\twx\twy\tnaive\tcanonical\tbase\twarp\ttruth\n";
  const int n = static_cast<int>(std::ceil(args.lengthM / args.stepM));
  for (int i = 0; i <= n; ++i)
  {
    const double s = -0.5 * args.lengthM + i * args.stepM;
    const Vec w{p.x + dir.x * s, p.y + dir.y * s};
    const auto zn = sampleSurface(scene.naive, scene.naiveDcel, scene.quant, w);
    const auto zc = sampleSurface(scene.canonical, scene.canonicalDcel, scene.quant, w);
    const auto zb = evalDepthAtS(profiles.base, s, false);
    const auto zw = evalDepthAtS(profiles.warp, s, true);
    std::optional<double> zt;
    if (scene.truth.has_value())
      zt = seabedDepth(SeabedParams{}, w.x, w.y);
    out << s << '\t' << w.x << '\t' << w.y << '\t' << (zn ? *zn : -999) << '\t' << (zc ? *zc : -999) << '\t'
        << (zb ? *zb : -999) << '\t' << (zw ? *zw : -999) << '\t' << (zt ? *zt : -999) << '\n';
  }
  std::ofstream anc(path + ".anchors.tsv");
  anc << "kind\tdepth\ts\tlateral\twx\twy\tindex\n";
  for (const Anchor &a : profiles.warp)
    anc << a.kind << '\t' << a.depth << '\t' << a.s << '\t' << a.lateral << '\t' << a.wx << '\t' << a.wy << '\t'
        << a.index << '\n';
  for (const Anchor &t : truth)
    if (t.index != -2)
      anc << 'T' << '\t' << t.depth << '\t' << t.s << '\t' << t.lateral << '\t' << t.wx << '\t' << t.wy << '\t'
          << t.index << '\n';
}

struct PowerWarp
{
  bool ok = false;
  bool mono = false;
  int used = 0;
  int total = 0;
  double p = 1.0;
  double u = -1.0;
  double zBase = 0.0;
  double zWarp = 0.0;
  std::vector<Anchor> controls;
};

double interpWarpR(const std::vector<Anchor> &controls, double u)
{
  if (u <= 0.0)
    return 0.0;
  if (u >= 1.0)
    return 1.0;
  double pu = 0.0;
  double pr = 0.0;
  for (const Anchor &c : controls)
  {
    if (u <= c.s)
    {
      const double du = c.s - pu;
      const double a = du > 1e-12 ? (u - pu) / du : 0.0;
      return pr + a * (c.depth - pr);
    }
    pu = c.s;
    pr = c.depth;
  }
  const double du = 1.0 - pu;
  const double a = du > 1e-12 ? (u - pu) / du : 1.0;
  return pr + a * (1.0 - pr);
}

PowerWarp powerWarpAt(const SparseChart &chart, const LevelLines &ll, const Quantizer &q, int i1, Vec p,
                      const std::vector<StripPowerCal> &cal, double radiusOverride)
{
  PowerWarp out;
  if (i1 < 0 || i1 + 1 >= static_cast<int>(ll.levels.size()) || static_cast<std::size_t>(i1) >= cal.size())
    return out;
  const Point gp = q.toGrid(p.x, p.y);
  const double width = strip_detail::stripWidthM(ll, i1, i1 + 1, gp, q);
  if (width <= 0.0)
    return out;
  const double l1 = ll.levels[static_cast<std::size_t>(i1)];
  const double l2 = ll.levels[static_cast<std::size_t>(i1 + 1)];
  out.p = localPowerAt(cal[static_cast<std::size_t>(i1)], p.x, p.y, width);
  out.u = worldStripU(ll, i1, i1 + 1, gp, q);
  if (out.u <= 0.0 || out.u >= 1.0)
    return out;
  const double radius = radiusOverride > 0.0 ? radiusOverride : std::max(2.0 * width, 2000.0);
  for (const Sounding &snd : chart.soundings)
  {
    if (snd.role != SoundingRole::Cartographic || snd.depth <= l1 || snd.depth >= l2)
      continue;
    const Vec w{q.toWorldX(snd.pos.x), q.toWorldY(snd.pos.y)};
    ++out.total;
    if (std::hypot(w.x - p.x, w.y - p.y) > radius)
      continue;
    const double u = worldStripU(ll, i1, i1 + 1, snd.pos, q);
    const double t = (snd.depth - l1) / (l2 - l1);
    if (u <= 0.02 || u >= 0.98 || t <= 0.02 || t >= 0.98)
      continue;
    Anchor c;
    c.depth = std::pow(t, 1.0 / out.p); // desired base-profile coordinate r at observed position u
    c.s = u;                            // observed normalized position
    c.lateral = std::hypot(w.x - p.x, w.y - p.y);
    c.wx = w.x;
    c.wy = w.y;
    c.kind = 'P';
    c.index = out.used++;
    out.controls.push_back(c);
  }
  std::sort(out.controls.begin(), out.controls.end(), [](const Anchor &a, const Anchor &b) { return a.s < b.s; });
  out.mono = true;
  for (std::size_t i = 1; i < out.controls.size(); ++i)
    if (out.controls[i].depth < out.controls[i - 1].depth - 1e-9)
      out.mono = false;
  out.zBase = l1 + (l2 - l1) * std::pow(out.u, out.p);
  if (!out.controls.empty() && out.mono)
  {
    const double r = interpWarpR(out.controls, out.u);
    out.zWarp = l1 + (l2 - l1) * std::pow(r, out.p);
    out.ok = true;
  }
  return out;
}

void printAnchorTable(const ProfileSet &profiles)
{
  std::printf("ANCHORS depth kind s lateral wx wy\n");
  std::vector<Anchor> rows = profiles.warp;
  std::sort(rows.begin(), rows.end(), [](const Anchor &a, const Anchor &b) { return a.s < b.s; });
  for (const Anchor &a : rows)
    std::printf("  %8.2f %c %9.1f %8.1f %10.1f %10.1f\n", a.depth, a.kind, a.s, a.lateral, a.wx, a.wy);
}

void probeOne(const SceneData &scene, const LevelLines &ll, const Args &args, const std::vector<Anchor> &truthIn,
              int queryIndex, Vec p)
{
  Vec dir = args.haveDir ? mul(args.forcedDir, 1.0 / len(args.forcedDir)) : initialDirection(scene, ll, p);
  std::vector<Anchor> hits = contourHits(scene.chart, scene.quant, p, dir, args.lengthM * 0.5);
  if (depthSlopeSign(hits) < 0.0)
  {
    dir = mul(dir, -1.0);
    hits = contourHits(scene.chart, scene.quant, p, dir, args.lengthM * 0.5);
  }
  const std::vector<Anchor> sndAll = soundingAnchors(scene.chart, scene.quant, p, dir, args);
  std::vector<Anchor> truth = truthIn;
  projectTruth(truth, p, dir, args);
  const auto zn = sampleSurface(scene.naive, scene.naiveDcel, scene.quant, p);
  // The warp question is local to the strip being interrogated. Soundings far outside the bracket
  // belong to other rungs/other slope-line segments; mixing them into one global ordering conflates
  // real line curvature and neighbouring features with the local hypothesis under test.
  double evidenceLo = 0.0;
  double evidenceHi = std::numeric_limits<double>::infinity();
  if (zn.has_value() && !ll.levels.empty())
  {
    const int pair = rungPairAt(ll, *zn);
    if (pair >= 0 && static_cast<std::size_t>(pair + 1) == ll.levels.size() - 1 &&
        std::fabs(*zn - ll.levels.back()) < 1e-9)
    {
      evidenceLo = ll.levels.back();
    }
    else if (pair >= 0)
    {
      evidenceLo = ll.levels[static_cast<std::size_t>(pair)];
      evidenceHi = ll.levels[static_cast<std::size_t>(pair + 1)];
    }
    else if (*zn >= ll.levels.back())
    {
      evidenceLo = ll.levels.back();
    }
    else
    {
      evidenceHi = ll.levels.front();
    }
  }
  std::vector<Anchor> snd;
  for (const Anchor &a : sndAll)
    if (a.depth >= evidenceLo && a.depth <= evidenceHi)
      snd.push_back(a);
  const ProfileSet profiles = buildProfiles(hits, snd);
  const auto zc = sampleSurface(scene.canonical, scene.canonicalDcel, scene.quant, p);
  const auto zb = evalDepthAtS(profiles.base, 0.0, false);
  const auto zw = evalDepthAtS(profiles.warp, 0.0, true);
  std::optional<double> zt;
  double truthDist = -1.0;
  if (scene.truth.has_value())
    zt = seabedDepth(SeabedParams{}, p.x, p.y);
  else
    zt = nearestTruth(truthIn, p, args.truthRadiusM, &truthDist);
  std::printf("QUERY q=%d x=%.2f y=%.2f dir=%.4f,%.4f hits=%zu snd=%zu/%zu evdepth=[%.2f,%s] baseMono=%d warpMono=%d\n",
              queryIndex, p.x, p.y, dir.x, dir.y, hits.size(), snd.size(), sndAll.size(), evidenceLo,
              evidenceHi == std::numeric_limits<double>::infinity() ? "inf" : std::to_string(evidenceHi).c_str(),
              profiles.baseMono ? 1 : 0, profiles.warpMono ? 1 : 0);
  std::printf("Z naive=%s canonical=%s base=%s warp=%s truth=%s truthDist=%.1f\n",
              zn ? std::to_string(*zn).c_str() : "na", zc ? std::to_string(*zc).c_str() : "na",
              zb ? std::to_string(*zb).c_str() : "na", zw ? std::to_string(*zw).c_str() : "na",
              zt ? std::to_string(*zt).c_str() : "na", truthDist);
  if (zc && zb)
    std::printf("DELTA canonical-base=%+.3f canonical-warp=%+.3f warp-base=%+.3f\n", *zc - *zb,
                zw ? *zc - *zw : std::nan(""), zw && zb ? *zw - *zb : std::nan(""));
  if (zt && zb)
    std::printf("TRUTHERR naive=%+.3f canonical=%+.3f base=%+.3f warp=%+.3f\n", zn ? *zn - *zt : std::nan(""),
                zc ? *zc - *zt : std::nan(""), *zb - *zt, zw ? *zw - *zt : std::nan(""));
  const auto zref = zn;
  if (zref)
  {
    const int pair = rungPairAt(ll, *zref);
    if (pair >= 0)
    {
      const Point gp = scene.quant.toGrid(p.x, p.y);
      const HormannSample h =
          hormannAt(ll, {static_cast<double>(gp.x), static_cast<double>(gp.y)},
                    ll.levels[static_cast<std::size_t>(pair)], ll.levels[static_cast<std::size_t>(pair + 1)]);
      if (h.ok)
        std::printf("HSS strip=%.3f l1=%.2f l2=%.2f d1=%.1f d2=%.1f canonical-hss=%+.3f\n", h.lin, h.l1, h.l2, h.d1,
                    h.d2, zc ? *zc - h.lin : std::nan(""));
    }
  }
  const auto zref2 = zn;
  if (zref2)
  {
    const int pair = rungPairAt(ll, *zref2);
    const std::vector<StripPowerCal> powerCal = buildPowerCal(scene.chart, ll, scene.quant);
    const PowerWarp pw = powerWarpAt(scene.chart, ll, scene.quant, pair, p, powerCal, args.powerRadiusM);
    if (pair >= 0)
      std::printf("POWER p=%.3f u=%.3f ctrl=%d/%d mono=%d base=%.3f warp=%s canonical-base=%+.3f canonical-warp=%s\n",
                  pw.p, pw.u, pw.used, pw.total, pw.mono ? 1 : 0, pw.zBase,
                  pw.ok ? std::to_string(pw.zWarp).c_str() : "na", zc ? *zc - pw.zBase : std::nan(""),
                  pw.ok && zc ? std::to_string(*zc - pw.zWarp).c_str() : "na");
    for (const Anchor &c : pw.controls)
      std::printf("  PCTRL u=%.3f r=%.3f dist=%.1f x=%.1f y=%.1f\n", c.s, c.depth, c.lateral, c.wx, c.wy);
  }
  printAnchorTable(profiles);
  if (!args.rowsPrefix.empty())
    writeRows(args.rowsPrefix + ".q" + std::to_string(queryIndex) + ".profile.tsv", scene, p, dir, profiles, args,
              truth);
}

} // namespace

int main(int argc, char **argv)
{
  Args args;
  if (!parseArgs(argc, argv, args))
  {
    usage(argv[0]);
    return 2;
  }
  SceneData scene = loadScene(args);
  const LevelLines ll = buildLevelLines(scene.chart);
  const std::vector<Anchor> truth = truthSoundings(args, scene.chart);
  std::printf("PROBE chart=%s scene=%s queries=%zu corridor=%.1f length=%.1f canonical_detail=%s\n",
              args.chartPath.c_str(), args.scene.c_str(), args.at.size(), args.corridorM, args.lengthM,
              scene.canonical.detail.c_str());
  for (std::size_t i = 0; i < args.at.size(); ++i)
    probeOne(scene, ll, args, truth, static_cast<int>(i), args.at[i]);
  return 0;
}
