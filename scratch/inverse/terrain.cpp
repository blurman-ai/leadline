// Exploratory instrument: can a property visible on the chart predict where a
// single-factor parameter change helps or hurts the reconstructed 100 m isobath?
//
// Visible inputs (the only things a predictor may use):
//   PLAN L1  (50 m contour segments), PLAN L2 (200 m contour segments),
//   PLAN SND (soundings: x y z flag, z is the true depth at that sounding).
// Hidden input used for SCORING ONLY: PLAN REF (100 m contour segments).
// Candidate surfaces: PLAN RECON segments in profile32 / verify32 / link4 /
//   power0.5 / power3 / fc0.25 / fc8 .plot files.
//
// We test four clean single-factor pairs:
//   profile32 vs verify32  (profile mechanism on/off)
//   verify32  vs link4     (sched-link 1 vs 4)
//   power0.5  vs power3    (tension power)
//   fc0.25    vs fc8       (fc-normal)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

struct Seg
{
  double x1, y1, x2, y2;
};

struct Sound
{
  double x, y, z;
};

using Pts = std::vector<std::pair<double, double>>;

static std::vector<Seg> readPlan(const std::string &file, const std::string &name)
{
  std::vector<Seg> out;
  std::ifstream in(file);
  if (!in)
    throw std::runtime_error("cannot open " + file);
  std::string line;
  while (std::getline(in, line))
  {
    std::istringstream row(line);
    std::string a, b;
    Seg s;
    if (!(row >> a >> b) || a != "PLAN" || b != name)
      continue;
    if (!(row >> s.x1 >> s.y1 >> s.x2 >> s.y2))
      continue;
    out.push_back(s);
  }
  return out;
}

static std::vector<Sound> readSoundings(const std::string &file)
{
  std::vector<Sound> out;
  std::ifstream in(file);
  if (!in)
    throw std::runtime_error("cannot open " + file);
  std::string line;
  while (std::getline(in, line))
  {
    std::istringstream row(line);
    std::string a, b;
    Sound s;
    double flag;
    if (!(row >> a >> b) || a != "PLAN" || b != "SND")
      continue;
    if (!(row >> s.x >> s.y >> s.z >> flag))
      continue;
    out.push_back(s);
  }
  return out;
}

static std::map<std::string, double> readMeta(const std::string &file)
{
  std::map<std::string, double> m;
  std::ifstream in(file);
  std::string line;
  if (!std::getline(in, line))
    throw std::runtime_error("cannot read meta " + file);
  std::istringstream row(line);
  std::string tok;
  row >> tok; // META
  while (row >> tok)
  {
    auto p = tok.find('=');
    if (p == std::string::npos)
      continue;
    try
    {
      m[tok.substr(0, p)] = std::stod(tok.substr(p + 1));
    }
    catch (const std::exception &)
    {
      // non-numeric META field (variant name)
    }
  }
  return m;
}

static Pts sample(const std::vector<Seg> &segs, double step)
{
  Pts out;
  for (const auto &s : segs)
  {
    double len = std::hypot(s.x2 - s.x1, s.y2 - s.y1);
    int n = std::max(1, static_cast<int>(std::ceil(len / step)));
    for (int i = 0; i <= n; ++i)
    {
      double t = static_cast<double>(i) / n;
      out.emplace_back(s.x1 + t * (s.x2 - s.x1), s.y1 + t * (s.y2 - s.y1));
    }
  }
  return out;
}

static double distToSegs(double px, double py, const std::vector<Seg> &segs)
{
  double best = INFINITY;
  for (const auto &s : segs)
  {
    double vx = s.x2 - s.x1, vy = s.y2 - s.y1;
    double wx = px - s.x1, wy = py - s.y1;
    double vv = vx * vx + vy * vy;
    double t = vv > 0 ? std::clamp((wx * vx + wy * vy) / vv, 0.0, 1.0) : 0.0;
    double dx = wx - t * vx, dy = wy - t * vy;
    best = std::min(best, std::hypot(dx, dy));
  }
  return best;
}

