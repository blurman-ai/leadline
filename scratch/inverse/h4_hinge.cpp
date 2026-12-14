// H4: exact 1-factor comparison of navier hinge ON (link4.plot) vs OFF (nohinge.plot).
// Same 500 m REF windows as atlas.cpp, visible-only escarpment asymmetry features,
// spatial holdout tests, and probe sweep on the remaining worst dead zones.
// Usage: h4_hinge [data-dir]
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
const double kPi = 3.14159265358979323846;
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
  double d1 = kNaN, d2 = kNaN, strip = kNaN, zgrad = kNaN, l1turn = kNaN;
  double sShallow = kNaN, sDeepL2 = kNaN, sDeepSnd = kNaN;
  double asymRatio = kNaN, asymSnd = kNaN;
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

// Visible-only escarpment asymmetry: chart L1 (50 m), L2 (200 m), soundings.
void asymmetry(Window& w, const Plot& chart)
{
  double shallow = -1e300;
  std::vector<double> deep;
  for (const Snd& s : chart.snd)
  {
    double r = std::hypot(s.p.x - w.cx, s.p.y - w.cy);
    double d1 = distPoly(s.p, chart.l1);
    if (s.z < 50.0 && r <= 800.0)
      shallow = std::max(shallow, (50.0 - s.z) / std::max(10.0, d1));
    else if (s.z > 50.0 && r <= 1500.0)
      deep.push_back((s.z - 50.0) / std::max(10.0, d1));
  }
  if (shallow > -1e299)
    w.sShallow = shallow;
  w.sDeepSnd = median(deep);
  if (isNum(w.strip) && w.strip > 0)
    w.sDeepL2 = 150.0 / w.strip;
  if (isNum(w.sShallow) && isNum(w.sDeepL2))
    w.asymRatio = w.sShallow / std::max(1e-4, w.sDeepL2);
  if (isNum(w.sShallow) && isNum(w.sDeepSnd))
    w.asymSnd = w.sShallow / std::max(1e-4, w.sDeepSnd);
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

  std::vector<const Snd*> near;
  for (const Snd& s : chart.snd)
    if (std::hypot(s.p.x - w.cx, s.p.y - w.cy) <= 750.0)
      near.push_back(&s);
  double g = 0;
  if (planeGrad(near, w.cx, w.cy, g))
    w.zgrad = g;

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
      turn = std::max(turn, std::acos(dot) * 180.0 / kPi);
    }
  w.l1turn = turn;

  asymmetry(w, chart);
}

double pearson(const std::vector<double>& a, const std::vector<double>& b, int& n)
{
  double sa = 0, sb = 0, saa = 0, sbb = 0, sab = 0;
  n = 0;
  for (size_t i = 0; i < a.size() && i < b.size(); ++i)
  {
    if (!isNum(a[i]) || !isNum(b[i]))
      continue;
    sa += a[i];
    sb += b[i];
    saa += a[i] * a[i];
    sbb += b[i] * b[i];
    sab += a[i] * b[i];
    ++n;
  }
  if (n < 3)
    return kNaN;
  double dn = (double)n;
  double va = dn * saa - sa * sa, vb = dn * sbb - sb * sb;
  if (va <= 0 || vb <= 0)
    return kNaN;
  return (dn * sab - sa * sb) / std::sqrt(va * vb);
}

