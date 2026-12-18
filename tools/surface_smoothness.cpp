// #231 lab: smoothness of the final product surface, off / chord control / curve. See surface_smoothness.h.
#include "surface_smoothness.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "chart_curve.h"
#include "chart_quantizer.h"
#include "interpolate/source_spacing.h"
#include "land_mask.h"
#include "quantizer.h"

namespace leadline::lab
{
namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kSlopeFloor = 1e-4;                         // 0.1 m per km: flatter faces have no isobath direction
constexpr std::array<double, 3> kSteps = {10.0, 25.0, 50.0}; // isobath resampling steps, metres
constexpr double kMinEdgeLenM = 2000.0;                      // cell support for crease metrics (edge length)
constexpr double kMinIsoLenM = 1000.0;                       // cell support for turning metrics (isobath length)

using CellKey = std::pair<long, long>;

struct CellAcc
{
  double w = 0.0;               // free-edge length with a defined crease
  double wTheta = 0.0;          // sum length x slope-direction turn (deg)
  double w20 = 0.0;             // length with turn > 20 deg
  double w45 = 0.0;             // length with turn > 45 deg
  double wRel = 0.0;            // sum length x relative slope-magnitude jump
  std::array<double, 3> len{};  // isobath length per resampling step
  std::array<double, 3> turn{}; // sum |turn| (deg) per step
  double energy25 = 0.0;        // sum turn^2 / step (rad^2 / m) at 25 m
};

struct VariantResult
{
  std::string name;
  std::map<CellKey, CellAcc> cells;
  std::vector<std::pair<double, double>> creases; // (turn deg, weight) over the whole chart
  std::size_t vertices = 0;
  int originalNodes = 0;
  int pointsAdded = 0;
  double seconds = 0.0;
};

struct W2
{
  double x = 0.0;
  double y = 0.0;
};

CellKey cellOf(const W2 &p, double cellM)
{
  return {static_cast<long>(std::floor(p.x / cellM)), static_cast<long>(std::floor(p.y / cellM))};
}

W2 worldOf(const Quantizer &q, double gx, double gy)
{
  return {q.originX() + gx / q.scaleX(), q.originY() + gy / q.scaleY()};
}

// --- crease of the slope across free mesh edges ---------------------------------------------------------
bool faceGradient(const std::array<W2, 3> &p, const std::array<double, 3> &z, W2 &g)
{
  const double x1 = p[1].x - p[0].x;
  const double y1 = p[1].y - p[0].y;
  const double x2 = p[2].x - p[0].x;
  const double y2 = p[2].y - p[0].y;
  const double det = x1 * y2 - x2 * y1;
  if (std::fabs(det) < 1e-9 || !std::isfinite(z[0] + z[1] + z[2]))
  {
    return false;
  }
  const double dz1 = z[1] - z[0];
  const double dz2 = z[2] - z[0];
  g = {(dz1 * y2 - dz2 * y1) / det, (dz2 * x1 - dz1 * x2) / det};
  return true;
}

struct MeshView
{
  const Triangulation &mesh;
  const std::vector<double> &depth;
  const std::vector<bool> &land;
  const Quantizer &q;
};

W2 vertexWorld(const MeshView &m, int v)
{
  const Point &p = m.mesh.vertices[static_cast<std::size_t>(v)];
  return worldOf(m.q, static_cast<double>(p.x), static_cast<double>(p.y));
}

std::vector<std::pair<bool, W2>> faceGradients(const MeshView &m)
{
  std::vector<std::pair<bool, W2>> out(m.mesh.triangles.size(), {false, W2{}});
  for (std::size_t f = 0; f < m.mesh.triangles.size(); ++f)
  {
    if (f < m.land.size() && m.land[f])
    {
      continue;
    }
    const Triangle &t = m.mesh.triangles[f];
    const std::array<int, 3> v = {t.a, t.b, t.c};
    std::array<W2, 3> p{};
    std::array<double, 3> z{};
    for (int k = 0; k < 3; ++k)
    {
      p[static_cast<std::size_t>(k)] = vertexWorld(m, v[static_cast<std::size_t>(k)]);
      z[static_cast<std::size_t>(k)] = m.depth[static_cast<std::size_t>(v[static_cast<std::size_t>(k)])];
    }
    W2 g;
    out[f] = {faceGradient(p, z, g), g};
  }
  return out;
}

std::uint64_t edgeKey(int a, int b)
{
  const auto lo = static_cast<std::uint64_t>(std::min(a, b));
  const auto hi = static_cast<std::uint64_t>(std::max(a, b));
  return (lo << 32U) | hi;
}

std::unordered_map<std::uint64_t, std::array<int, 2>> edgeFaces(const Triangulation &mesh)
{
  std::unordered_map<std::uint64_t, std::array<int, 2>> out;
  out.reserve(mesh.triangles.size() * 2);
  for (std::size_t f = 0; f < mesh.triangles.size(); ++f)
  {
    const Triangle &t = mesh.triangles[f];
    for (const auto &[a, b] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      auto it = out.try_emplace(edgeKey(a, b), std::array<int, 2>{-1, -1}).first;
      it->second[it->second[0] < 0 ? 0 : 1] = static_cast<int>(f);
    }
  }
  return out;
}

void addCrease(VariantResult &r, double cellM, const W2 &mid, double len, const W2 &g1, const W2 &g2)
{
  const double s1 = std::hypot(g1.x, g1.y);
  const double s2 = std::hypot(g2.x, g2.y);
  if (std::min(s1, s2) < kSlopeFloor)
  {
    return;
  }
  const double c = std::clamp((g1.x * g2.x + g1.y * g2.y) / (s1 * s2), -1.0, 1.0);
  const double theta = std::acos(c) * 180.0 / kPi;
  CellAcc &a = r.cells[cellOf(mid, cellM)];
  a.w += len;
  a.wTheta += len * theta;
  a.w20 += theta > 20.0 ? len : 0.0;
  a.w45 += theta > 45.0 ? len : 0.0;
  a.wRel += len * std::fabs(s1 - s2) / std::max(s1, s2);
  r.creases.emplace_back(theta, len);
}

void measureCreases(const MeshView &m, const std::vector<ConstraintSegment> &constrained, double cellM,
                    VariantResult &r)
{
  std::set<std::uint64_t> fixed;
  for (const ConstraintSegment &c : constrained)
  {
    fixed.insert(edgeKey(c.u, c.v));
  }
  const auto grad = faceGradients(m);
  for (const auto &[key, faces] : edgeFaces(m.mesh))
  {
    if (faces[1] < 0 || fixed.count(key) != 0 || !grad[static_cast<std::size_t>(faces[0])].first ||
        !grad[static_cast<std::size_t>(faces[1])].first)
    {
      continue;
    }
    const W2 a = vertexWorld(m, static_cast<int>(key >> 32U));
    const W2 b = vertexWorld(m, static_cast<int>(key & 0xffffffffU));
    addCrease(r, cellM, W2{0.5 * (a.x + b.x), 0.5 * (a.y + b.y)}, std::hypot(b.x - a.x, b.y - a.y),
              grad[static_cast<std::size_t>(faces[0])].second, grad[static_cast<std::size_t>(faces[1])].second);
  }
}

// --- turning of the product isobaths -----------------------------------------------------------------------
using GKey = std::pair<long long, long long>;

GKey gkey(double x, double y) { return {std::llround(x), std::llround(y)}; }

std::vector<std::vector<W2>> stitch(const IsoLevel &lv, const Quantizer &q)
{
  std::map<GKey, std::vector<int>> at;
  for (std::size_t i = 0; i < lv.segs.size(); ++i)
  {
    at[gkey(lv.segs[i].ax, lv.segs[i].ay)].push_back(static_cast<int>(i));
    at[gkey(lv.segs[i].bx, lv.segs[i].by)].push_back(static_cast<int>(i));
  }
  std::vector<bool> used(lv.segs.size(), false);
  std::vector<std::vector<W2>> out;
  auto walk = [&](int s0, GKey from)
  {
    std::vector<W2> line;
    GKey cur = from;
    int s = s0;
    const IsoSeg &f = lv.segs[static_cast<std::size_t>(s0)];
    line.push_back(gkey(f.ax, f.ay) == from ? worldOf(q, f.ax, f.ay) : worldOf(q, f.bx, f.by));
    while (s >= 0)
    {
      used[static_cast<std::size_t>(s)] = true;
      const IsoSeg &g = lv.segs[static_cast<std::size_t>(s)];
      const bool fwd = gkey(g.ax, g.ay) == cur;
      cur = fwd ? gkey(g.bx, g.by) : gkey(g.ax, g.ay);
      line.push_back(fwd ? worldOf(q, g.bx, g.by) : worldOf(q, g.ax, g.ay));
      const std::vector<int> &nb = at[cur];
      s = -1;
      if (nb.size() == 2)
      {
        for (const int t : nb)
        {
          s = used[static_cast<std::size_t>(t)] ? s : t;
        }
      }
    }
    out.push_back(std::move(line));
  };
  for (const auto &[k, segs] : at)
  {
    for (const int s : segs)
    {
      if (segs.size() != 2 && !used[static_cast<std::size_t>(s)])
      {
        walk(s, k);
      }
    }
  }
  for (std::size_t i = 0; i < lv.segs.size(); ++i)
  {
    if (!used[i])
    {
      walk(static_cast<int>(i), gkey(lv.segs[i].ax, lv.segs[i].ay));
    }
  }
  return out;
}

std::vector<W2> resample(const std::vector<W2> &line, double step)
{
  std::vector<W2> out{line.front()};
  double carry = 0.0;
  for (std::size_t i = 0; i + 1 < line.size(); ++i)
  {
    const double dx = line[i + 1].x - line[i].x;
    const double dy = line[i + 1].y - line[i].y;
    const double len = std::hypot(dx, dy);
    double t = step - carry;
    while (t <= len)
    {
      out.push_back(W2{line[i].x + dx * t / len, line[i].y + dy * t / len});
      t += step;
    }
    carry = len - (t - step);
  }
  return out;
}

void addTurns(const std::vector<W2> &pts, std::size_t k, double cellM, VariantResult &r)
{
  const double step = kSteps[k];
  for (std::size_t i = 1; i + 1 < pts.size(); ++i)
  {
    const double a1 = std::atan2(pts[i].y - pts[i - 1].y, pts[i].x - pts[i - 1].x);
    const double a2 = std::atan2(pts[i + 1].y - pts[i].y, pts[i + 1].x - pts[i].x);
    double d = a2 - a1;
    d = std::remainder(d, 2.0 * kPi);
    CellAcc &a = r.cells[cellOf(pts[i], cellM)];
    a.len[k] += step;
    a.turn[k] += std::fabs(d) * 180.0 / kPi;
    a.energy25 += k == 1 ? d * d / step : 0.0;
  }
}

void measureIsobaths(const std::vector<IsoLevel> &isos, const Quantizer &q, double cellM, VariantResult &r)
{
  for (const IsoLevel &lv : isos)
  {
    if (lv.level <= 0.0)
    {
      continue;
    }
    for (const std::vector<W2> &line : stitch(lv, q))
    {
      for (std::size_t k = 0; k < kSteps.size(); ++k)
      {
        const std::vector<W2> pts = resample(line, kSteps[k]);
        if (pts.size() >= 4)
        {
          addTurns(pts, k, cellM, r);
        }
      }
    }
  }
}

// --- variants ----------------------------------------------------------------------------------------------
SparseChart variantChart(const SparseChart &chart, const std::string &name, int &pointsAdded)
{
  CurveSourceStats st;
  if (name == "off")
  {
    pointsAdded = 0;
    return chart;
  }
  CurveOptions opt;
  opt.chordControl = name == "chord";
  SparseChart out = curveSourceIsobaths(chart, &st, opt);
  out.sourceSpacing = buildSourceSpacing(chart); // as the product flag does (densify.cpp)
  pointsAdded = st.pointsAdded;
  return out;
}

VariantResult measureVariant(const SparseChart &chart, const SmoothnessArgs &args, const std::string &name)
{
  VariantResult r;
  r.name = name;
  const auto t0 = std::chrono::steady_clock::now();
  const SparseChart c = variantChart(chart, name, r.pointsAdded);
  SurfaceParams params = args.params;
  params.densify.curvedSourceIsobaths = false; // the variant chart is already prepared
  const SurfaceBuild b = buildSurface(c, args.method, params);
  r.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  const Quantizer q = quantizerFromChart(c);
  const Triangulation &mesh = b.tin.ct.mesh;
  const std::vector<bool> land = b.landMask.size() == mesh.triangles.size() ? b.landMask : landFaceMask(b.tin, c);
  measureCreases(MeshView{mesh, b.tin.depth, land, q}, b.tin.ct.constrained, args.cellM, r);
  measureIsobaths(b.isobaths, q, args.cellM, r);
  r.vertices = mesh.vertices.size();
  r.originalNodes = b.originalNodeCount;
  return r;
}

// --- statistics --------------------------------------------------------------------------------------------
double weightedPct(std::vector<std::pair<double, double>> v, double p)
{
  if (v.empty())
  {
    return 0.0;
  }
  std::sort(v.begin(), v.end());
  double total = 0.0;
  for (const auto &e : v)
  {
    total += e.second;
  }
  double acc = 0.0;
  for (const auto &e : v)
  {
    acc += e.second;
    if (acc >= p * total)
    {
      return e.first;
    }
  }
  return v.back().first;
}

double median(std::vector<double> v)
{
  if (v.empty())
  {
    return 0.0;
  }
  const std::size_t n = v.size() / 2;
  std::nth_element(v.begin(), v.begin() + static_cast<std::ptrdiff_t>(n), v.end());
  return v[n];
}

struct Metric
{
  const char *name;
  bool (*has)(const CellAcc &);
  double (*value)(const CellAcc &);
};

bool hasEdges(const CellAcc &a) { return a.w >= kMinEdgeLenM; }
bool hasIso10(const CellAcc &a) { return a.len[0] >= kMinIsoLenM; }
bool hasIso25(const CellAcc &a) { return a.len[1] >= kMinIsoLenM; }
bool hasIso50(const CellAcc &a) { return a.len[2] >= kMinIsoLenM; }

const std::array<Metric, 8> kMetrics = {{
    {"crease_mean_deg", hasEdges, [](const CellAcc &a) { return a.wTheta / a.w; }},
    {"crease_share_gt20", hasEdges, [](const CellAcc &a) { return a.w20 / a.w; }},
    {"crease_share_gt45", hasEdges, [](const CellAcc &a) { return a.w45 / a.w; }},
    {"slope_jump_rel", hasEdges, [](const CellAcc &a) { return a.wRel / a.w; }},
    {"iso_turn_deg_per_km_10m", hasIso10, [](const CellAcc &a) { return 1000.0 * a.turn[0] / a.len[0]; }},
    {"iso_turn_deg_per_km_25m", hasIso25, [](const CellAcc &a) { return 1000.0 * a.turn[1] / a.len[1]; }},
    {"iso_turn_deg_per_km_50m", hasIso50, [](const CellAcc &a) { return 1000.0 * a.turn[2] / a.len[2]; }},
    {"iso_bend_energy_25m", hasIso25, [](const CellAcc &a) { return 1000.0 * a.energy25 / a.len[1]; }},
}};

struct PairStat
{
  std::size_t n = 0;
  double baseMedian = 0.0;
  double medianDiff = 0.0;
  double meanDiff = 0.0;
  double lo = 0.0;
  double hi = 0.0;
  double shareBetter = 0.0;
  double z = 0.0;
  double p = 1.0;
};

void wilcoxon(const std::vector<double> &d, PairStat &s)
{
  std::vector<std::pair<double, int>> r;
  for (const double v : d)
  {
    if (v != 0.0)
    {
      r.emplace_back(std::fabs(v), v > 0.0 ? 1 : -1);
    }
  }
  std::sort(r.begin(), r.end());
  double wPlus = 0.0;
  for (std::size_t i = 0; i < r.size();)
  {
    std::size_t j = i;
    while (j < r.size() && r[j].first == r[i].first)
    {
      ++j;
    }
    const double rank = 0.5 * static_cast<double>(i + 1 + j);
    for (std::size_t k = i; k < j; ++k)
    {
      wPlus += r[k].second > 0 ? rank : 0.0;
    }
    i = j;
  }
  const auto n = static_cast<double>(r.size());
  const double sd = std::sqrt(n * (n + 1.0) * (2.0 * n + 1.0) / 24.0);
  s.z = sd > 0.0 ? (wPlus - n * (n + 1.0) / 4.0) / sd : 0.0;
  s.p = std::erfc(std::fabs(s.z) / std::sqrt(2.0));
}

void bootstrap(const std::vector<double> &d, PairStat &s)
{
  std::mt19937_64 rng(231);
  std::uniform_int_distribution<std::size_t> pick(0, d.size() - 1);
  std::vector<double> meds;
  std::vector<double> sample(d.size());
  for (int b = 0; b < 2000; ++b)
  {
    for (double &x : sample)
    {
      x = d[pick(rng)];
    }
    meds.push_back(median(sample));
  }
  std::sort(meds.begin(), meds.end());
  s.lo = meds[static_cast<std::size_t>(0.025 * static_cast<double>(meds.size()))];
  s.hi = meds[static_cast<std::size_t>(0.975 * static_cast<double>(meds.size()))];
}

using CellTable = std::map<std::tuple<std::string, long, long>, std::map<std::string, CellAcc>>;

// A cell the variants left identical carries no information about them (relaxation is local).
bool touched(const std::map<std::string, CellAcc> &byVariant, const Metric &m)
{
  bool first = true;
  double v0 = 0.0;
  for (const auto &[name, acc] : byVariant)
  {
    if (!m.has(acc))
    {
      continue;
    }
    if (first)
    {
      v0 = m.value(acc);
      first = false;
    }
    else if (m.value(acc) != v0)
    {
      return true;
    }
  }
  return false;
}

PairStat comparePair(const CellTable &t, const Metric &m, const std::string &a, const std::string &b, bool touchedOnly)
{
  PairStat s;
  std::vector<double> d;
  std::vector<double> base;
  for (const auto &[key, byVariant] : t)
  {
    const auto ia = byVariant.find(a);
    const auto ib = byVariant.find(b);
    if (ia == byVariant.end() || ib == byVariant.end() || !m.has(ia->second) || !m.has(ib->second) ||
        (touchedOnly && !touched(byVariant, m)))
    {
      continue;
    }
    d.push_back(m.value(ia->second) - m.value(ib->second));
    base.push_back(m.value(ib->second));
  }
  s.n = d.size();
  if (d.empty())
  {
    return s;
  }
  s.baseMedian = median(base);
  s.medianDiff = median(d);
  double sum = 0.0;
  for (const double v : d)
  {
    sum += v;
  }
  s.meanDiff = sum / static_cast<double>(d.size());
  s.shareBetter = static_cast<double>(std::count_if(d.begin(), d.end(), [](double v) { return v < 0.0; })) /
                  static_cast<double>(d.size());
  bootstrap(d, s);
  wilcoxon(d, s);
  return s;
}

void printPairs(const std::string &label, const CellTable &t)
{
  const std::array<std::pair<const char *, const char *>, 3> pairs = {
      {{"curve", "off"}, {"curve", "chord"}, {"chord", "off"}}};
  for (const bool touchedOnly : {false, true})
  {
    for (const auto &[a, b] : pairs)
    {
      for (const Metric &m : kMetrics)
      {
        const PairStat s = comparePair(t, m, a, b, touchedOnly);
        if (s.n == 0)
        {
          continue;
        }
        std::printf("PAIR %s %s %s-%s %-24s cells=%zu base_median=%.4g median_diff=%+.4g (%+.1f%%) "
                    "mean_diff=%+.4g ci95_median=[%+.4g,%+.4g] a_lower_share=%.2f wilcoxon_z=%+.2f p=%.2g\n",
                    label.c_str(), touchedOnly ? "touched" : "all", a, b, m.name, s.n, s.baseMedian, s.medianDiff,
                    s.baseMedian != 0.0 ? 100.0 * s.medianDiff / s.baseMedian : 0.0, s.meanDiff, s.lo, s.hi,
                    s.shareBetter, s.z, s.p);
      }
    }
  }
}

void printVariant(const std::string &chart, const VariantResult &r)
{
  double w = 0.0;
  double w20 = 0.0;
  double w45 = 0.0;
  std::array<double, 3> len{};
  std::array<double, 3> turn{};
  for (const auto &[k, a] : r.cells)
  {
    w += a.w;
    w20 += a.w20;
    w45 += a.w45;
    for (std::size_t s = 0; s < 3; ++s)
    {
      len[s] += a.len[s];
      turn[s] += a.turn[s];
    }
  }
  std::printf("SM %s %-5s vertices=%zu original=%d inserted=%zu source_points_added=%d crease_deg p50=%.2f "
              "p90=%.2f p99=%.2f share_gt20=%.4f share_gt45=%.4f iso_km=%.1f iso_turn_deg_per_km 10m=%.1f 25m=%.1f "
              "50m=%.1f time_s=%.1f\n",
              chart.c_str(), r.name.c_str(), r.vertices, r.originalNodes,
              r.vertices - static_cast<std::size_t>(std::max(0, r.originalNodes)), r.pointsAdded,
              weightedPct(r.creases, 0.5), weightedPct(r.creases, 0.9), weightedPct(r.creases, 0.99),
              w > 0 ? w20 / w : 0.0, w > 0 ? w45 / w : 0.0, len[1] / 1000.0,
              len[0] > 0 ? 1000.0 * turn[0] / len[0] : 0.0, len[1] > 0 ? 1000.0 * turn[1] / len[1] : 0.0,
              len[2] > 0 ? 1000.0 * turn[2] / len[2] : 0.0, r.seconds);
  std::fflush(stdout);
}

void appendCells(const std::string &path, const std::string &chart, const VariantResult &r)
{
  std::ofstream out(path, std::ios::app);
  out.precision(10);
  for (const auto &[k, a] : r.cells)
  {
    out << chart << ',' << r.name << ',' << k.first << ',' << k.second << ',' << a.w << ',' << a.wTheta << ',' << a.w20
        << ',' << a.w45 << ',' << a.wRel << ',' << a.len[0] << ',' << a.turn[0] << ',' << a.len[1] << ',' << a.turn[1]
        << ',' << a.len[2] << ',' << a.turn[2] << ',' << a.energy25 << '\n';
  }
}

bool parseCellRow(const std::string &line, std::tuple<std::string, long, long> &key, std::string &variant, CellAcc &a)
{
  std::stringstream ss(line);
  std::string chart;
  std::string f;
  std::vector<double> v;
  if (!std::getline(ss, chart, ',') || !std::getline(ss, variant, ','))
  {
    return false;
  }
  while (std::getline(ss, f, ','))
  {
    v.push_back(std::stod(f));
  }
  if (v.size() != 14)
  {
    return false;
  }
  key = {chart, static_cast<long>(v[0]), static_cast<long>(v[1])};
  a = CellAcc{v[2], v[3], v[4], v[5], v[6], {v[7], v[9], v[11]}, {v[8], v[10], v[12]}, v[13]};
  return true;
}

} // namespace