static double mean(const std::vector<double> &v)
{
  if (v.empty())
    return NAN;
  double s = 0;
  for (double x : v)
    s += x;
  return s / v.size();
}

static double median(std::vector<double> v)
{
  if (v.empty())
    return NAN;
  std::sort(v.begin(), v.end());
  return v[v.size() / 2];
}

static double pearson(const std::vector<double> &a, const std::vector<double> &b)
{
  if (a.size() < 3)
    return NAN;
  double ma = mean(a), mb = mean(b), sa = 0, sb = 0, sab = 0;
  for (size_t i = 0; i < a.size(); ++i)
  {
    sa += (a[i] - ma) * (a[i] - ma);
    sb += (b[i] - mb) * (b[i] - mb);
    sab += (a[i] - ma) * (b[i] - mb);
  }
  if (sa == 0 || sb == 0)
    return NAN;
  return sab / std::sqrt(sa * sb);
}

// Visible-chart features, all derived from L1/L2/SND only.
enum
{
  F_BAND,   // d(L1)+d(L2): contour gap across the point (no cutoff)
  F_D1,     // distance to nearest L1 (50 m) vertex-chain
  F_D2,     // distance to nearest L2 (200 m) vertex-chain
  F_MIND,   // min(d1,d2): distance to the closest visible contour
  F_SNDN,   // soundings within 500 m
  F_ZDEPTH, // mean sounding depth within 500 m
  F_ZSTD,   // sounding depth std within 500 m
  F_ZRANGE, // sounding depth range (max-min) within 500 m
  F_ZGRAD,  // magnitude of plane-fit depth gradient over soundings within 500 m
  F_TIPD,   // distance to nearest visible contour tip (degree-1 L1/L2 node)
  F_VDEN,   // contour vertices within 250 m (local line density)
  F_COUNT
};

static const char *FNAME[F_COUNT] = {"band",  "d1",   "d2",     "mind",   "sndN",  "zdepth",
                                     "zstd",  "zrange", "zgrad", "tipDist", "vden"};

struct SoundStats
{
  double n, depth, stdv, range, grad;
};

static SoundStats soundStats(double px, double py, const std::vector<Sound> &snd, double radius)
{
  SoundStats s{NAN, NAN, NAN, NAN, NAN};
  std::vector<const Sound *> near;
  for (const auto &q : snd)
    if (std::hypot(q.x - px, q.y - py) <= radius)
      near.push_back(&q);
  s.n = static_cast<double>(near.size());
  if (near.empty())
    return s;
  double zmin = INFINITY, zmax = -INFINITY, zsum = 0;
  for (const auto *q : near)
  {
    zsum += q->z;
    zmin = std::min(zmin, q->z);
    zmax = std::max(zmax, q->z);
  }
  s.depth = zsum / near.size();
  s.range = zmax - zmin;
  double var = 0;
  for (const auto *q : near)
    var += (q->z - s.depth) * (q->z - s.depth);
  s.stdv = std::sqrt(var / near.size());
  // Least-squares plane over the near soundings: z = a*dx + b*dy + c.
  double sxx = 0, sxy = 0, syy = 0, sxz = 0, syz = 0;
  for (const auto *q : near)
  {
    double dx = q->x - px, dy = q->y - py, dz = q->z - s.depth;
    sxx += dx * dx;
    sxy += dx * dy;
    syy += dy * dy;
    sxz += dx * dz;
    syz += dy * dz;
  }
  double det = sxx * syy - sxy * sxy;
  if (near.size() >= 3 && std::fabs(det) > 1e-9)
  {
    double a = (sxz * syy - syz * sxy) / det;
    double b = (syz * sxx - sxz * sxy) / det;
    s.grad = std::hypot(a, b);
  }
  return s;
}

struct Quart
{
  double lo, hi;
  int n;
  double meanDelta, helpFrac;
};

