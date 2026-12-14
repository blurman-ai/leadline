// Atlas: per-window chart features vs reconstruction reachability, inverse study.
// Usage: atlas [data-dir] [catalog]   (defaults match repo layout)
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {

const double kNaN = std::numeric_limits<double>::quiet_NaN();
bool isNum(double v) { return std::isfinite(v); }

struct P
{
  double x = 0;
  double y = 0;
};
struct Seg
{
  P a;
  P b;
};
struct Snd
{
  P p;
  double z = 0;
  int flag = 0;
};

struct Plot
{
  std::vector<Seg> ref, l1, l2, recon;
  std::vector<Snd> snd;
};

struct Polyline
{
  std::vector<P> pts;
  std::vector<double> cum;
  double len() const { return cum.empty() ? 0.0 : cum.back(); }
};

double distSeg(const P& p, const Seg& s)
{
  double vx = s.b.x - s.a.x, vy = s.b.y - s.a.y;
  double wx = p.x - s.a.x, wy = p.y - s.a.y;
  double vv = vx * vx + vy * vy;
  double t = vv > 0 ? (wx * vx + wy * vy) / vv : 0.0;
  t = std::max(0.0, std::min(1.0, t));
  double dx = wx - t * vx, dy = wy - t * vy;
  return std::hypot(dx, dy);
}

double distPoly(const P& p, const std::vector<Seg>& segs)
{
  double d = 1e300;
  for (const Seg& s : segs)
    d = std::min(d, distSeg(p, s));
  return d;
}

P pointAt(const Polyline& pl, double s)
{
  if (pl.pts.size() == 1)
    return pl.pts[0];
  size_t i = std::upper_bound(pl.cum.begin(), pl.cum.end(), s) - pl.cum.begin();
  if (i == 0)
    return pl.pts.front();
  if (i >= pl.pts.size())
    return pl.pts.back();
  double sl = pl.cum[i] - pl.cum[i - 1];
  double t = sl > 0 ? (s - pl.cum[i - 1]) / sl : 0.0;
  const P& a = pl.pts[i - 1];
  const P& b = pl.pts[i];
  return P{a.x + t * (b.x - a.x), a.y + t * (b.y - a.y)};
}

double median(std::vector<double> v)
{
  if (v.empty())
    return kNaN;
  size_t m = v.size() / 2;
  std::nth_element(v.begin(), v.begin() + m, v.end());
  double hi = v[m];
  if (v.size() % 2)
    return hi;
  double lo = *std::max_element(v.begin(), v.begin() + m);
  return 0.5 * (lo + hi);
}

// Chain segments into open polylines, merging endpoints within tol.
std::vector<Polyline> chain(const std::vector<Seg>& segsIn, double tol)
{
  std::vector<Seg> segs;
  for (const Seg& s : segsIn)
    if (std::hypot(s.b.x - s.a.x, s.b.y - s.a.y) > 1e-12)
      segs.push_back(s);
  const long long inv = (long long)std::llround(1.0 / tol);
  std::map<std::pair<long long, long long>, std::vector<int>> cell;
  std::vector<P> pts;
  auto idOf = [&](const P& p) {
    long long cx = std::llround(p.x * inv), cy = std::llround(p.y * inv);
    for (long long dx = -1; dx <= 1; ++dx)
      for (long long dy = -1; dy <= 1; ++dy)
      {
        auto it = cell.find({cx + dx, cy + dy});
        if (it == cell.end())
          continue;
        for (int id : it->second)
          if (std::hypot(pts[id].x - p.x, pts[id].y - p.y) <= tol)
            return id;
      }
    int id = (int)pts.size();
    pts.push_back(p);
    cell[{cx, cy}].push_back(id);
    return id;
  };
  std::vector<std::pair<int, int>> ends(segs.size());
  for (size_t i = 0; i < segs.size(); ++i)
    ends[i] = {idOf(segs[i].a), idOf(segs[i].b)};
  std::vector<std::vector<int>> inc(pts.size());
  for (size_t i = 0; i < segs.size(); ++i)
  {
    inc[ends[i].first].push_back((int)i);
    inc[ends[i].second].push_back((int)i);
  }
  std::vector<char> used(segs.size(), 0);
  std::vector<Polyline> out;
  for (size_t s0 = 0; s0 < segs.size(); ++s0)
  {
    if (used[s0])
      continue;
    int start = ends[s0].first;
    if (inc[ends[s0].second].size() == 1)
      start = ends[s0].second;
    Polyline pl;
    int curP = start, curSeg = (int)s0;
    used[curSeg] = 1;
    pl.pts.push_back(pts[curP]);
    for (;;)
    {
      int nxt = ends[curSeg].first == curP ? ends[curSeg].second : ends[curSeg].first;
      pl.pts.push_back(pts[nxt]);
      curP = nxt;
      int found = -1;
      for (int s : inc[curP])
        if (!used[s])
        {
          found = s;
          break;
        }
      if (found < 0)
        break;
      curSeg = found;
      used[curSeg] = 1;
    }
    int back = start;
    for (;;)
    {
      int found = -1;
      for (int s : inc[back])
        if (!used[s])
        {
          found = s;
          break;
        }
      if (found < 0)
        break;
      used[found] = 1;
      int other = ends[found].first == back ? ends[found].second : ends[found].first;
      pl.pts.insert(pl.pts.begin(), pts[other]);
      back = other;
    }
    if (pl.pts.size() > 1 && std::hypot(pl.pts.back().x - pl.pts.front().x,
                                        pl.pts.back().y - pl.pts.front().y) <= tol)
      pl.pts.pop_back();
    pl.cum.push_back(0.0);
    for (size_t i = 1; i < pl.pts.size(); ++i)
      pl.cum.push_back(pl.cum.back() + std::hypot(pl.pts[i].x - pl.pts[i - 1].x,
                                                  pl.pts[i].y - pl.pts[i - 1].y));
    if (pl.pts.size() > 1)
      out.push_back(std::move(pl));
  }
  return out;
}

bool loadPlot(const std::string& path, Plot& out)
{
  std::ifstream f(path);
  if (!f)
  {
    std::fprintf(stderr, "missing %s\n", path.c_str());
    return false;
  }
  std::string line;
  while (std::getline(f, line))
  {
    std::istringstream is(line);
    std::string tag, kind;
    if (!(is >> tag) || tag != "PLAN")
      continue;
    if (!(is >> kind))
      continue;
    if (kind == "SND")
    {
      double x, y, z;
      int flag;
      if (is >> x >> y >> z >> flag)
        out.snd.push_back({P{x, y}, z, flag});
      continue;
    }
    double x1, y1, x2, y2;
    if (!(is >> x1 >> y1 >> x2 >> y2))
      continue;
    Seg s{{x1, y1}, {x2, y2}};
    if (kind == "REF")
      out.ref.push_back(s);
    else if (kind == "L1")
      out.l1.push_back(s);
    else if (kind == "L2")
      out.l2.push_back(s);
    else if (kind == "RECON")
      out.recon.push_back(s);
  }
  return true;
}

struct Window
{
  int id = 0;
  double s0 = 0, s1 = 0, len = 0, cx = 0, cy = 0;
  std::vector<P> samples;
  double d1 = kNaN, d2 = kNaN, strip = kNaN, slope = kNaN;
  double zgrad = kNaN, zanom = kNaN, l1turn = kNaN;
  double baseP95 = kNaN, bestP95 = kNaN;
  int bestPlot = -1;
  std::vector<double> plotP95;
};

double p95(std::vector<double> d)
{
  if (d.empty())
    return kNaN;
  std::sort(d.begin(), d.end());
  size_t k = (size_t)std::ceil(0.95 * (double)d.size()) - 1;
  return d[std::min(k, d.size() - 1)];
}

bool planeGrad(const std::vector<const Snd*>& s, double cx, double cy, double& g)
{
  double n = (double)s.size();
  if (n < 3)
    return false;
  double Sx = 0, Sy = 0, Sxx = 0, Sxy = 0, Syy = 0, Sz = 0, Sxz = 0, Syz = 0;
  for (const Snd* p : s)
  {
    double dx = p->p.x - cx, dy = p->p.y - cy;
    Sx += dx;
    Sy += dy;
    Sxx += dx * dx;
    Sxy += dx * dy;
    Syy += dy * dy;
    Sz += p->z;
    Sxz += dx * p->z;
    Syz += dy * p->z;
  }
  double m[3][4] = {{n, Sx, Sy, Sz}, {Sx, Sxx, Sxy, Sxz}, {Sy, Sxy, Syy, Syz}};
  for (int c = 0; c < 3; ++c)
  {
    int piv = c;
    for (int r = c + 1; r < 3; ++r)
      if (std::fabs(m[r][c]) > std::fabs(m[piv][c]))
        piv = r;
    if (std::fabs(m[piv][c]) < 1e-9)
      return false;
    if (piv != c)
      for (int k = c; k < 4; ++k)
        std::swap(m[piv][k], m[c][k]);
    for (int r = c + 1; r < 3; ++r)
    {
      double f = m[r][c] / m[c][c];
      for (int k = c; k < 4; ++k)
        m[r][k] -= f * m[c][k];
    }
  }
  double sol[3];
  for (int r = 2; r >= 0; --r)
  {
    double acc = m[r][3];
    for (int c = r + 1; c < 3; ++c)
      acc -= m[r][c] * sol[c];
    sol[r] = acc / m[r][r];
  }
  g = std::hypot(sol[1], sol[2]);
  return true;
}

void features(Window& w, const Plot& chart, const std::vector<Polyline>& l1poly)
{
  std::vector<double> a1, a2, sum;
  for (const P& p : w.samples)
  {
    double d1 = distPoly(p, chart.l1), d2 = distPoly(p, chart.l2);
    a1.push_back(d1);
    a2.push_back(d2);
    sum.push_back(d1 + d2);
  }
  w.d1 = median(a1);
  w.d2 = median(a2);
  w.strip = median(sum);
  if (isNum(w.strip) && w.strip > 0)
    w.slope = 150.0 / w.strip;

  std::vector<const Snd*> near;
  for (const Snd& s : chart.snd)
    if (std::hypot(s.p.x - w.cx, s.p.y - w.cy) <= 750.0)
      near.push_back(&s);
  double g = 0;
  if (planeGrad(near, w.cx, w.cy, g))
    w.zgrad = g;

  double acc = 0;
  int n = 0;
  for (const Snd* s : near)
  {
    if (s->z <= 50.0 || s->z >= 200.0)
      continue;
    double d1 = distPoly(s->p, chart.l1), d2 = distPoly(s->p, chart.l2);
    if (d1 + d2 <= 0)
      continue;
    acc += s->z - (50.0 + 150.0 * d1 / (d1 + d2));
    ++n;
  }
  if (n > 0)
    w.zanom = acc / n;

  double turn = 0;
  for (const Polyline& pl : l1poly)
    for (size_t i = 1; i + 1 < pl.pts.size(); ++i)
    {
      const P& v = pl.pts[i];
      if (std::hypot(v.x - w.cx, v.y - w.cy) > 500.0)
        continue;
      double ax = v.x - pl.pts[i - 1].x, ay = v.y - pl.pts[i - 1].y;
      double bx = pl.pts[i + 1].x - v.x, by = pl.pts[i + 1].y - v.y;
      double la = std::hypot(ax, ay), lb = std::hypot(bx, by);
      if (la <= 0 || lb <= 0)
        continue;
      double dot = (ax * bx + ay * by) / (la * lb);
      dot = std::max(-1.0, std::min(1.0, dot));
      turn = std::max(turn, std::acos(dot) * 180.0 / M_PI);
    }
  w.l1turn = turn;
}

double coverage(const std::vector<Window>& ws, const std::vector<double>& v, double thr,
                double pct)
{
  double hit = 0, tot = 0;
  for (const Window& w : ws)
  {
    tot += w.len;
    double base = pct > 0 ? pct * w.strip : thr;
    if (isNum(v[w.id]) && isNum(base) && v[w.id] <= base)
      hit += w.len;
  }
  return tot > 0 ? 100.0 * hit / tot : 0.0;
}

void holdoutRow(FILE* f, const char* pred, const char* pair, const std::vector<double>& pf,
                const std::vector<double>& dA, const std::vector<double>& dB,
                const std::vector<double>& coord, const char* axis, const char* lo, const char* hi)
{
  std::vector<int> idx;
  for (size_t i = 0; i < pf.size(); ++i)
    if (isNum(pf[i]) && isNum(dA[i]) && isNum(dB[i]) && isNum(coord[i]))
      idx.push_back((int)i);
  if (idx.size() < 8)
  {
    std::fprintf(f, "%-13s %-14s %-5s n=%2zu insufficient\n", pred, pair, axis, idx.size());
    return;
  }
  std::vector<double> cv, fv;
  for (int i : idx)
  {
    cv.push_back(coord[i]);
    fv.push_back(pf[i]);
  }
  double cs = median(cv), fs = median(fv);
  auto side = [&](bool hiCoord, bool hiF, int& n) {
    double s = 0;
    n = 0;
    for (int i : idx)
    {
      if (((coord[i] >= cs) != hiCoord) || ((pf[i] >= fs) != hiF))
        continue;
      s += dA[i] - dB[i];
      ++n;
    }
    return n ? s / n : kNaN;
  };
  int n1 = 0, n2 = 0;
  double sig = side(false, false, n1) - side(false, true, n2);
  if (!isNum(sig))
  {
    std::fprintf(f, "%-13s %-14s %-5s n=%2zu unbalanced\n", pred, pair, axis, idx.size());
    return;
  }
  int m1 = 0, m2 = 0;
  double other = side(true, false, m1) - side(true, true, m2);
  bool agree = isNum(other) && ((sig > 0) == (other > 0)) && std::fabs(sig) > 1e-6 && std::fabs(other) > 1e-6;
  std::fprintf(f, "%-13s %-14s %-5s %s: sig=%+7.2f (n=%d/%d)  %s: sig=%+7.2f (n=%d/%d)  %s\n", pred, pair,
               axis, lo, sig, n1, n2, hi, other, m1, m2, agree ? "consistent" : "MISMATCH");
}

} // namespace