// Median-split holdout: sig = mean(delta|coord low, feat low) - mean(delta|coord low, feat high).
void holdoutRow(FILE* f, const char* pred, const std::vector<double>& pf,
                const std::vector<double>& delta, const std::vector<double>& coord,
                const char* axis, const char* loName, const char* hiName)
{
  std::vector<int> idx;
  for (size_t i = 0; i < pf.size(); ++i)
    if (isNum(pf[i]) && isNum(delta[i]) && isNum(coord[i]))
      idx.push_back((int)i);
  if (idx.size() < 8)
  {
    std::fprintf(f, "  %-12s %-5s n=%2zu insufficient\n", pred, axis, idx.size());
    return;
  }
  std::vector<double> cv, fv, dv;
  for (int i : idx)
  {
    cv.push_back(coord[i]);
    fv.push_back(pf[i]);
    dv.push_back(delta[i]);
  }
  double cs = median(cv), fs = median(fv);
  auto side = [&](bool hiCoord, bool hiF, int& n) {
    double s = 0;
    n = 0;
    for (int i : idx)
    {
      if (((coord[i] >= cs) != hiCoord) || ((pf[i] >= fs) != hiF))
        continue;
      s += delta[i];
      ++n;
    }
    return n ? s / n : kNaN;
  };
  int n1 = 0, n2 = 0;
  double sig = side(false, false, n1) - side(false, true, n2);
  if (!isNum(sig))
  {
    std::fprintf(f, "  %-12s %-5s n=%2zu unbalanced\n", pred, axis, idx.size());
    return;
  }
  int m1 = 0, m2 = 0;
  double other = side(true, false, m1) - side(true, true, m2);
  bool agree = isNum(other) && ((sig > 0) == (other > 0)) && std::fabs(sig) > 1e-6 &&
               std::fabs(other) > 1e-6;
  int rn = 0;
  double r = pearson(fv, dv, rn);
  std::fprintf(f, "  %-12s %-5s %s sig=%+8.2f (n=%2d/%2d)  %s sig=%+8.2f (n=%2d/%2d)  r=%+6.3f (n=%2d)  %s\n",
               pred, axis, loName, sig, n1, n2, hiName, other, m1, m2, r, rn,
               agree ? "consistent" : "MISMATCH");
}

const char* const kProbes[5] = {"nohinge", "kink", "curvp1", "nohinge_p3", "bank1"};
const int kDeadZones[5] = {18, 19, 24, 31, 44};

} // namespace