static std::vector<Quart> quartiles(const std::vector<double> &x, const std::vector<double> &delta)
{
  std::vector<double> sorted = x;
  std::sort(sorted.begin(), sorted.end());
  std::vector<Quart> qs;
  for (int q = 0; q < 4; ++q)
  {
    double lo = sorted[q * sorted.size() / 4];
    double hi = (q == 3) ? INFINITY : sorted[(q + 1) * sorted.size() / 4];
    std::vector<double> d;
    for (size_t i = 0; i < x.size(); ++i)
      if (x[i] >= lo && x[i] < hi)
        d.push_back(delta[i]);
    int help = 0;
    for (double val : d)
      if (val < 0)
        ++help;
    qs.push_back(
        {lo, hi, static_cast<int>(d.size()), mean(d), d.empty() ? NAN : static_cast<double>(help) / d.size()});
  }
  return qs;
}

static void printQuart(const char *label, const std::vector<double> &x, const std::vector<double> &delta)
{
  if (x.size() < 8)
  {
    std::printf("  %s: too few finite points (%zu)\n", label, x.size());
    return;
  }
  std::printf("  %-10s r=%+.3f n=%zu\n", label, pearson(x, delta), x.size());
  for (const auto &q : quartiles(x, delta))
    std::printf("    [%8.1f,%8.1f) n=%4d delta=%+8.2f help=%5.1f%%\n", q.lo, q.hi, q.n, q.meanDelta,
                100 * q.helpFrac);
}

struct Pair
{
  const char *a, *b, *name;
};

struct CellStat
{
  double cx, cy;
  double feat[F_COUNT]; // median visible feature per cell
  double dA, dB, delta; // means
  int n;
};

// Train a "median split of feature f predicts sign of delta" rule on `train`
// and score it on `test`. Returns accuracy in [0,1]; prints failures.
static double evaluateSplit(const std::vector<CellStat> &train, const std::vector<CellStat> &test, int f,
                            const char *trainN, const char *testN)
{
  std::vector<double> tx, td;
  for (const auto &s : train)
    if (std::isfinite(s.feat[f]))
    {
      tx.push_back(s.feat[f]);
      td.push_back(s.delta);
    }
  if (tx.size() < 4)
    return NAN;
  std::vector<double> sorted = tx;
  std::sort(sorted.begin(), sorted.end());
  double thr = sorted[sorted.size() / 2];
  std::vector<double> lowD;
  for (size_t i = 0; i < tx.size(); ++i)
    if (tx[i] < thr)
      lowD.push_back(td[i]);
  if (lowD.empty())
    return NAN;
  bool lowHelps = mean(lowD) < 0;
  int hits = 0, fails = 0;
  std::printf("    %s: thr(feature)=%.1f low predicts %s, trained on %s -> tested on %s\n", FNAME[f], thr,
              lowHelps ? "helps" : "hurts", trainN, testN);
  for (const auto &s : test)
  {
    if (!std::isfinite(s.feat[f]))
      continue;
    bool predictedHelp = (s.feat[f] < thr) ? lowHelps : !lowHelps;
    bool actualHelp = s.delta < 0;
    if (predictedHelp == actualHelp)
      ++hits;
    else
    {
      ++fails;
      std::printf("      FAIL (%.0f,%.0f): %s=%.1f predicts %s, actual delta=%+.1f (%s), n=%d\n", s.cx, s.cy,
                  FNAME[f], s.feat[f], predictedHelp ? "help" : "hurt", s.delta,
                  actualHelp ? "helps" : "hurts", s.n);
    }
  }
  if (hits + fails == 0)
    return NAN;
  return static_cast<double>(hits) / (hits + fails);
}