int runSurfaceSmoothness(const SparseChart &chart, const SmoothnessArgs &args)
{
  CellTable table;
  for (const std::string &v : args.variants)
  {
    const VariantResult r = measureVariant(chart, args, v);
    printVariant(args.name, r);
    if (!args.cellsCsv.empty())
    {
      appendCells(args.cellsCsv, args.name, r);
    }
    for (const auto &[k, a] : r.cells)
    {
      table[{args.name, k.first, k.second}][v] = a;
    }
  }
  printPairs(args.name, table);
  return 0;
}

int poolSurfaceSmoothness(const std::vector<std::string> &csvPaths)
{
  CellTable table;
  std::set<std::string> charts;
  for (const std::string &p : csvPaths)
  {
    std::ifstream in(p);
    std::string line;
    while (std::getline(in, line))
    {
      std::tuple<std::string, long, long> key;
      std::string variant;
      CellAcc a;
      if (!parseCellRow(line, key, variant, a))
      {
        std::fprintf(stderr, "pool: bad row in %s: %s\n", p.c_str(), line.c_str());
        return 1;
      }
      charts.insert(std::get<0>(key));
      table[key][variant] = a;
    }
  }
  printPairs("POOLED(" + std::to_string(charts.size()) + "_charts)", table);
  return 0;
}

} // namespace leadline::lab