int main(int argc, char** argv)
{
  std::string dir = argc > 1 ? argv[1] : "data-local/inverse";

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

  const int kPlotCount = 6; // link4 + 5 probes
  const char* const kPlotNames[kPlotCount] = {"link4", "nohinge", "kink", "curvp1", "nohinge_p3", "bank1"};
  std::vector<std::vector<Seg>> recon(kPlotCount);
  for (int i = 0; i < kPlotCount; ++i)
  {
    Plot p;
    if (!loadPlot(dir + "/" + kPlotNames[i] + ".plot", p))
      return 1;
    recon[i] = std::move(p.recon);
  }

  std::vector<std::vector<double>> pp(wins.size(), std::vector<double>(kPlotCount, kNaN));
  for (size_t wi = 0; wi < wins.size(); ++wi)
  {
    const Window& w = wins[wi];
    for (int i = 0; i < kPlotCount; ++i)
    {
      std::vector<double> d;
      d.reserve(w.samples.size());
      for (const P& p : w.samples)
        d.push_back(distPoly(p, recon[i]));
      pp[wi][i] = p95(d);
    }
  }

  std::vector<double> delta(wins.size(), kNaN), xs, ys, d1s, strips, zg, turns;
  std::vector<double> sSh, sDl2, sDsn, aRatio, aSnd;
  for (size_t wi = 0; wi < wins.size(); ++wi)
  {
    const Window& w = wins[wi];
    delta[wi] = pp[wi][0] - pp[wi][1]; // p95(nohinge) - p95(link4); <0 means nohinge helps
    xs.push_back(w.cx);
    ys.push_back(w.cy);
    d1s.push_back(w.d1);
    strips.push_back(w.strip);
    zg.push_back(w.zgrad);
    turns.push_back(w.l1turn);
    sSh.push_back(w.sShallow);
    sDl2.push_back(w.sDeepL2);
    sDsn.push_back(w.sDeepSnd);
    aRatio.push_back(w.asymRatio);
    aSnd.push_back(w.asymSnd);
  }

  // ---- per-window TSV ----
  {
    std::string tsvPath = dir + "/h4_windows.tsv";
    FILE* f = std::fopen(tsvPath.c_str(), "w");
    std::fprintf(f, "win_id\tcx\tcy\tlen\tp95_link4\tp95_nohinge\tdelta\t"
                    "s_shallow\ts_deep_l2\ts_deep_snd\tasym_ratio\tasym_snd\t"
                    "strip_width\td1\tzgrad\tl1_turn\t"
                    "p95_kink\tp95_curvp1\tp95_nohinge_p3\tp95_bank1\n");
    auto cell = [&](double v) {
      if (isNum(v))
        std::fprintf(f, "%.4f", v);
      else
        std::fprintf(f, "NA");
    };
    for (const Window& w : wins)
    {
      const std::vector<double>& v = pp[w.id];
      std::fprintf(f, "%d\t%.2f\t%.2f\t%.1f\t", w.id, w.cx, w.cy, w.len);
      cell(v[0]);
      std::fprintf(f, "\t");
      cell(v[1]);
      std::fprintf(f, "\t");
      cell(delta[w.id]);
      double col[9] = {w.sShallow, w.sDeepL2, w.sDeepSnd, w.asymRatio, w.asymSnd,
                       w.strip,    w.d1,      w.zgrad,     w.l1turn};
      for (double c : col)
      {
        std::fprintf(f, "\t");
        cell(c);
      }
      // tail probes: kink, curvp1, nohinge_p3, bank1
      std::fprintf(f, "\t");
      cell(v[2]);
      std::fprintf(f, "\t");
      cell(v[3]);
      std::fprintf(f, "\t");
      cell(v[4]);
      std::fprintf(f, "\t");
      cell(v[5]);
      std::fprintf(f, "\n");
    }
    std::fclose(f);
  }

  // ---- report ----
  std::string repPath = dir + "/h4_report.txt";
  FILE* f = std::fopen(repPath.c_str(), "w");
  std::fprintf(f, "H4 hinge 1-factor: link4 (navier hinge ON) vs nohinge (navier hinge OFF)\n");
  std::fprintf(f, "REF windows: %zu, REF length %.1f m (500 m windows from base.plot)\n", wins.size(),
               refLen);
  {
    std::vector<double> l4, nh;
    for (const Window& w : wins)
    {
      l4.push_back(pp[w.id][0]);
      nh.push_back(pp[w.id][1]);
    }
    std::fprintf(f, "median p95: link4 %.2f m, nohinge %.2f m\n", median(l4), median(nh));
  }

  // [1] one-factor comparison
  int helped = 0, hurt = 0, neutral = 0;
  double sum = 0, absSum = 0;
  int nd = 0;
  for (size_t wi = 0; wi < wins.size(); ++wi)
  {
    if (!isNum(delta[wi]))
      continue;
    sum += delta[wi];
    absSum += std::fabs(delta[wi]);
    ++nd;
    if (delta[wi] < -10.0)
      ++helped;
    else if (delta[wi] > 10.0)
      ++hurt;
    else
      ++neutral;
  }
  std::fprintf(f, "\n[1] delta = p95(nohinge) - p95(link4)  (<0: nohinge helps)\n");
  std::fprintf(f, "    helped %d, hurt %d, neutral %d  (|delta| > 10 m)\n", helped, hurt, neutral);
  std::fprintf(f, "    mean delta %+.2f m, median %+.2f m, mean |delta| %.2f m (n=%d)\n", sum / nd,
               median(delta), absSum / nd, nd);

  std::vector<int> ord(wins.size());
  for (size_t i = 0; i < ord.size(); ++i)
    ord[i] = (int)i;
  std::sort(ord.begin(), ord.end(), [&](int a, int b) { return delta[a] < delta[b]; });
  auto printRow = [&](FILE* out, int wi) {
    const Window& w = wins[wi];
    std::fprintf(out, "    %3d %10.1f %10.1f  link4 %8.2f  nohinge %8.2f  delta %+8.2f  strip %7.1f\n", w.id,
                 w.cx, w.cy, pp[wi][0], pp[wi][1], delta[wi], w.strip);
  };
  std::fprintf(f, "    top 8 wins (nohinge better):\n    %3s %10s %10s  %s\n", "win", "cx", "cy", "");
  for (size_t k = 0; k < ord.size() && k < 8; ++k)
    if (isNum(delta[ord[k]]) && delta[ord[k]] < 0)
      printRow(f, ord[k]);
  std::fprintf(f, "    top 8 regressions (nohinge worse):\n");
  for (int k = (int)ord.size() - 1; k >= 0 && k >= (int)ord.size() - 8; --k)
    if (isNum(delta[ord[k]]) && delta[ord[k]] > 0)
      printRow(f, ord[k]);

  // [2] asymmetry feature summary
  std::fprintf(f, "\n[2] visible-only escarpment asymmetry (medians over windows)\n");
  std::fprintf(f, "    s_shallow %.4f   s_deep_l2 %.4f   s_deep_snd %.4f\n", median(sSh), median(sDl2),
               median(sDsn));
  std::fprintf(f, "    asym_ratio %.4f   asym_snd %.4f\n", median(aRatio), median(aSnd));
  std::fprintf(f, "    strip_width %.1f m   d1_med %.1f m   zgrad %.4f   l1_turn %.1f deg\n",
               median(strips), median(d1s), median(zg), median(turns));
  {
    int nSh = 0, nDl = 0, nDs = 0;
    for (size_t wi = 0; wi < wins.size(); ++wi)
    {
      nSh += isNum(sSh[wi]) ? 1 : 0;
      nDl += isNum(sDl2[wi]) ? 1 : 0;
      nDs += isNum(sDsn[wi]) ? 1 : 0;
    }
    std::fprintf(f, "    defined: s_shallow %d/%zu, s_deep_l2 %d/%zu, s_deep_snd %d/%zu\n", nSh,
                 wins.size(), nDl, wins.size(), nDs, wins.size());
  }

  // [3] spatial holdout
  std::fprintf(f, "\n[3] spatial holdout, delta = p95(nohinge) - p95(link4) (<0: nohinge helps)\n");
  std::fprintf(f, "    sig = mean(delta|coord low, feat low) - mean(delta|coord low, feat high)\n");
  const char* preds[5] = {"asym_ratio", "asym_snd", "s_shallow", "strip_width", "zgrad"};
  std::vector<double>* pv[5] = {&aRatio, &aSnd, &sSh, &strips, &zg};
  for (int p = 0; p < 5; ++p)
  {
    holdoutRow(f, preds[p], *pv[p], delta, xs, "x", "west ", "east ");
    holdoutRow(f, preds[p], *pv[p], delta, ys, "y", "south", "north");
  }

  // [4] probe sweep on remaining worst dead zones
  std::fprintf(f, "\n[4] remaining worst dead zones: p95 vs link4 (m)\n");
  std::fprintf(f, "    %3s %10s %10s %8s", "win", "cx", "cy", "link4");
  for (const char* p : kProbes)
    std::fprintf(f, " %11s", p);
  std::fprintf(f, "\n");
  for (int k = 0; k < 5; ++k)
  {
    int wi = kDeadZones[k];
    if (wi < 0 || wi >= (int)wins.size())
      continue;
    const Window& w = wins[wi];
    std::fprintf(f, "    %3d %10.1f %10.1f %8.2f", w.id, w.cx, w.cy, pp[wi][0]);
    for (int i = 1; i < kPlotCount; ++i)
      std::fprintf(f, " %11.2f", pp[wi][i]);
    std::fprintf(f, "\n");
  }
  std::fprintf(f, "\n    delta vs link4 (m):\n");
  for (int k = 0; k < 5; ++k)
  {
    int wi = kDeadZones[k];
    if (wi < 0 || wi >= (int)wins.size())
      continue;
    std::fprintf(f, "    %3d %10.1f %10.1f %8s", wi, wins[wi].cx, wins[wi].cy, "-");
    for (int i = 1; i < kPlotCount; ++i)
      std::fprintf(f, " %+11.2f", pp[wi][i] - pp[wi][0]);
    std::fprintf(f, "\n");
  }
  std::fclose(f);

  std::printf("wrote %s/h4_windows.tsv, %s/h4_report.txt\n", dir.c_str(), dir.c_str());
  std::ifstream rf(repPath);
  std::string line;
  while (std::getline(rf, line))
    std::printf("%s\n", line.c_str());
  return 0;
}