int main()
{
  const std::string dir = "data-local/inverse/";
  auto meta = readMeta(dir + "base.plot");
  double x0 = meta.at("x0"), y0 = meta.at("y0"), x1 = meta.at("x1"), y1 = meta.at("y1");
  std::printf("crop %.0f %.0f %.0f %.0f\n", x0, y0, x1, y1);

  auto ref = readPlan(dir + "base.plot", "REF");
  auto l1 = readPlan(dir + "base.plot", "L1");
  auto l2 = readPlan(dir + "base.plot", "L2");
  auto snd = readSoundings(dir + "base.plot");

  const char *variants[] = {"profile32", "verify32", "link4", "power0.5", "power3", "fc0.25", "fc8"};
  std::map<std::string, std::vector<Seg>> recon;
  for (const char *v : variants)
    recon[v] = readPlan(dir + v + ".plot", "RECON");

  const Pair pairs[] = {
      {"profile32", "verify32", "profile on/off"},
      {"verify32", "link4", "sched-link 1/4"},
      {"power0.5", "power3", "tension power 0.5/3"},
      {"fc0.25", "fc8", "fc-normal 0.25/8"},
  };
  const int NP = 4;

  std::printf("segments: REF=%zu L1=%zu L2=%zu SND=%zu (soundings have depth z)\n", ref.size(), l1.size(), l2.size(),
              snd.size());
  for (const char *v : variants)
    std::printf("  RECON %-9s = %zu segments\n", v, recon[v].size());
  std::printf("soundings: z range [%.1f, %.1f]\n",
              std::min_element(snd.begin(), snd.end(), [](auto &a, auto &b) { return a.z < b.z; })->z,
              std::max_element(snd.begin(), snd.end(), [](auto &a, auto &b) { return a.z < b.z; })->z);

  Pts refPts = sample(ref, 20.0);
  std::printf("REF scored points @20 m: %zu\n\n", refPts.size());

  // Visible contour graph: vertices, tips (degree-1), local vertex density.
  std::map<long long, int> degree;
  std::vector<std::pair<double, double>> verts, tips;
  auto key = [](double x, double y) {
    return (static_cast<long long>(std::llround(x * 1000)) << 32) ^
           (static_cast<long long>(std::llround(y * 1000)) & 0xffffffffLL);
  };
  for (const auto *lines : {&l1, &l2})
    for (const auto &s : *lines)
    {
      degree[key(s.x1, s.y1)]++;
      degree[key(s.x2, s.y2)]++;
      verts.emplace_back(s.x1, s.y1);
      verts.emplace_back(s.x2, s.y2);
    }
  for (const auto *lines : {&l1, &l2})
    for (const auto &s : *lines)
    {
      if (degree[key(s.x1, s.y1)] == 1)
        tips.emplace_back(s.x1, s.y1);
      if (degree[key(s.x2, s.y2)] == 1)
        tips.emplace_back(s.x2, s.y2);
    }
  std::printf("visible graph: %zu vertices, %zu tips\n", verts.size(), tips.size());

  auto nearestDist = [](double px, double py, const std::vector<std::pair<double, double>> &pts) {
    double best = INFINITY;
    for (const auto &q : pts)
      best = std::min(best, std::hypot(q.first - px, q.second - py));
    return best;
  };
  auto countWithin = [](double px, double py, const std::vector<std::pair<double, double>> &pts, double r) {
    int c = 0;
    for (const auto &q : pts)
      if (std::hypot(q.first - px, q.second - py) <= r)
        ++c;
    return c;
  };

  struct Row
  {
    double x, y;
    double feat[F_COUNT];
    double dA[NP], dB[NP], delta[NP];
    int bestVariant; // index into variants[] with smallest distance to truth
    double dBest;
  };
  std::vector<Row> rows;
  std::vector<double> globalDA(NP), globalDB(NP);
  std::vector<int> decisive(NP, 0);

  for (const auto &p : refPts)
  {
    Row r;
    r.x = p.first;
    r.y = p.second;
    double d1 = distToSegs(r.x, r.y, l1);
    double d2 = distToSegs(r.x, r.y, l2);
    SoundStats ss = soundStats(r.x, r.y, snd, 500.0);
    r.feat[F_BAND] = d1 + d2; // true local gap, wide strips retained
    r.feat[F_D1] = d1;
    r.feat[F_D2] = d2;
    r.feat[F_MIND] = std::min(d1, d2);
    r.feat[F_SNDN] = ss.n;
    r.feat[F_ZDEPTH] = ss.depth;
    r.feat[F_ZSTD] = ss.stdv;
    r.feat[F_ZRANGE] = ss.range;
    r.feat[F_ZGRAD] = ss.grad;
    r.feat[F_TIPD] = tips.empty() ? NAN : nearestDist(r.x, r.y, tips);
    r.feat[F_VDEN] = countWithin(r.x, r.y, verts, 250.0);

    // Per-variant distance to truth; overall best variant.
    std::map<std::string, double> d;
    r.bestVariant = 0;
    r.dBest = INFINITY;
    for (int vi = 0; vi < static_cast<int>(std::size(variants)); ++vi)
    {
      d[variants[vi]] = distToSegs(r.x, r.y, recon[variants[vi]]);
      if (d[variants[vi]] < r.dBest)
      {
        r.dBest = d[variants[vi]];
        r.bestVariant = vi;
      }
    }
    for (int pi = 0; pi < NP; ++pi)
    {
      r.dA[pi] = d[pairs[pi].a];
      r.dB[pi] = d[pairs[pi].b];
      r.delta[pi] = r.dB[pi] - r.dA[pi];
      globalDA[pi] += r.dA[pi];
      globalDB[pi] += r.dB[pi];
      if (std::fabs(r.delta[pi]) > 10.0)
        decisive[pi]++;
    }
    rows.push_back(r);
  }

  std::printf("\n== global per-pair means over %zu scored points (delta = dB - dA; <0 => B closer to truth)\n",
              rows.size());
  for (int pi = 0; pi < NP; ++pi)
  {
    double mda = globalDA[pi] / rows.size(), mdb = globalDB[pi] / rows.size();
    std::printf("  %-22s dA=%.2f dB=%.2f mean delta=%+.2f | decisive(|d|>10m)=%d (%.1f%%) winner=%s\n",
                pairs[pi].name, mda, mdb, mdb - mda, decisive[pi], 100.0 * decisive[pi] / rows.size(),
                (mdb - mda) < 0 ? pairs[pi].b : pairs[pi].a);
  }

  // ---- Per-pair feature screen on decisive points ----
  for (int pi = 0; pi < NP; ++pi)
  {
    std::printf("\n== PAIR %s (A=%s B=%s); delta<0 means B helps\n", pairs[pi].name, pairs[pi].a, pairs[pi].b);
    // Best absolute Pearson correlation among visible features.
    int bestF = -1;
    double bestR = 0;
    for (int f = 0; f < F_COUNT; ++f)
    {
      std::vector<double> fx, fd;
      for (const auto &r : rows)
        if (std::fabs(r.delta[pi]) > 10.0 && std::isfinite(r.feat[f]))
        {
          fx.push_back(r.feat[f]);
          fd.push_back(r.delta[pi]);
        }
      double rr = pearson(fx, fd);
      if (std::isfinite(rr) && std::fabs(rr) > std::fabs(bestR))
      {
        bestR = rr;
        bestF = f;
      }
    }
    // Print quartiles for the two strongest features.
    std::vector<std::pair<double, int>> ranked;
    for (int f = 0; f < F_COUNT; ++f)
    {
      std::vector<double> fx, fd;
      for (const auto &r : rows)
        if (std::fabs(r.delta[pi]) > 10.0 && std::isfinite(r.feat[f]))
        {
          fx.push_back(r.feat[f]);
          fd.push_back(r.delta[pi]);
        }
      double rr = pearson(fx, fd);
      if (std::isfinite(rr))
        ranked.emplace_back(std::fabs(rr), f);
    }
    std::sort(ranked.rbegin(), ranked.rend());
    for (size_t k = 0; k < std::min<size_t>(2, ranked.size()); ++k)
    {
      int f = ranked[k].second;
      std::vector<double> fx, fd;
      for (const auto &r : rows)
        if (std::fabs(r.delta[pi]) > 10.0 && std::isfinite(r.feat[f]))
        {
          fx.push_back(r.feat[f]);
          fd.push_back(r.delta[pi]);
        }
      printQuart(FNAME[f], fx, fd);
    }
    if (bestF >= 0)
      std::printf("  strongest: %s r=%+.3f\n", FNAME[bestF], bestR);
  }

  // ---- 1 km cells for spatial train/test falsification ----
  const double cs = 1000.0;
  int nx = static_cast<int>(std::ceil((x1 - x0) / cs)), ny = static_cast<int>(std::ceil((y1 - y0) / cs));
  struct CellAcc
  {
    std::vector<double> feat[F_COUNT];
    std::vector<double> dA[NP], dB[NP], delta[NP];
  };
  std::vector<CellAcc> acc(nx * ny);
  for (const auto &r : rows)
  {
    int ix = std::clamp(static_cast<int>((r.x - x0) / cs), 0, nx - 1);
    int iy = std::clamp(static_cast<int>((r.y - y0) / cs), 0, ny - 1);
    auto &c = acc[iy * nx + ix];
    for (int f = 0; f < F_COUNT; ++f)
      if (std::isfinite(r.feat[f]))
        c.feat[f].push_back(r.feat[f]);
    for (int pi = 0; pi < NP; ++pi)
    {
      c.dA[pi].push_back(r.dA[pi]);
      c.dB[pi].push_back(r.dB[pi]);
      c.delta[pi].push_back(r.delta[pi]);
    }
  }

  for (int pi = 0; pi < NP; ++pi)
  {
    std::vector<CellStat> stats;
    for (int iy = 0; iy < ny; ++iy)
      for (int ix = 0; ix < nx; ++ix)
      {
        auto &c = acc[iy * nx + ix];
        if (c.delta[pi].size() < 5)
          continue;
        CellStat s;
        s.cx = x0 + (ix + 0.5) * cs;
        s.cy = y0 + (iy + 0.5) * cs;
        for (int f = 0; f < F_COUNT; ++f)
          s.feat[f] = median(c.feat[f]);
        s.dA = mean(c.dA[pi]);
        s.dB = mean(c.dB[pi]);
        s.delta = mean(c.delta[pi]);
        s.n = static_cast<int>(c.delta[pi].size());
        stats.push_back(s);
      }
    std::printf("\n== PAIR %s: 1 km cells (n>=5) = %zu\n", pairs[pi].name, stats.size());
    if (stats.size() < 8)
    {
      std::printf("  too few cells for spatial falsification\n");
      continue;
    }
    // Pick the feature with the strongest cell-level correlation.
    int bestF = -1;
    double bestR = 0;
    for (int f = 0; f < F_COUNT; ++f)
    {
      std::vector<double> fx, fd;
      for (const auto &s : stats)
        if (std::isfinite(s.feat[f]))
        {
          fx.push_back(s.feat[f]);
          fd.push_back(s.delta);
        }
      double rr = pearson(fx, fd);
      if (std::isfinite(rr) && std::fabs(rr) > std::fabs(bestR))
      {
        bestR = rr;
        bestF = f;
      }
    }
    if (bestF < 0)
      continue;
    std::printf("  cell-level strongest: %s r=%+.3f (%zu cells)\n", FNAME[bestF], bestR,
                static_cast<size_t>(std::count_if(stats.begin(), stats.end(),
                                                  [&](const CellStat &s) { return std::isfinite(s.feat[bestF]); })));
    for (int h = 0; h < 2; ++h)
    {
      std::vector<CellStat> train, test;
      for (const auto &s : stats)
      {
        bool west = s.cx < 0.5 * (x0 + x1);
        ((h == 0) == west ? train : test).push_back(s);
      }
      std::printf("  west/east split, feature=%s:\n", FNAME[bestF]);
      double acc01 = evaluateSplit(train, test, bestF, h == 0 ? "west" : "east", h == 0 ? "east" : "west");
      double acc10 = evaluateSplit(test, train, bestF, h == 0 ? "east" : "west", h == 0 ? "west" : "east");
      std::printf("    accuracy west->east %.1f%% / east->west %.1f%%\n",
                  std::isfinite(acc01) ? 100 * acc01 : NAN, std::isfinite(acc10) ? 100 * acc10 : NAN);
    }
    for (int h = 0; h < 2; ++h)
    {
      std::vector<CellStat> train, test;
      for (const auto &s : stats)
      {
        bool south = s.cy < 0.5 * (y0 + y1);
        ((h == 0) == south ? train : test).push_back(s);
      }
      std::printf("  south/north split, feature=%s:\n", FNAME[bestF]);
      double acc01 = evaluateSplit(train, test, bestF, h == 0 ? "south" : "north", h == 0 ? "north" : "south");
      double acc10 = evaluateSplit(test, train, bestF, h == 0 ? "north" : "south", h == 0 ? "south" : "north");
      std::printf("    accuracy south->north %.1f%% / north->south %.1f%%\n",
                  std::isfinite(acc01) ? 100 * acc01 : NAN, std::isfinite(acc10) ? 100 * acc10 : NAN);
    }
  }

  // ---- Sanity checks ----
  std::printf("\n== SANITY CHECKS\n");
  // (1) Global mean-delta ordering must match META recon_mean ordering.
  for (int pi = 0; pi < NP; ++pi)
  {
    double mda = globalDA[pi] / rows.size(), mdb = globalDB[pi] / rows.size();
    double ma = readMeta(dir + pairs[pi].a + ".plot").at("recon_mean");
    double mb = readMeta(dir + pairs[pi].b + ".plot").at("recon_mean");
    const char *winnerDist = (mdb - mda) < 0 ? pairs[pi].b : pairs[pi].a;
    const char *winnerMeta = (mb - ma) < 0 ? pairs[pi].b : pairs[pi].a;
    std::printf("  %-22s winner by scored distance=%s, by META recon_mean=%s -> %s\n", pairs[pi].name, winnerDist,
                winnerMeta, std::string(winnerDist) == std::string(winnerMeta) ? "agree" : "DISAGREE");
  }
  // (2) Permutation test: how often does a shuffled delta reach the observed |r|?
  srand(12345);
  for (int pi = 0; pi < NP; ++pi)
  {
    int f = 0;
    // reuse F_BAND (true gap) as the canonical feature for the null check
    std::vector<double> fx, fd;
    for (const auto &r : rows)
      if (std::fabs(r.delta[pi]) > 10.0 && std::isfinite(r.feat[f]))
      {
        fx.push_back(r.feat[f]);
        fd.push_back(r.delta[pi]);
      }
    double obs = std::fabs(pearson(fx, fd));
    int beat = 0, trials = 2000;
    std::vector<double> sh = fd;
    for (int t = 0; t < trials; ++t)
    {
      for (size_t i = sh.size(); i > 1; --i)
        std::swap(sh[i - 1], sh[rand() % i]);
      if (std::fabs(pearson(fx, sh)) >= obs)
        ++beat;
    }
    std::printf("  %-22s perm-test band vs delta: |r|=%.3f, shuffled >= observed in %d/%d (p=%.3f)%s\n",
                pairs[pi].name, obs, beat, trials, static_cast<double>(beat) / trials,
                (static_cast<double>(beat) / trials) > 0.05 ? "  [NOT significant]" : "  [significant]");
  }

  // ---- TSV export for supervisor plotting / independent verification ----
  const std::string tsv = dir + "terrain_points.tsv";
  std::ofstream out(tsv);
  out << "x\ty\td_best\tbest_pair_winner";
  for (int f = 0; f < F_COUNT; ++f)
    out << '\t' << FNAME[f];
  out << '\n';
  for (const auto &r : rows)
  {
    out << r.x << '\t' << r.y << '\t' << r.dBest << '\t' << variants[r.bestVariant];
    for (int f = 0; f < F_COUNT; ++f)
      out << '\t' << (std::isfinite(r.feat[f]) ? r.feat[f] : NAN);
    out << '\n';
  }
  out.close();
  std::printf("\nwrote %s (%zu rows, %d feature columns)\n", tsv.c_str(), rows.size(), F_COUNT);
  return 0;
}