int main(int argc, char** argv)
{
  std::string dir = argc > 1 ? argv[1] : "data-local/inverse";
  std::string catPath = argc > 2 ? argv[2] : "backlog/glm/inverse_study/catalog.txt";

  std::vector<std::string> names;
  {
    std::ifstream f(catPath);
    std::string line;
    while (std::getline(f, line))
    {
      std::istringstream is(line);
      std::string n;
      if (!(is >> n) || n == "plot")
        continue;
      if (std::find(names.begin(), names.end(), n) == names.end())
        names.push_back(n);
    }
  }
  if (names.empty())
  {
    std::fprintf(stderr, "empty catalog\n");
    return 1;
  }

  auto ni = [&](const char* n) {
    auto it = std::find(names.begin(), names.end(), n);
    return it == names.end() ? -1 : (int)(it - names.begin());
  };
  int baseIdx = ni("base.plot");
  if (baseIdx < 0)
  {
    std::fprintf(stderr, "base.plot not in catalog\n");
    return 1;
  }

  Plot chart;
  if (!loadPlot(dir + "/base.plot", chart))
    return 1;
  std::vector<Polyline> refPolys = chain(chart.ref, 1e-3);
  std::vector<Polyline> l1Polys = chain(chart.l1, 1e-3);
  double refLen = 0;
  for (const Polyline& pl : refPolys)
    refLen += pl.len();

  std::vector<Window> wins;
  int wid = 0;
  for (const Polyline& pl : refPolys)
  {
    double L = pl.len(), s = 0;
    while (L - s > 1e-9)
    {
      double wl = std::min(500.0, L - s);
      if (L - s - wl > 0 && L - s - wl < 200.0)
        wl = L - s;
      Window w;
      w.id = wid++;
      w.s0 = s;
      w.s1 = s + wl;
      w.len = wl;
      for (double t = 0; t <= wl + 1e-9; t += 10.0)
        w.samples.push_back(pointAt(pl, s + std::min(t, wl)));
      double sx = 0, sy = 0;
      for (const P& p : w.samples)
      {
        sx += p.x;
        sy += p.y;
      }
      w.cx = sx / (double)w.samples.size();
      w.cy = sy / (double)w.samples.size();
      wins.push_back(std::move(w));
      s += wl;
    }
  }

  for (Window& w : wins)
    features(w, chart, l1Polys);

  std::vector<std::vector<Seg>> recon(names.size());
  for (size_t i = 0; i < names.size(); ++i)
  {
    Plot p;
    if (!loadPlot(dir + "/" + names[i], p))
      return 1;
    recon[i] = std::move(p.recon);
  }

  for (Window& w : wins)
  {
    w.plotP95.assign(names.size(), kNaN);
    for (size_t i = 0; i < names.size(); ++i)
    {
      std::vector<double> d;
      d.reserve(w.samples.size());
      for (const P& p : w.samples)
        d.push_back(distPoly(p, recon[i]));
      w.plotP95[i] = p95(d);
    }
    w.baseP95 = w.plotP95[baseIdx];
    for (size_t i = 0; i < names.size(); ++i)
      if (isNum(w.plotP95[i]) && (!isNum(w.bestP95) || w.plotP95[i] < w.bestP95 - 1e-9))
      {
        w.bestP95 = w.plotP95[i];
        w.bestPlot = (int)i;
      }
  }

  // ---- TSV ----
  {
    std::string tsvPath = dir + "/atlas_windows.tsv";
    FILE* f = std::fopen(tsvPath.c_str(), "w");
    std::fprintf(f, "win_id\tcx\tcy\tlen\tbase_p95\tbest_p95\tbest_plot\tstrip_width\td1\td2\t"
                    "contour_slope\tzgrad\tz_anom\tl1_turn\td_fc025\td_fc8\td_ver32\td_link4\t"
                    "d_p05\td_p3\n");
    int i025 = ni("fc0.25.plot"), i8 = ni("fc8.plot"), iv32 = ni("verify32.plot"),
        il4 = ni("link4.plot"), ip05 = ni("power0.5.plot"), ip3 = ni("power3.plot");
    for (const Window& w : wins)
    {
      auto cell = [&](double v) {
        if (isNum(v))
          std::fprintf(f, "%.3f", v);
        else
          std::fprintf(f, "NA");
      };
      std::fprintf(f, "%d\t%.2f\t%.2f\t%.1f\t", w.id, w.cx, w.cy, w.len);
      cell(w.baseP95);
      std::fprintf(f, "\t");
      cell(w.bestP95);
      std::fprintf(f, "\t%s\t", w.bestPlot >= 0 ? names[w.bestPlot].c_str() : "NA");
      cell(w.strip);
      std::fprintf(f, "\t");
      cell(w.d1);
      std::fprintf(f, "\t");
      cell(w.d2);
      std::fprintf(f, "\t");
      cell(w.slope);
      std::fprintf(f, "\t");
      cell(w.zgrad);
      std::fprintf(f, "\t");
      cell(w.zanom);
      std::fprintf(f, "\t");
      cell(w.l1turn);
      int cols[6] = {i025, i8, iv32, il4, ip05, ip3};
      for (int c : cols)
      {
        std::fprintf(f, "\t");
        cell(c >= 0 ? w.plotP95[c] : kNaN);
      }
      std::fprintf(f, "\n");
    }
    std::fclose(f);
  }

  // ---- report ----
  std::string repPath = dir + "/atlas_report.txt";
  FILE* f = std::fopen(repPath.c_str(), "w");
  std::fprintf(f, "ATLAS report: %zu plots, %zu REF chains, %.1f m, %zu windows\n", names.size(),
               refPolys.size(), refLen, wins.size());

  std::vector<double> allBest, allBase, strips, turns, zg, za, sl;
  for (const Window& w : wins)
  {
    allBest.push_back(w.bestP95);
    allBase.push_back(w.baseP95);
    strips.push_back(w.strip);
    turns.push_back(w.l1turn);
    zg.push_back(w.zgrad);
    za.push_back(w.zanom);
    sl.push_back(w.slope);
  }
  std::vector<double> d1s, d2s;
  for (const Window& w : wins)
  {
    d1s.push_back(w.d1);
    d2s.push_back(w.d2);
  }
  std::fprintf(f, "median strip %.2f m, d1 %.2f, d2 %.2f, slope %.3f, zgrad %.4f, z_anom %+.2f, l1_turn %.1f deg\n",
               median(strips), median(d1s), median(d2s), median(sl), median(zg), median(za),
               median(turns));

  std::fprintf(f, "\nReachability (length-weighted %% of REF):\n");
  std::fprintf(f, "  %-12s %10s %10s %14s\n", "threshold", "base", "best-of-49", "best-fixed");
  auto bestFixedFor = [&](double thrV, double pct) {
    double best = 0;
    int bi = -1;
    for (size_t i = 0; i < names.size(); ++i)
    {
      std::vector<double> v;
      for (const Window& w : wins)
        v.push_back(w.plotP95[i]);
      double c = coverage(wins, v, thrV, pct);
      if (c > best)
      {
        best = c;
        bi = (int)i;
      }
    }
    return std::make_pair(best, bi);
  };
  double thr[4] = {10, 25, 50, 100};
  for (int t = 0; t < 4; ++t)
  {
    auto bf = bestFixedFor(thr[t], 0);
    std::fprintf(f, "  <=%-9.0fm %9.1f%% %9.1f%% %13.1f%%", thr[t], coverage(wins, allBase, thr[t], 0),
                 coverage(wins, allBest, thr[t], 0), bf.first);
    if (bf.second >= 0)
      std::fprintf(f, " (%s)", names[bf.second].c_str());
    std::fprintf(f, "\n");
  }
  for (int pi = 0; pi < 2; ++pi)
  {
    double pct = pi == 0 ? 0.02 : 0.05;
    auto bf = bestFixedFor(0, pct);
    std::fprintf(f, "  <=%-9.0f%% %9.1f%% %9.1f%% %13.1f%%", pct * 100.0, coverage(wins, allBase, 0, pct),
                 coverage(wins, allBest, 0, pct), bf.first);
    if (bf.second >= 0)
      std::fprintf(f, " (%s)", names[bf.second].c_str());
    std::fprintf(f, "\n");
  }

  std::vector<int> dz;
  for (const Window& w : wins)
    if (isNum(w.bestP95) && w.bestP95 > 50.0)
      dz.push_back(w.id);
  std::sort(dz.begin(), dz.end(), [&](int a, int b) { return wins[a].bestP95 > wins[b].bestP95; });
  double dzLen = 0;
  for (int id : dz)
    dzLen += wins[id].len;
  std::fprintf(f, "\nDead zones (best-of-49 p95 > 50 m): %zu windows, %.1f m (%.1f%% of REF)\n", dz.size(),
               dzLen, refLen > 0 ? 100.0 * dzLen / refLen : 0.0);
  std::fprintf(f, "  %4s %10s %10s %7s %9s %9s %7s\n", "win", "cx", "cy", "len", "base", "best", "strip");
  for (size_t k = 0; k < dz.size() && k < 12; ++k)
  {
    const Window& w = wins[dz[k]];
    std::fprintf(f, "  %4d %10.1f %10.1f %7.1f %9.2f %9.2f %7.2f\n", w.id, w.cx, w.cy, w.len, w.baseP95,
                 w.bestP95, w.strip);
  }

  std::vector<int> winCount(names.size(), 0);
  for (const Window& w : wins)
    if (w.bestPlot >= 0)
      ++winCount[w.bestPlot];
  std::vector<int> ord(names.size());
  for (size_t i = 0; i < ord.size(); ++i)
    ord[i] = (int)i;
  std::sort(ord.begin(), ord.end(), [&](int a, int b) { return winCount[a] > winCount[b]; });
  std::fprintf(f, "\nWindow wins (argmin p95):\n");
  for (size_t k = 0; k < ord.size() && winCount[ord[k]] > 0; ++k)
    std::fprintf(f, "  %-18s %3d windows\n", names[ord[k]].c_str(), winCount[ord[k]]);

  std::vector<double> zgr, slp, zan, dfc025, dfc8, dver32, dlink4, dp05, dp3, xs, ys;
  int i025 = ni("fc0.25.plot"), i8 = ni("fc8.plot"), iv32 = ni("verify32.plot"),
      il4 = ni("link4.plot"), ip05 = ni("power0.5.plot"), ip3 = ni("power3.plot");
  for (const Window& w : wins)
  {
    zgr.push_back(w.zgrad);
    slp.push_back(w.slope);
    zan.push_back(w.zanom);
    dfc025.push_back(i025 >= 0 ? w.plotP95[i025] : kNaN);
    dfc8.push_back(i8 >= 0 ? w.plotP95[i8] : kNaN);
    dver32.push_back(iv32 >= 0 ? w.plotP95[iv32] : kNaN);
    dlink4.push_back(il4 >= 0 ? w.plotP95[il4] : kNaN);
    dp05.push_back(ip05 >= 0 ? w.plotP95[ip05] : kNaN);
    dp3.push_back(ip3 >= 0 ? w.plotP95[ip3] : kNaN);
    xs.push_back(w.cx);
    ys.push_back(w.cy);
  }
  std::fprintf(f, "\nSpatial holdout (delta = p95(A) - p95(B); sig<0 means high feature favours A)\n");
  std::fprintf(f, "  predictor     pair           axis  west/lower half                             east/upper half\n");
  const char* pairs[3] = {"fc8_vs_fc025", "link4_vs_v32", "p05_vs_p3"};
  std::vector<double>* A[3] = {&dfc8, &dlink4, &dp05};
  std::vector<double>* B[3] = {&dfc025, &dver32, &dp3};
  for (int p = 0; p < 3; ++p)
  {
    holdoutRow(f, "zgrad", pairs[p], zgr, *A[p], *B[p], xs, "x", "west", "east");
    holdoutRow(f, "zgrad", pairs[p], zgr, *A[p], *B[p], ys, "y", "south", "north");
    holdoutRow(f, "slope", pairs[p], slp, *A[p], *B[p], xs, "x", "west", "east");
    holdoutRow(f, "slope", pairs[p], slp, *A[p], *B[p], ys, "y", "south", "north");
    if (p == 2)
    {
      holdoutRow(f, "z_anom", pairs[p], zan, *A[p], *B[p], xs, "x", "west", "east");
      holdoutRow(f, "z_anom", pairs[p], zan, *A[p], *B[p], ys, "y", "south", "north");
    }
  }
  std::fclose(f);
  std::printf("wrote %s/atlas_windows.tsv, %s/atlas_report.txt\n", dir.c_str(), dir.c_str());
  return 0;
}
