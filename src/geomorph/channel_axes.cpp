#include "geomorph/channel_axes.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <numeric>
#include <queue>
#include <set>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <utility>

// Port of the #237 rI3 research detector. Every constant keeps its research name and meaning
// (backlog/glm/237/session3/AXIS_RULE_237_*.md). Python `None` is NaN here.

namespace leadline::channels
{
namespace
{

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
constexpr double kInf = std::numeric_limits<double>::infinity();

constexpr std::array<double, 6> SIGMA_CELLS{1.6, 2.4, 3.6, 5.4, 8.1, 12.1};
constexpr double HP_EXP = 2.0;
constexpr double R_MIN = 0.030;
constexpr double Z_MARGIN_FRAC = 0.02;
constexpr double MIN_AXIS_LEN_DX = 8.0;
constexpr double MIN_ASPECT = 1.2;
constexpr double COMPACT_RATIO = 28.0;
constexpr double LENS_END_FRAC = 0.10;
constexpr double LENS_SHAPE_MIN = 0.75;
constexpr double BRIDGE_GAP_W = 4.0;
constexpr double BRIDGE_GAP_COS = 0.8;
constexpr double DX_FRAC = 1.0;
constexpr double PATH_SMOOTH = 3.0;
constexpr int WIDTH_ITERS = 3;
constexpr double WIDTH_STEP_FRAC = 0.5;
constexpr double WIDTH_SEARCH = 2.2;
constexpr double WIDTH_MAX_GRID = 0.25;
constexpr double WIDTH_GROW = 1.15;
constexpr double ZOC_A = 0.5;
constexpr double ZOC_B = 0.01;
constexpr double BRIDGE_SND = 2.0;
constexpr double SND_ALONG = 1.0;
constexpr double SND_CONSIST_RELIEF = 1.0;
constexpr double SND_WIN = 0.6;
constexpr double BRACKET_W = 1.5;
constexpr double PLATEAU_FRAC = 0.5;
constexpr double RECENTER_MAX = 0.75;
constexpr double HUMP_FRAC = 0.50;
constexpr double CLOSED_PIT_ASPECT_MAX = 14.0;
constexpr double CLOSED_END_REACH_W = 4.0;
constexpr double CLOSED_END_STEP_W = 0.25;
constexpr double GAP_SIG_FRAC = 1.0;
constexpr int CLOSED_COMP_SMALL_N = 16;
constexpr double SND_ANOM_FRAC = 0.25;
constexpr double CLUSTER_SND_FRAC = 0.5;
constexpr double OPEN_EXT_REACH_W = 4.0;
constexpr double OPEN_EXT_TURN = 0.3;
constexpr double SND_RIDGE_SIGMA = 1.0;
constexpr int SND_RECENTER_ITERS = 3;
constexpr double W_BED_WIDTH_FRAC = 0.80;

using P2 = std::array<double, 2>;
using Field = std::vector<double>;

[[nodiscard]] bool fin(double v) { return std::isfinite(v); }

[[nodiscard]] double sig(double tolZ, double cz)
{
  return fin(cz) ? std::max(tolZ, ZOC_A + ZOC_B * std::max(cz, 0.0)) : tolZ;
}

[[nodiscard]] double medianOf(std::vector<double> v)
{
  v.erase(std::remove_if(v.begin(), v.end(), [](double a) { return !fin(a); }), v.end());
  if (v.empty())
    return kNaN;
  const std::size_t n = v.size();
  std::sort(v.begin(), v.end());
  return (n % 2 == 1) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

// numpy.percentile (linear) over finite values.
[[nodiscard]] double percentile(std::vector<double> v, double q)
{
  if (v.empty())
    return kNaN;
  std::sort(v.begin(), v.end());
  const double pos = q / 100.0 * static_cast<double>(v.size() - 1);
  const auto lo = static_cast<std::size_t>(std::floor(pos));
  const std::size_t hi = std::min(lo + 1, v.size() - 1);
  return v[lo] + (pos - static_cast<double>(lo)) * (v[hi] - v[lo]);
}

[[nodiscard]] std::vector<double> gaussKernel(double sigma)
{
  const int r = std::max(1, static_cast<int>(std::ceil(3.0 * sigma)));
  std::vector<double> k(static_cast<std::size_t>(2 * r + 1));
  double s = 0.0;
  for (int t = -r; t <= r; ++t)
  {
    const double v = std::exp(-0.5 * (t / sigma) * (t / sigma));
    k[static_cast<std::size_t>(t + r)] = v;
    s += v;
  }
  for (double &v : k)
    v /= s;
  return k;
}

// Separable Gaussian blur with zero outside the grid.
[[nodiscard]] Field blurZero(const Field &a, int nx, int ny, double sigma)
{
  if (nx < 2 || ny < 2)
    return a;
  const std::vector<double> k = gaussKernel(sigma);
  const int r = static_cast<int>(k.size() / 2);
  Field tmp(a.size(), 0.0);
  for (int j = 0; j < ny; ++j)
  {
    const double *row = &a[static_cast<std::size_t>(j) * nx];
    double *o = &tmp[static_cast<std::size_t>(j) * nx];
    for (int i = 0; i < nx; ++i)
    {
      double acc = 0.0;
      const int t0 = std::max(-r, -i), t1 = std::min(r, nx - 1 - i);
      for (int t = t0; t <= t1; ++t)
        acc += k[static_cast<std::size_t>(t + r)] * row[i + t];
      o[i] = acc;
    }
  }
  Field out(a.size(), 0.0);
  for (int j = 0; j < ny; ++j)
  {
    double *o = &out[static_cast<std::size_t>(j) * nx];
    const int t0 = std::max(-r, -j), t1 = std::min(r, ny - 1 - j);
    for (int t = t0; t <= t1; ++t)
    {
      const double w = k[static_cast<std::size_t>(t + r)];
      const double *src = &tmp[static_cast<std::size_t>(j + t) * nx];
      for (int i = 0; i < nx; ++i)
        o[i] += w * src[i];
    }
  }
  return out;
}

// Normalised blur over finite cells; NaN where the finite weight is <= 0.08.
void blurFinite(const Field &z, int nx, int ny, double sigma, Field &out, Field &den)
{
  Field zf(z.size()), w(z.size());
  for (std::size_t q = 0; q < z.size(); ++q)
  {
    const bool f = fin(z[q]);
    zf[q] = f ? z[q] : 0.0;
    w[q] = f ? 1.0 : 0.0;
  }
  const Field num = blurZero(zf, nx, ny, sigma);
  den = blurZero(w, nx, ny, sigma);
  out.assign(z.size(), kNaN);
  for (std::size_t q = 0; q < z.size(); ++q)
    if (den[q] > 0.08)
      out[q] = num[q] / den[q];
}

struct G
{
  int nx, ny;
  double dx, x0, y0;
  [[nodiscard]] double xmax() const { return x0 + (nx - 1) * dx; }
  [[nodiscard]] double ymax() const { return y0 + (ny - 1) * dx; }
  [[nodiscard]] bool inside(double x, double y) const { return x0 <= x && x <= xmax() && y0 <= y && y <= ymax(); }
};

[[nodiscard]] double bilinear(const Field &a, const G &g, double x, double y, double fill = kNaN)
{
  if (g.nx < 2 || g.ny < 2)
    return fill;
  const double fi = (x - g.x0) / g.dx, fj = (y - g.y0) / g.dx;
  if (!(fi >= 0.0 && fi <= g.nx - 1 && fj >= 0.0 && fj <= g.ny - 1))
    return fill;
  int i0 = static_cast<int>(std::floor(fi)), j0 = static_cast<int>(std::floor(fj));
  i0 = std::clamp(i0, 0, g.nx - 2);
  j0 = std::clamp(j0, 0, g.ny - 2);
  const double di = fi - i0, dj = fj - j0;
  const auto at = [&](int j, int i) { return a[static_cast<std::size_t>(j) * g.nx + i]; };
  return at(j0, i0) * (1 - di) * (1 - dj) + at(j0, i0 + 1) * di * (1 - dj) + at(j0 + 1, i0) * (1 - di) * dj +
         at(j0 + 1, i0 + 1) * di * dj;
}

// numpy.gradient along one axis (central inside, first-order one-sided at the edges).
[[nodiscard]] Field gradient(const Field &a, int nx, int ny, double h, bool alongX)
{
  Field g(a.size(), 0.0);
  const int n = alongX ? nx : ny;
  for (int j = 0; j < ny; ++j)
    for (int i = 0; i < nx; ++i)
    {
      const int k = alongX ? i : j;
      const auto at = [&](int kk)
      { return alongX ? a[static_cast<std::size_t>(j) * nx + kk] : a[static_cast<std::size_t>(kk) * nx + i]; };
      double v;
      if (n < 2)
        v = 0.0;
      else if (k == 0)
        v = (at(1) - at(0)) / h;
      else if (k == n - 1)
        v = (at(n - 1) - at(n - 2)) / h;
      else
        v = (at(k + 1) - at(k - 1)) / (2.0 * h);
      g[static_cast<std::size_t>(j) * nx + i] = v;
    }
  return g;
}

struct Ridge
{
  Field R, vnx, vny, smap;
  double zRng = 0.0;
};

[[nodiscard]] Ridge ridgeResponse(const Field &z, const G &g)
{
  const int nx = g.nx, ny = g.ny;
  const std::size_t N = z.size();
  Ridge rr{Field(N, 0.0), Field(N, 0.0), Field(N, 1.0), Field(N, g.dx), 0.0};
  std::vector<double> zw;
  for (double v : z)
    if (fin(v))
      zw.push_back(v);
  if (zw.size() < 16)
    return rr;
  double zr = percentile(zw, 95) - percentile(zw, 5);
  if (!fin(zr) || zr <= 1e-9)
    zr = std::max(*std::max_element(zw.begin(), zw.end()) - *std::min_element(zw.begin(), zw.end()), 1e-9);
  rr.zRng = zr;
  Field zs, den;
  for (double sigPx : SIGMA_CELLS)
  {
    const double sigM = sigPx * g.dx;
    blurFinite(z, nx, ny, sigPx, zs, den);
    std::size_t okN = 0;
    for (double d : den)
      okN += d > 0.08 ? 1 : 0;
    if (okN < 16)
      continue;
    const Field gy = gradient(zs, nx, ny, g.dx, false), gx = gradient(zs, nx, ny, g.dx, true);
    const Field dxx = gradient(gx, nx, ny, g.dx, true), dyy = gradient(gy, nx, ny, g.dx, false);
    const Field gyx = gradient(gy, nx, ny, g.dx, true), gxy = gradient(gx, nx, ny, g.dx, false);
    const double scale = std::pow(sigM, HP_EXP) / zr;
    for (std::size_t q = 0; q < N; ++q)
    {
      double a_xx = dxx[q], a_yy = dyy[q], a_xy = 0.5 * (gyx[q] + gxy[q]);
      if (!(fin(a_xx) && fin(a_yy) && fin(a_xy)))
        a_xx = a_yy = a_xy = 0.0;
      const double half = 0.5 * (a_xx - a_yy);
      const double disc = std::sqrt(half * half + a_xy * a_xy);
      const double tr = a_xx + a_yy;
      const double l1 = 0.5 * tr - disc, l2 = 0.5 * tr + disc;
      const double a = std::max(-l1, 0.0);
      const double linefac = a > 1e-12 ? std::clamp((a + l2) / a, 0.0, 1.0) : 0.0;
      double Rs = linefac * a * scale;
      if (!(den[q] > 0.08) || !fin(Rs))
        Rs = 0.0;
      if (Rs > rr.R[q] && Rs > 0.0)
      {
        const double theta = 0.5 * std::atan2(2.0 * a_xy, a_xx - a_yy);
        rr.R[q] = Rs;
        rr.vnx[q] = -std::sin(theta);
        rr.vny[q] = std::cos(theta);
        rr.smap[q] = sigM;
      }
    }
  }
  return rr;
}

[[nodiscard]] std::vector<char> nmsRidge(const Ridge &rr, const G &g)
{
  const std::size_t N = rr.R.size();
  std::vector<char> keep(N, 0);
  const double d = 1.1 * g.dx;
  for (int j = 0; j < g.ny; ++j)
    for (int i = 0; i < g.nx; ++i)
    {
      const std::size_t q = static_cast<std::size_t>(j) * g.nx + i;
      const double R = rr.R[q];
      if (!(R > R_MIN))
        continue;
      const double wx = g.x0 + i * g.dx, wy = g.y0 + j * g.dx;
      const double Rp = bilinear(rr.R, g, wx + rr.vnx[q] * d, wy + rr.vny[q] * d, 0.0);
      const double Rm = bilinear(rr.R, g, wx - rr.vnx[q] * d, wy - rr.vny[q] * d, 0.0);
      keep[q] = (R >= Rp && R >= Rm && (R > Rp || R > Rm)) ? 1 : 0;
    }
  return keep;
}

// ---------------- graph path extraction ----------------
using Pix = std::pair<int, int>; // (j, i)

// Dijkstra over 8-connected pixels of `pix` from `start`; returns (dist, prev, farthest).
void dijkstraPath(const std::vector<Pix> &pix, const std::map<Pix, int> &index, int start, std::vector<double> &dist,
                  std::vector<int> &prev, int &far)
{
  dist.assign(pix.size(), kInf);
  prev.assign(pix.size(), -1);
  dist[static_cast<std::size_t>(start)] = 0.0;
  using QE = std::pair<double, int>;
  std::priority_queue<QE, std::vector<QE>, std::greater<>> heap;
  heap.push({0.0, start});
  while (!heap.empty())
  {
    const auto [d, u] = heap.top();
    heap.pop();
    if (d > dist[static_cast<std::size_t>(u)] + 1e-12)
      continue;
    const auto [j, i] = pix[static_cast<std::size_t>(u)];
    for (int dj = -1; dj <= 1; ++dj)
      for (int di = -1; di <= 1; ++di)
      {
        if (dj == 0 && di == 0)
          continue;
        const auto it = index.find({j + dj, i + di});
        if (it == index.end())
          continue;
        const int v = it->second;
        const double nd = d + ((dj != 0 && di != 0) ? 1.41421356237 : 1.0);
        if (nd < dist[static_cast<std::size_t>(v)] - 1e-12)
        {
          dist[static_cast<std::size_t>(v)] = nd;
          prev[static_cast<std::size_t>(v)] = u;
          heap.push({nd, v});
        }
      }
  }
  far = start;
  double best = -1.0;
  for (std::size_t k = 0; k < dist.size(); ++k)
    if (fin(dist[k]) && dist[k] > best)
    {
      best = dist[k];
      far = static_cast<int>(k);
    }
}

[[nodiscard]] std::vector<std::vector<Pix>> connected8(const std::set<Pix> &work)
{
  std::vector<std::vector<Pix>> subs;
  std::set<Pix> seen;
  for (const Pix &p : work)
  {
    if (seen.count(p))
      continue;
    std::vector<Pix> sub;
    std::queue<Pix> q;
    q.push(p);
    seen.insert(p);
    while (!q.empty())
    {
      const Pix c = q.front();
      q.pop();
      sub.push_back(c);
      for (int dj = -1; dj <= 1; ++dj)
        for (int di = -1; di <= 1; ++di)
        {
          if (dj == 0 && di == 0)
            continue;
          const Pix nb{c.first + dj, c.second + di};
          if (work.count(nb) && !seen.count(nb))
          {
            seen.insert(nb);
            q.push(nb);
          }
        }
    }
    subs.push_back(std::move(sub));
  }
  return subs;
}

[[nodiscard]] std::vector<std::vector<Pix>> extractPaths(const std::vector<char> &mask, const G &g, int minLenPx)
{
  std::set<Pix> all;
  for (int j = 0; j < g.ny; ++j)
    for (int i = 0; i < g.nx; ++i)
      if (mask[static_cast<std::size_t>(j) * g.nx + i])
        all.insert({j, i});
  std::vector<std::vector<Pix>> paths;
  for (const std::vector<Pix> &comp : connected8(all))
  {
    if (static_cast<int>(comp.size()) < minLenPx)
      continue;
    std::set<Pix> work(comp.begin(), comp.end());
    while (static_cast<int>(work.size()) >= minLenPx)
    {
      std::vector<Pix> bestPath;
      for (const std::vector<Pix> &sub : connected8(work))
      {
        if (static_cast<int>(sub.size()) < minLenPx)
        {
          for (const Pix &p : sub)
            work.erase(p);
          continue;
        }
        std::map<Pix, int> index;
        for (std::size_t k = 0; k < sub.size(); ++k)
          index[sub[k]] = static_cast<int>(k);
        int start = 0;
        for (std::size_t k = 1; k < sub.size(); ++k)
          if (sub[k].first + sub[k].second <
              sub[static_cast<std::size_t>(start)].first + sub[static_cast<std::size_t>(start)].second)
            start = static_cast<int>(k);
        std::vector<double> dist;
        std::vector<int> prev;
        int far1 = 0, far2 = 0;
        dijkstraPath(sub, index, start, dist, prev, far1);
        dijkstraPath(sub, index, far1, dist, prev, far2);
        std::vector<int> pidx;
        for (int cur = far2; cur != -1; cur = prev[static_cast<std::size_t>(cur)])
        {
          pidx.push_back(cur);
          if (cur == far1)
            break;
        }
        std::reverse(pidx.begin(), pidx.end());
        if (static_cast<int>(pidx.size()) < minLenPx)
        {
          for (const Pix &p : sub)
            work.erase(p);
          continue;
        }
        if (bestPath.empty() || pidx.size() > bestPath.size())
        {
          bestPath.clear();
          for (int t : pidx)
            bestPath.push_back(sub[static_cast<std::size_t>(t)]);
        }
      }
      if (bestPath.empty())
        break;
      for (const Pix &p : bestPath)
        work.erase(p);
      paths.push_back(std::move(bestPath));
    }
  }
  return paths;
}

// ---------------- polylines ----------------
using Poly = std::vector<P2>;

[[nodiscard]] Poly smoothPolyline(const Poly &pts, double sigma)
{
  const int n = static_cast<int>(pts.size());
  if (n < 3 || sigma <= 0)
    return pts;
  const std::vector<double> k = gaussKernel(sigma);
  const int r = static_cast<int>(k.size() / 2);
  Poly out(pts.size());
  for (int c = 0; c < 2; ++c)
    for (int q = 0; q < n; ++q)
    {
      double acc = 0.0;
      for (int t = -r; t <= r; ++t)
        acc += k[static_cast<std::size_t>(t + r)] * pts[static_cast<std::size_t>(std::clamp(q + t, 0, n - 1))][c];
      out[static_cast<std::size_t>(q)][c] = acc;
    }
  return out;
}

[[nodiscard]] std::vector<double> cumLen(const Poly &pts)
{
  std::vector<double> cum(pts.size(), 0.0);
  for (std::size_t k = 1; k < pts.size(); ++k)
    cum[k] = cum[k - 1] + std::hypot(pts[k][0] - pts[k - 1][0], pts[k][1] - pts[k - 1][1]);
  return cum;
}

// numpy.interp on a non-decreasing abscissa.
[[nodiscard]] double interp(double s, const std::vector<double> &xs, const std::vector<double> &ys)
{
  if (s <= xs.front())
    return ys.front();
  if (s >= xs.back())
    return ys.back();
  const auto it = std::upper_bound(xs.begin(), xs.end(), s);
  const std::size_t k = static_cast<std::size_t>(it - xs.begin());
  const double x0 = xs[k - 1], x1 = xs[k];
  if (x1 - x0 <= 0.0)
    return ys[k];
  return ys[k - 1] + (s - x0) / (x1 - x0) * (ys[k] - ys[k - 1]);
}

[[nodiscard]] Poly resampleN(const Poly &pts, const std::vector<double> &cum, int n)
{
  std::vector<double> xs(pts.size()), ys(pts.size());
  for (std::size_t k = 0; k < pts.size(); ++k)
    xs[k] = pts[k][0], ys[k] = pts[k][1];
  const double total = cum.back();
  Poly out(static_cast<std::size_t>(n));
  for (int q = 0; q < n; ++q)
  {
    const double s = n > 1 ? total * q / (n - 1) : 0.0;
    out[static_cast<std::size_t>(q)] = {interp(s, cum, xs), interp(s, cum, ys)};
  }
  return out;
}

[[nodiscard]] Poly resamplePolyline(const Poly &pts, double step)
{
  const std::vector<double> cum = cumLen(pts);
  const double total = cum.back();
  if (!(total > 1e-9))
    return {};
  const int n = std::max(2, static_cast<int>(std::ceil(total / step)) + 1);
  return resampleN(pts, cum, n);
}

void estimateTangents(const Poly &pts, std::vector<double> &tx, std::vector<double> &ty)
{
  const std::size_t n = pts.size();
  tx.assign(n, 1.0);
  ty.assign(n, 0.0);
  if (n <= 1)
    return;
  std::vector<double> gx(n), gy(n), nr(n);
  for (std::size_t k = 0; k < n; ++k)
  {
    if (k == 0)
      gx[k] = pts[1][0] - pts[0][0], gy[k] = pts[1][1] - pts[0][1];
    else if (k == n - 1)
      gx[k] = pts[n - 1][0] - pts[n - 2][0], gy[k] = pts[n - 1][1] - pts[n - 2][1];
    else
      gx[k] = 0.5 * (pts[k + 1][0] - pts[k - 1][0]), gy[k] = 0.5 * (pts[k + 1][1] - pts[k - 1][1]);
    nr[k] = std::hypot(gx[k], gy[k]);
  }
  std::vector<std::size_t> good;
  for (std::size_t k = 0; k < n; ++k)
    if (nr[k] >= 1e-12)
      good.push_back(k);
  if (good.empty())
    return;
  for (std::size_t k = 0; k < n; ++k)
  {
    std::size_t s = k;
    if (nr[k] < 1e-12)
    {
      std::size_t best = good[0];
      for (std::size_t gk : good)
        if ((gk > k ? gk - k : k - gk) < (best > k ? best - k : k - best))
          best = gk;
      s = best;
    }
    tx[k] = gx[s] / nr[s];
    ty[k] = gy[s] / nr[s];
  }
}

// ---------------- width / evidence ----------------
struct Profile
{
  double margin = kNaN; // NaN = insufficient
  double cz = kNaN, lz = kNaN, rz = kNaN, relief = kNaN;
};

[[nodiscard]] Profile profileEvidence(const Field &z, const G &g, double x, double y, double tx, double ty, double w)
{
  const double nx_ = -ty, ny_ = tx;
  const double we = std::max(w, 2.0 * g.dx);
  const auto sample = [&](std::initializer_list<double> offs, double sgn)
  {
    std::vector<double> v;
    for (double o : offs)
    {
      const double s = sgn * we * o;
      const double val = bilinear(z, g, x + nx_ * s, y + ny_ * s);
      if (fin(val))
        v.push_back(val);
    }
    return medianOf(v);
  };
  Profile p;
  p.cz = sample({-0.25, -0.125, 0.0, 0.125, 0.25}, 1.0);
  p.lz = sample({0.75, 1.0, 1.25, 1.5}, -1.0);
  p.rz = sample({0.75, 1.0, 1.25, 1.5}, 1.0);
  if (fin(p.cz) && fin(p.lz) && fin(p.rz))
  {
    p.margin = p.cz - std::max(p.lz, p.rz);
    p.relief = p.cz - std::min(p.lz, p.rz);
  }
  return p;
}

[[nodiscard]] bool axisEndClosed(const Field &z, const G &g, P2 p, P2 q, double w, double tolZ)
{
  const double ex = p[0] - q[0], ey = p[1] - q[1];
  const double nt = std::hypot(ex, ey);
  if (nt <= 1e-9)
    return false;
  const double tx = ex / nt, ty = ey / nt;
  if (std::min({p[0] - g.x0, g.xmax() - p[0], p[1] - g.y0, g.ymax() - p[1]}) <= 1.5 * g.dx)
    return false;
  const double ww = std::max(w, 2.0 * g.dx);
  const Profile e0 = profileEvidence(z, g, p[0], p[1], tx, ty, ww);
  if (!fin(e0.margin))
    return false;
  const double bankRef = std::max(e0.lz, e0.rz);
  const int nStep = static_cast<int>(std::lround(CLOSED_END_REACH_W / CLOSED_END_STEP_W));
  for (int k = 1; k <= nStep; ++k)
  {
    const double m = k * CLOSED_END_STEP_W;
    const double xx = p[0] + tx * m * ww, yy = p[1] + ty * m * ww;
    if (!g.inside(xx, yy))
      return false;
    const Profile e = profileEvidence(z, g, xx, yy, tx, ty, ww);
    if (!fin(e.margin))
      return false;
    const double T = sig(tolZ, e.cz);
    if (e.margin <= T)
      return fin(e.cz) && e.cz <= bankRef + T;
  }
  return false;
}

// Half-depth crossing width along the normal; returns (width, centre offset).
[[nodiscard]] std::pair<double, double> estimateWidth(const Field &z, const G &g, double x, double y, double tx,
                                                      double ty, double w0, double wmax)
{
  const double nxp = -ty, nyp = tx;
  const double wcap = std::clamp(w0 * WIDTH_GROW, 2.0 * g.dx, std::max(wmax, 2.0 * g.dx));
  double w = std::clamp(w0, 2.0 * g.dx, std::max(wmax, 2.0 * g.dx));
  const double step = std::max(g.dx * WIDTH_STEP_FRAC, g.dx * 0.25);
  double off = 0.0;
  for (int it = 0; it < WIDTH_ITERS; ++it)
  {
    const double half = WIDTH_SEARCH * w;
    const int ns = static_cast<int>(std::ceil(half / step));
    const int n = 2 * ns + 1;
    std::vector<double> ss(static_cast<std::size_t>(n)), zs(static_cast<std::size_t>(n));
    bool any = false;
    for (int q = 0; q < n; ++q)
    {
      ss[static_cast<std::size_t>(q)] = (q - ns) * step;
      zs[static_cast<std::size_t>(q)] =
          bilinear(z, g, x + nxp * ss[static_cast<std::size_t>(q)], y + nyp * ss[static_cast<std::size_t>(q)]);
      any = any || fin(zs[static_cast<std::size_t>(q)]);
    }
    if (!any)
      break;
    if (n >= 5)
    {
      std::vector<double> zp = zs;
      for (int k = 1; k < n - 1; ++k)
        zp[static_cast<std::size_t>(k)] =
            medianOf({zs[static_cast<std::size_t>(k - 1)], zs[static_cast<std::size_t>(k)],
                      zs[static_cast<std::size_t>(k + 1)]});
      zs = zp;
    }
    std::vector<double> c, l, r;
    for (int q = 0; q < n; ++q)
    {
      const double s = ss[static_cast<std::size_t>(q)], v = zs[static_cast<std::size_t>(q)];
      if (std::abs(s) <= 0.25 * w)
        c.push_back(v);
      if (s <= -0.75 * w && s >= -1.5 * w)
        l.push_back(v);
      if (s >= 0.75 * w && s <= 1.5 * w)
        r.push_back(v);
    }
    const double zc = medianOf(c), zl = medianOf(l), zr = medianOf(r);
    if (!(fin(zc) && fin(zl) && fin(zr)))
      break;
    if (!(zl < zc && zr < zc))
      break;
    const double lvlL = 0.5 * (zc + zl), lvlR = 0.5 * (zc + zr);
    double rl = kNaN, rrr = kNaN;
    for (int k = n - 1; k >= 0; --k)
    {
      const std::size_t uk = static_cast<std::size_t>(k);
      if (!(ss[uk] < -0.25 * w) || !fin(zs[uk]))
        continue;
      if (zs[uk] <= lvlL)
      {
        const int k2 = k + 1;
        if (k2 < n && fin(zs[static_cast<std::size_t>(k2)]) && zs[static_cast<std::size_t>(k2)] != zs[uk])
        {
          const double t = (lvlL - zs[uk]) / (zs[static_cast<std::size_t>(k2)] - zs[uk]);
          rl = -(ss[uk] + t * (ss[static_cast<std::size_t>(k2)] - ss[uk]));
        }
        else
          rl = -ss[uk];
        break;
      }
    }
    for (int k = 0; k < n; ++k)
    {
      const std::size_t uk = static_cast<std::size_t>(k);
      if (!(ss[uk] > 0.25 * w) || !fin(zs[uk]))
        continue;
      if (zs[uk] <= lvlR)
      {
        const int k2 = k - 1;
        if (k2 >= 0 && fin(zs[static_cast<std::size_t>(k2)]) && zs[static_cast<std::size_t>(k2)] != zs[uk])
        {
          const double t = (lvlR - zs[uk]) / (zs[static_cast<std::size_t>(k2)] - zs[uk]);
          rrr = ss[uk] + t * (ss[static_cast<std::size_t>(k2)] - ss[uk]);
        }
        else
          rrr = ss[uk];
        break;
      }
    }
    if (fin(rl) && fin(rrr))
    {
      const double wn = rl + rrr;
      if (fin(wn) && wn > 0)
      {
        w = std::clamp(wn, 2.0 * g.dx, std::max(wcap, 2.0 * g.dx));
        off = std::clamp(0.5 * (rrr - rl), -RECENTER_MAX * wcap, RECENTER_MAX * wcap);
      }
    }
  }
  return {w, off};
}

[[nodiscard]] double medianNN(const std::vector<std::array<double, 3>> &snd)
{
  const std::size_t n = snd.size();
  if (n < 2)
    return kInf;
  // bucket grid for nearest neighbour
  double xmin = kInf, ymin = kInf, xmax = -kInf, ymax = -kInf;
  for (const auto &s : snd)
    xmin = std::min(xmin, s[0]), xmax = std::max(xmax, s[0]), ymin = std::min(ymin, s[1]), ymax = std::max(ymax, s[1]);
  const double area = std::max((xmax - xmin) * (ymax - ymin), 1.0);
  const double cell = std::max(std::sqrt(area / static_cast<double>(n)), 1e-6);
  std::unordered_map<std::int64_t, std::vector<std::size_t>> grid;
  const auto key = [&](long a, long b)
  { return (static_cast<std::int64_t>(a) << 32) ^ static_cast<std::int64_t>(b & 0xffffffff); };
  for (std::size_t k = 0; k < n; ++k)
    grid[key(static_cast<long>(std::floor((snd[k][0] - xmin) / cell)),
             static_cast<long>(std::floor((snd[k][1] - ymin) / cell)))]
        .push_back(k);
  std::vector<double> d(n);
  for (std::size_t k = 0; k < n; ++k)
  {
    const long ci = static_cast<long>(std::floor((snd[k][0] - xmin) / cell));
    const long cj = static_cast<long>(std::floor((snd[k][1] - ymin) / cell));
    double best = kInf;
    for (long r = 0;; ++r)
    {
      for (long a = ci - r; a <= ci + r; ++a)
        for (long b = cj - r; b <= cj + r; ++b)
        {
          if (std::max(std::labs(a - ci), std::labs(b - cj)) != r)
            continue;
          const auto it = grid.find(key(a, b));
          if (it == grid.end())
            continue;
          for (std::size_t m : it->second)
            if (m != k)
              best = std::min(best, std::hypot(snd[m][0] - snd[k][0], snd[m][1] - snd[k][1]));
        }
      if (best <= r * cell)
        break;
      if (r > 4096)
        break;
    }
    d[k] = best;
  }
  return medianOf(d);
}

struct Src
{
  const ChartSources *c = nullptr;
  std::vector<double> xmin, xmax, ymin, ymax;
  // contour segments bucketed for bracket queries
  double cell = 500.0;
  std::unordered_map<std::int64_t, std::vector<std::size_t>> segGrid;
  std::unordered_map<std::int64_t, std::vector<std::size_t>> sndGrid;
  double sndCell = 500.0;
  [[nodiscard]] static std::int64_t key(long a, long b)
  {
    return (static_cast<std::int64_t>(a) << 32) ^ static_cast<std::int64_t>(b & 0xffffffff);
  }
};

void buildSrc(Src &s, const ChartSources &c, double dx)
{
  s.c = &c;
  const std::size_t n = c.contourSegs.size();
  s.xmin.resize(n), s.xmax.resize(n), s.ymin.resize(n), s.ymax.resize(n);
  s.cell = std::max(50.0 * dx, 200.0);
  for (std::size_t e = 0; e < n; ++e)
  {
    const auto &sg = c.contourSegs[e];
    s.xmin[e] = std::min(sg[0], sg[2]), s.xmax[e] = std::max(sg[0], sg[2]);
    s.ymin[e] = std::min(sg[1], sg[3]), s.ymax[e] = std::max(sg[1], sg[3]);
    for (long a = static_cast<long>(std::floor(s.xmin[e] / s.cell));
         a <= static_cast<long>(std::floor(s.xmax[e] / s.cell)); ++a)
      for (long b = static_cast<long>(std::floor(s.ymin[e] / s.cell));
           b <= static_cast<long>(std::floor(s.ymax[e] / s.cell)); ++b)
        s.segGrid[Src::key(a, b)].push_back(e);
  }
  s.sndCell = std::max(20.0 * dx, 100.0);
  for (std::size_t k = 0; k < c.soundings.size(); ++k)
    s.sndGrid[Src::key(static_cast<long>(std::floor(c.soundings[k][0] / s.sndCell)),
                       static_cast<long>(std::floor(c.soundings[k][1] / s.sndCell)))]
        .push_back(k);
}

struct SrcHit
{
  bool constrained = false;
  int nCentre = 0;
  double level = kNaN;
  std::array<int, 2> brIds{-1, -1};
};

[[nodiscard]] SrcHit sectionSource(const Src &S, P2 p, P2 t, double w, double cz, double relief, double dx, double mSnd)
{
  SrcHit h;
  const P2 nv{-t[1], t[0]};
  const double hs = BRACKET_W * w;
  const auto &snd = S.c->soundings;
  if (!snd.empty() && fin(cz))
  {
    const double win = std::min(std::max(0.5 * w, SND_ALONG * mSnd), SND_WIN * w);
    const double tol =
        std::max(ZOC_A + ZOC_B * std::max(cz, 0.0), SND_CONSIST_RELIEF * std::max(fin(relief) ? relief : 0.0, 0.0));
    const double rad = win * 1.4143;
    for (long a = static_cast<long>(std::floor((p[0] - rad) / S.sndCell));
         a <= static_cast<long>(std::floor((p[0] + rad) / S.sndCell)); ++a)
      for (long b = static_cast<long>(std::floor((p[1] - rad) / S.sndCell));
           b <= static_cast<long>(std::floor((p[1] + rad) / S.sndCell)); ++b)
      {
        const auto it = S.sndGrid.find(Src::key(a, b));
        if (it == S.sndGrid.end())
          continue;
        for (std::size_t k : it->second)
        {
          const double qx = snd[k][0] - p[0], qy = snd[k][1] - p[1];
          const double ss = qx * nv[0] + qy * nv[1], uu = qx * t[0] + qy * t[1];
          if (std::abs(ss) <= win && std::abs(uu) <= win && snd[k][2] >= cz - tol)
            ++h.nCentre;
        }
      }
  }
  const auto &segs = S.c->contourSegs;
  if (!segs.empty() && fin(cz))
  {
    const P2 q0{p[0] - hs * nv[0], p[1] - hs * nv[1]}, q1{p[0] + hs * nv[0], p[1] + hs * nv[1]};
    const double lox = std::min(q0[0], q1[0]), hix = std::max(q0[0], q1[0]);
    const double loy = std::min(q0[1], q1[1]), hiy = std::max(q0[1], q1[1]);
    std::set<std::size_t> cand;
    for (long a = static_cast<long>(std::floor(lox / S.cell)); a <= static_cast<long>(std::floor(hix / S.cell)); ++a)
      for (long b = static_cast<long>(std::floor(loy / S.cell)); b <= static_cast<long>(std::floor(hiy / S.cell)); ++b)
      {
        const auto it = S.segGrid.find(Src::key(a, b));
        if (it != S.segGrid.end())
          cand.insert(it->second.begin(), it->second.end());
      }
    std::map<double, std::pair<int, int>> leftFirst, rightFirst; // level -> first segment id
    for (std::size_t e : cand)                                   // ascending index, as numpy nonzero
    {
      if (!(S.xmin[e] <= hix && S.xmax[e] >= lox && S.ymin[e] <= hiy && S.ymax[e] >= loy && S.c->contourLevel[e] < cz))
        continue;
      const auto &sg = segs[e];
      const double vx = sg[2] - sg[0], vy = sg[3] - sg[1];
      const double den = nv[0] * vy - nv[1] * vx;
      if (!(std::abs(den) > 1e-12))
        continue;
      const double wx = sg[0] - p[0], wy = sg[1] - p[1];
      const double s = (wx * vy - wy * vx) / den;
      const double u = (wx * nv[1] - wy * nv[0]) / den;
      if (!(u >= 0 && u <= 1 && std::abs(s) <= hs))
        continue;
      const double lv = S.c->contourLevel[e];
      if (s < 0)
        leftFirst.emplace(lv, std::make_pair(static_cast<int>(e), 0));
      else if (s > 0)
        rightFirst.emplace(lv, std::make_pair(static_cast<int>(e), 0));
    }
    for (auto it = leftFirst.rbegin(); it != leftFirst.rend(); ++it)
    {
      const auto jt = rightFirst.find(it->first);
      if (jt != rightFirst.end())
      {
        h.level = it->first;
        h.brIds = {it->second.first, jt->second.first};
        break;
      }
    }
  }
  h.constrained = h.nCentre > 0 || fin(h.level);
  return h;
}

// ---------------- contour components ----------------
struct CompInfo
{
  bool closed = false;
  double p2a = kInf;
  int n = 0;
  double lensRatio = kNaN;
};

[[nodiscard]] double width2At(const std::vector<P2> &X, const P2 &ax, const P2 &pe, double t)
{
  std::vector<double> vals;
  const std::size_t nv = X.size();
  for (std::size_t ii = 0; ii < nv; ++ii)
  {
    const P2 &p0 = X[ii], &p1 = X[(ii + 1) % nv];
    const double b0 = p0[0] * ax[0] + p0[1] * ax[1], b1 = p1[0] * ax[0] + p1[1] * ax[1];
    if (std::abs(b1 - b0) <= 1e-12)
      continue;
    if ((b0 - t) * (b1 - t) <= 0.0)
    {
      const double f = (t - b0) / (b1 - b0);
      if (f >= 0.0 && f <= 1.0)
      {
        const double qx = p0[0] + f * (p1[0] - p0[0]), qy = p0[1] + f * (p1[1] - p0[1]);
        vals.push_back(qx * pe[0] + qy * pe[1]);
      }
    }
  }
  if (vals.size() < 2)
    return kNaN;
  return *std::max_element(vals.begin(), vals.end()) - *std::min_element(vals.begin(), vals.end());
}

// Principal axes of a centred 2-D point set (major first).
void principalAxes(const std::vector<P2> &X, P2 &major, P2 &minor)
{
  double sxx = 0, syy = 0, sxy = 0;
  for (const P2 &p : X)
    sxx += p[0] * p[0], syy += p[1] * p[1], sxy += p[0] * p[1];
  const double th = 0.5 * std::atan2(2.0 * sxy, sxx - syy);
  major = {std::cos(th), std::sin(th)};
  minor = {-std::sin(th), std::cos(th)};
}

void contourComponents(const ChartSources &c, std::vector<int> &compOf, std::vector<CompInfo> &infos)
{
  const std::size_t n = c.contourSegs.size();
  compOf.assign(n, -1);
  infos.clear();
  using Key = std::tuple<std::int64_t, std::int64_t, std::int64_t>;
  const auto mk = [](double lev, double x, double y)
  { return Key{std::llround(lev * 1e6), std::llround(x * 100.0), std::llround(y * 100.0)}; };
  std::vector<std::pair<Key, Key>> keys(n);
  std::map<Key, std::vector<std::size_t>> adj;
  std::vector<std::size_t> valid;
  for (std::size_t e = 0; e < n; ++e)
  {
    const auto &s = c.contourSegs[e];
    const Key ka = mk(c.contourLevel[e], s[0], s[1]), kb = mk(c.contourLevel[e], s[2], s[3]);
    keys[e] = {ka, kb};
    if (ka == kb || std::hypot(s[2] - s[0], s[3] - s[1]) <= 1e-9)
      continue;
    valid.push_back(e);
    adj[ka].push_back(e);
    adj[kb].push_back(e);
  }
  std::vector<char> seen(n, 0);
  int cid = 0;
  for (std::size_t e0 : valid)
  {
    if (seen[e0])
      continue;
    std::vector<std::size_t> eset;
    std::vector<std::size_t> stack{e0};
    seen[e0] = 1;
    while (!stack.empty())
    {
      const std::size_t e = stack.back();
      stack.pop_back();
      eset.push_back(e);
      for (const Key &k : {keys[e].first, keys[e].second})
        for (std::size_t e2 : adj[k])
          if (!seen[e2])
          {
            seen[e2] = 1;
            stack.push_back(e2);
          }
    }
    std::map<Key, int> vdeg;
    for (std::size_t e : eset)
      ++vdeg[keys[e].first], ++vdeg[keys[e].second];
    bool closed = eset.size() >= 3;
    for (const auto &kv : vdeg)
      closed = closed && kv.second == 2;
    CompInfo info;
    info.closed = closed;
    info.n = static_cast<int>(eset.size());
    if (closed)
    {
      std::map<Key, std::vector<std::pair<Key, std::size_t>>> eadj;
      for (std::size_t e : eset)
      {
        eadj[keys[e].first].push_back({keys[e].second, e});
        eadj[keys[e].second].push_back({keys[e].first, e});
      }
      const Key start = vdeg.begin()->first;
      Key cur = start;
      std::set<std::size_t> un(eset.begin(), eset.end());
      std::vector<Key> poly{start};
      bool ok = true;
      while (!un.empty())
      {
        bool found = false;
        for (const auto &[v, e] : eadj[cur])
          if (un.count(e))
          {
            un.erase(e);
            poly.push_back(v);
            cur = v;
            found = true;
            break;
          }
        if (!found)
        {
          ok = false;
          break;
        }
      }
      if (ok && cur == start && poly.size() >= 4)
      {
        std::vector<P2> arr;
        for (const Key &k : poly)
          arr.push_back({static_cast<double>(std::get<1>(k)) / 100.0, static_cast<double>(std::get<2>(k)) / 100.0});
        if (arr.size() > 1 && std::hypot(arr.back()[0] - arr.front()[0], arr.back()[1] - arr.front()[1]) < 1e-6)
          arr.pop_back();
        double per = 0.0;
        for (std::size_t e : eset)
        {
          const auto &s = c.contourSegs[e];
          per += std::hypot(s[2] - s[0], s[3] - s[1]);
        }
        double a2 = 0.0;
        for (std::size_t k = 0; k < arr.size(); ++k)
        {
          const P2 &p = arr[k], &q = arr[(k + 1) % arr.size()];
          a2 += p[0] * q[1] - p[1] * q[0];
        }
        const double area = 0.5 * std::abs(a2);
        if (area > 1e-9)
          info.p2a = per * per / area;
        if (arr.size() >= 4)
        {
          P2 cpt{0, 0};
          for (const P2 &p : arr)
            cpt[0] += p[0], cpt[1] += p[1];
          cpt[0] /= static_cast<double>(arr.size()), cpt[1] /= static_cast<double>(arr.size());
          std::vector<P2> X;
          for (const P2 &p : arr)
            X.push_back({p[0] - cpt[0], p[1] - cpt[1]});
          P2 ax, pe;
          principalAxes(X, ax, pe);
          double a0 = kInf, a1 = -kInf, p0 = kInf, p1 = -kInf;
          for (const P2 &p : X)
          {
            const double al = p[0] * ax[0] + p[1] * ax[1], ap = p[0] * pe[0] + p[1] * pe[1];
            a0 = std::min(a0, al), a1 = std::max(a1, al), p0 = std::min(p0, ap), p1 = std::max(p1, ap);
          }
          const double L = a1 - a0, W = p1 - p0;
          if (L > 1e-6 && W > 1e-6)
          {
            const double wc = width2At(X, ax, pe, a0 + 0.5 * L);
            const double wl = width2At(X, ax, pe, a0 + LENS_END_FRAC * L);
            const double wr = width2At(X, ax, pe, a1 - LENS_END_FRAC * L);
            if (fin(wc) && fin(wl) && fin(wr) && wc > 1e-9)
              info.lensRatio = std::min(wl, wr) / wc;
          }
        }
      }
    }
    for (std::size_t e : eset)
      compOf[e] = cid;
    infos.push_back(info);
    ++cid;
  }
}

// ---------------- open-end extension ----------------
struct Section
{
  P2 p;
  double w;
  SectionEvidence ev;
  Profile pr;
};

[[nodiscard]] std::vector<Section> extendOpenEnd(const Field &z, const G &g, const Poly &pts,
                                                 const std::vector<double> &widths, int side, double tolZ)
{
  std::vector<Section> out;
  if (pts.size() < 2)
    return out;
  const P2 p = side == 0 ? pts[0] : pts.back();
  const P2 q = side == 0 ? pts[1] : pts[pts.size() - 2];
  double w = std::max(side == 0 ? widths.front() : widths.back(), 2.0 * g.dx);
  const double n0 = std::hypot(p[0] - q[0], p[1] - q[1]);
  if (n0 <= 1e-9)
    return out;
  P2 t{(p[0] - q[0]) / n0, (p[1] - q[1]) / n0};
  const int maxSteps = static_cast<int>(std::lround(OPEN_EXT_REACH_W * w / g.dx));
  if (axisEndClosed(z, g, p, q, w, tolZ))
    return out;
  P2 cur = p;
  for (int step = 0; step < maxSteps; ++step)
  {
    P2 nxt{cur[0] + t[0] * g.dx, cur[1] + t[1] * g.dx};
    if (!g.inside(nxt[0], nxt[1]))
      break;
    Profile e = profileEvidence(z, g, nxt[0], nxt[1], t[0], t[1], w);
    if (!fin(e.margin) || !fin(e.cz))
      break;
    if (e.margin <= 0.0)
      break;
    const auto [wn, off] = estimateWidth(z, g, nxt[0], nxt[1], t[0], t[1], w, 1e9);
    if (fin(wn) && wn > 0 && std::abs(off) <= 0.75 * w)
    {
      nxt = {nxt[0] - t[1] * off, nxt[1] + t[0] * off};
      w = std::clamp(wn, 2.0 * g.dx, 4.0 * w);
      e = profileEvidence(z, g, nxt[0], nxt[1], t[0], t[1], w);
      if (!fin(e.margin))
        break;
    }
    const double dvx = nxt[0] - cur[0], dvy = nxt[1] - cur[1];
    const double dn = std::hypot(dvx, dvy);
    if (dn < 1e-9)
      break;
    t = {(1.0 - OPEN_EXT_TURN) * t[0] + OPEN_EXT_TURN * dvx / dn,
         (1.0 - OPEN_EXT_TURN) * t[1] + OPEN_EXT_TURN * dvy / dn};
    const double tn = std::hypot(t[0], t[1]);
    if (tn <= 1e-9)
      break;
    t = {t[0] / tn, t[1] / tn};
    cur = nxt;
    Section s{cur, w, {}, e};
    s.ev.status = SectionStatus::Insufficient;
    s.ev.marginM = e.margin;
    s.ev.thresholdM = sig(tolZ, e.cz);
    s.ev.extended = true;
    s.ev.bracketLevel = kNaN;
    out.push_back(s);
  }
  return out;
}

// ---------------- sounding-only (P5) ----------------
[[nodiscard]] bool fitBackgroundPlane(const Field &z, const G &g, std::array<double, 3> &coef)
{
  std::size_t nf = 0;
  for (double v : z)
    nf += fin(v) ? 1 : 0;
  if (nf < 16)
    return false;
  std::vector<double> wgt(z.size(), 0.0);
  for (std::size_t q = 0; q < z.size(); ++q)
    wgt[q] = fin(z[q]) ? 1.0 : 0.0;
  bool have = false;
  for (int it = 0; it < 6; ++it)
  {
    // weighted least squares with weights w^2 (lstsq on A*w, z*w)
    double M[3][3] = {{0}}, b[3] = {0};
    for (int j = 0; j < g.ny; ++j)
      for (int i = 0; i < g.nx; ++i)
      {
        const std::size_t q = static_cast<std::size_t>(j) * g.nx + i;
        if (!fin(z[q]))
          continue;
        const double w2 = wgt[q] * wgt[q];
        const double r[3] = {1.0, g.x0 + i * g.dx, g.y0 + j * g.dx};
        for (int a = 0; a < 3; ++a)
        {
          b[a] += w2 * r[a] * z[q];
          for (int c2 = 0; c2 < 3; ++c2)
            M[a][c2] += w2 * r[a] * r[c2];
        }
      }
    // solve 3x3 (Gaussian elimination with partial pivoting)
    double A[3][4];
    for (int a = 0; a < 3; ++a)
    {
      for (int c2 = 0; c2 < 3; ++c2)
        A[a][c2] = M[a][c2];
      A[a][3] = b[a];
    }
    for (int col = 0; col < 3; ++col)
    {
      int piv = col;
      for (int r = col + 1; r < 3; ++r)
        if (std::abs(A[r][col]) > std::abs(A[piv][col]))
          piv = r;
      if (std::abs(A[piv][col]) < 1e-300)
        return have;
      for (int c2 = 0; c2 < 4; ++c2)
        std::swap(A[col][c2], A[piv][c2]);
      for (int r = 0; r < 3; ++r)
        if (r != col)
        {
          const double f = A[r][col] / A[col][col];
          for (int c2 = col; c2 < 4; ++c2)
            A[r][c2] -= f * A[col][c2];
        }
    }
    for (int a = 0; a < 3; ++a)
      coef[static_cast<std::size_t>(a)] = A[a][3] / A[a][a];
    have = true;
    std::vector<double> res;
    res.reserve(nf);
    Field resAll(z.size(), kNaN);
    for (int j = 0; j < g.ny; ++j)
      for (int i = 0; i < g.nx; ++i)
      {
        const std::size_t q = static_cast<std::size_t>(j) * g.nx + i;
        if (!fin(z[q]))
          continue;
        resAll[q] = z[q] - (coef[0] + coef[1] * (g.x0 + i * g.dx) + coef[2] * (g.y0 + j * g.dx));
        res.push_back(resAll[q]);
      }
    const double med = medianOf(res);
    std::vector<double> ad;
    ad.reserve(res.size());
    for (double r : res)
      ad.push_back(std::abs(r - med));
    const double mad = medianOf(ad) + 1e-9;
    for (std::size_t q = 0; q < z.size(); ++q)
      wgt[q] = fin(z[q]) ? 1.0 / (1.0 + std::max(resAll[q] - med, 0.0) / (2.0 * mad)) : 0.0;
  }
  return have && fin(coef[0]) && fin(coef[1]) && fin(coef[2]);
}

[[nodiscard]] double axisMinContourDist(const ChartSources &c, const Poly &pts, double dx)
{
  if (c.contourSegs.empty() || pts.size() < 2)
    return kInf;
  const std::vector<double> cum = cumLen(pts);
  if (cum.back() <= 0)
    return kInf;
  const int ns = std::max(2, static_cast<int>(std::ceil(cum.back() / std::max(dx, 1e-6))) + 1);
  const Poly s = resampleN(pts, cum, ns);
  double dmin = kInf;
  for (const auto &sg : c.contourSegs)
    for (const P2 &q : {P2{sg[0], sg[1]}, P2{sg[2], sg[3]}, P2{0.5 * (sg[0] + sg[2]), 0.5 * (sg[1] + sg[3])}})
      for (const P2 &a : s)
        dmin = std::min(dmin, std::hypot(q[0] - a[0], q[1] - a[1]));
  return dmin;
}

[[nodiscard]] bool sndEndClosed(const Field &resS, const Field &z, const G &g, P2 p, P2 q, double w, double tolZ,
                                double sSnd)
{
  const double ex = p[0] - q[0], ey = p[1] - q[1];
  const double nt = std::hypot(ex, ey);
  if (nt <= 1e-9)
    return false;
  const double tx = ex / nt, ty = ey / nt;
  if (std::min({p[0] - g.x0, g.xmax() - p[0], p[1] - g.y0, g.ymax() - p[1]}) <= 1.5 * g.dx)
    return false;
  const double ww = std::max(w, 2.0 * g.dx);
  const double wsnd = (fin(sSnd) && sSnd > 0) ? sSnd : 0.0;
  const double wscale = std::max(ww, wsnd);
  const int nStep = static_cast<int>(std::lround(CLOSED_END_REACH_W / CLOSED_END_STEP_W));
  for (int k = 1; k <= nStep; ++k)
  {
    const double m = k * CLOSED_END_STEP_W * wscale;
    const double xx = p[0] + tx * m, yy = p[1] + ty * m;
    if (!g.inside(xx, yy))
      return false;
    const double an = bilinear(resS, g, xx, yy);
    if (!fin(an))
      return false;
    const double cz = bilinear(z, g, xx, yy);
    if (an <= sig(tolZ, cz))
      return true;
  }
  return false;
}

struct Candidate
{
  Poly rs;
  std::vector<double> w;
  std::vector<SectionEvidence> ev;
};

void planeResidual(const Field &z, const G &g, const std::array<double, 3> &coef, Field &res)
{
  res.assign(z.size(), kNaN);
  for (int j = 0; j < g.ny; ++j)
    for (int i = 0; i < g.nx; ++i)
    {
      const std::size_t q = static_cast<std::size_t>(j) * g.nx + i;
      res[q] = z[q] - (coef[0] + coef[1] * (g.x0 + i * g.dx) + coef[2] * (g.y0 + j * g.dx));
    }
}

[[nodiscard]] bool soundingOnlyAxis(const Field &z, const G &g, const Src &S, double tolZ, Candidate &out)
{
  const auto &snd = S.c->soundings;
  std::size_t nf = 0;
  for (double v : z)
    nf += fin(v) ? 1 : 0;
  if (nf < 16 || snd.size() < 2)
    return false;
  std::array<double, 3> coef{};
  if (!fitBackgroundPlane(z, g, coef))
    return false;
  Field resGrid, resS, den;
  planeResidual(z, g, coef, resGrid);
  blurFinite(resGrid, g.nx, g.ny, SND_RIDGE_SIGMA, resS, den);
  std::vector<P2> pts;
  for (const auto &s : snd)
  {
    const double r = s[2] - (coef[0] + coef[1] * s[0] + coef[2] * s[1]);
    if (r > ZOC_A + ZOC_B * std::max(s[2], 0.0))
      pts.push_back({s[0], s[1]});
  }
  if (pts.size() < 2 || static_cast<double>(pts.size()) > SND_ANOM_FRAC * static_cast<double>(snd.size()))
    return false;
  double mSnd = medianNN(snd);
  if (!fin(mSnd) || mSnd <= 0)
    mSnd = 2.0 * g.dx;
  P2 c{0, 0};
  for (const P2 &p : pts)
    c[0] += p[0], c[1] += p[1];
  c[0] /= static_cast<double>(pts.size()), c[1] /= static_cast<double>(pts.size());
  std::vector<P2> X;
  for (const P2 &p : pts)
    X.push_back({p[0] - c[0], p[1] - c[1]});
  P2 ax, pe;
  principalAxes(X, ax, pe);
  std::vector<double> proj(pts.size());
  for (std::size_t k = 0; k < pts.size(); ++k)
    proj[k] = X[k][0] * ax[0] + X[k][1] * ax[1];
  std::vector<std::size_t> order(pts.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return proj[a] < proj[b]; });
  Poly nodes;
  std::vector<std::size_t> cur{order[0]};
  const auto flush = [&]()
  {
    P2 m{0, 0};
    for (std::size_t k : cur)
      m[0] += pts[k][0], m[1] += pts[k][1];
    nodes.push_back({m[0] / static_cast<double>(cur.size()), m[1] / static_cast<double>(cur.size())});
  };
  for (std::size_t q = 1; q < order.size(); ++q)
  {
    const std::size_t k = order[q];
    if (proj[k] - proj[cur.back()] <= CLUSTER_SND_FRAC * mSnd)
      cur.push_back(k);
    else
    {
      flush();
      cur = {k};
    }
  }
  flush();
  if (nodes.size() < 2)
    return false;
  const std::vector<double> cum = cumLen(nodes);
  const double total = cum.back();
  if (total < MIN_AXIS_LEN_DX * g.dx)
    return false;
  const int nseg = std::max(2, static_cast<int>(std::ceil(total / (DX_FRAC * g.dx))) + 1);
  Poly rs = smoothPolyline(resampleN(nodes, cum, nseg), PATH_SMOOTH);
  const double searchM = std::max(1.5 * mSnd, 3.0 * g.dx);
  const double stepO = std::max(0.5 * g.dx, 1.0);
  std::vector<double> tx, ty;
  for (int it = 0; it < SND_RECENTER_ITERS; ++it)
  {
    estimateTangents(rs, tx, ty);
    Poly nrs = rs;
    const int no = static_cast<int>(std::ceil(searchM / stepO));
    for (std::size_t k = 0; k < rs.size(); ++k)
    {
      const double nvx = -ty[k], nvy = tx[k];
      const double Th = sig(tolZ, bilinear(z, g, rs[k][0], rs[k][1]));
      std::vector<double> vals(static_cast<std::size_t>(2 * no + 1));
      for (int o = -no; o <= no; ++o)
        vals[static_cast<std::size_t>(o + no)] =
            bilinear(resS, g, rs[k][0] + nvx * o * stepO, rs[k][1] + nvy * o * stepO, -1e9);
      // argmax with NaN treated as numpy does (NaN wins argmax); NaN can appear inside the grid
      std::size_t imax = 0;
      bool nanHit = false;
      for (std::size_t q = 0; q < vals.size(); ++q)
      {
        if (!fin(vals[q]))
        {
          imax = q;
          nanHit = true;
          break;
        }
        if (vals[q] > vals[imax])
          imax = q;
      }
      if (nanHit || vals[imax] <= Th)
        continue;
      if (imax == 0 || imax >= vals.size() - 1)
        continue;
      if (!(fin(vals[imax - 1]) && fin(vals[imax + 1])))
        continue;
      if (vals[imax] < vals[imax - 1] || vals[imax] < vals[imax + 1])
        continue;
      double lmin = kInf, rmin = kInf;
      for (std::size_t q = 0; q < imax; ++q)
        lmin = std::min(lmin, vals[q]);
      for (std::size_t q = imax + 1; q < vals.size(); ++q)
        rmin = std::min(rmin, vals[q]);
      const double ldrop = vals[imax] - lmin, rdrop = vals[imax] - rmin;
      if (std::max(ldrop, rdrop) <= 2.0 * Th)
        continue;
      double off = (static_cast<double>(imax) - no) * stepO;
      const double y0v = vals[imax - 1], y1v = vals[imax], y2v = vals[imax + 1];
      const double dd = y0v - 2.0 * y1v + y2v;
      if (std::abs(dd) > 1e-12)
        off += 0.5 * (y0v - y2v) / dd * stepO;
      nrs[k] = {rs[k][0] + nvx * off, rs[k][1] + nvy * off};
    }
    rs = smoothPolyline(nrs, PATH_SMOOTH);
  }
  estimateTangents(rs, tx, ty);
  const double wSpan = std::max(2.0 * mSnd, 6.0 * g.dx);
  const double wSnd0 = std::clamp(2.0 * mSnd, 2.0 * g.dx, 1e9);
  std::vector<double> widths(rs.size());
  for (std::size_t k = 0; k < rs.size(); ++k)
  {
    const double nvx = -ty[k], nvy = tx[k];
    const double span = std::max(wSpan, 4.0 * g.dx);
    const int no = static_cast<int>(std::ceil(span / stepO));
    std::vector<double> offs, vals;
    bool any = false;
    for (int o = -no; o <= no; ++o)
    {
      offs.push_back(o * stepO);
      vals.push_back(bilinear(resGrid, g, rs[k][0] + nvx * o * stepO, rs[k][1] + nvy * o * stepO));
      any = any || fin(vals.back());
    }
    const double Th = sig(tolZ, bilinear(z, g, rs[k][0], rs[k][1]));
    if (!any)
    {
      widths[k] = 2.0 * g.dx;
      continue;
    }
    double peak = -kInf;
    bool cAny = false;
    for (std::size_t q = 0; q < vals.size(); ++q)
      if (std::abs(offs[q]) <= std::max(g.dx, 1.0) && fin(vals[q]))
        peak = std::max(peak, vals[q]), cAny = true;
    if (!cAny)
      for (double v : vals)
        if (fin(v))
          peak = std::max(peak, v);
    std::size_t i0 = 0;
    for (std::size_t q = 1; q < offs.size(); ++q)
      if (std::abs(offs[q]) < std::abs(offs[i0]))
        i0 = q;
    std::size_t vmax = 0;
    {
      double best = -kInf;
      for (std::size_t q = 0; q < vals.size(); ++q)
        if (fin(vals[q]) && vals[q] > best)
          best = vals[q], vmax = q;
    }
    double ldrop = 0.0, rdrop = 0.0;
    {
      double mn = kInf;
      for (std::size_t q = 0; q < vmax; ++q)
        if (fin(vals[q]))
          mn = std::min(mn, vals[q]);
      if (vmax > 0 && fin(mn))
        ldrop = peak - mn;
      mn = kInf;
      for (std::size_t q = vmax + 1; q < vals.size(); ++q)
        if (fin(vals[q]))
          mn = std::min(mn, vals[q]);
      if (vmax < vals.size() - 1 && fin(mn))
        rdrop = peak - mn;
    }
    const double contrast = std::max(ldrop, rdrop);
    if (!fin(peak) || peak <= Th || contrast <= 2.0 * Th)
    {
      double w = wSnd0;
      for (int r = 0; r < 2; ++r)
      {
        const auto [wn, o] = estimateWidth(z, g, rs[k][0], rs[k][1], tx[k], ty[k], w, 1e9);
        (void)o;
        if (fin(wn) && wn > 0)
          w = std::clamp(wn, 2.0 * g.dx, 1.5 * w);
      }
      widths[k] = w;
      continue;
    }
    if (!fin(peak) || peak <= 0.0)
    {
      widths[k] = 2.0 * g.dx;
      continue;
    }
    const double thr = W_BED_WIDTH_FRAC * peak;
    if (!fin(vals[i0]) || vals[i0] < thr)
    {
      bool found = false;
      std::size_t bi = 0;
      for (std::size_t q = 0; q < vals.size(); ++q)
        if (fin(vals[q]) && vals[q] >= thr && (!found || std::abs(offs[q]) < std::abs(offs[bi])))
          bi = q, found = true;
      if (!found)
      {
        widths[k] = 2.0 * g.dx;
        continue;
      }
      i0 = bi;
    }
    std::size_t l = i0, r = i0;
    while (l > 0 && fin(vals[l - 1]) && vals[l - 1] >= thr)
      --l;
    while (r < vals.size() - 1 && fin(vals[r + 1]) && vals[r + 1] >= thr)
      ++r;
    double we = offs[r] - offs[l];
    if (!fin(we) || we <= 0)
      we = 2.0 * g.dx;
    widths[k] = std::clamp(we, 2.0 * g.dx, std::max(4.0 * wSpan, 4.0 * g.dx));
  }
  if (widths.size() >= 3)
  {
    std::vector<double> ws = widths;
    for (std::size_t k = 1; k + 1 < widths.size(); ++k)
      ws[k] = medianOf({widths[k - 1], widths[k], widths[k + 1]});
    widths = ws;
  }
  out.rs = rs;
  out.w = widths;
  out.ev.clear();
  for (std::size_t k = 0; k < rs.size(); ++k)
  {
    const Profile pr = profileEvidence(z, g, rs[k][0], rs[k][1], tx[k], ty[k], widths[k]);
    double cz = pr.cz;
    if (!fin(cz))
      cz = bilinear(z, g, rs[k][0], rs[k][1]);
    const double anom = bilinear(resS, g, rs[k][0], rs[k][1]);
    const double T = sig(tolZ, cz);
    SectionEvidence ev;
    ev.centerZ = cz, ev.leftZ = pr.lz, ev.rightZ = pr.rz, ev.reliefM = pr.relief, ev.thresholdM = T;
    ev.bracketLevel = kNaN;
    if (fin(pr.margin) && fin(cz))
    {
      const SrcHit h = sectionSource(S, rs[k], {tx[k], ty[k]}, widths[k], cz, pr.relief, g.dx, mSnd);
      ev.nCentreSoundings = h.nCentre;
      ev.bracketLevel = h.level;
    }
    ev.marginM = anom;
    if (!fin(anom) || !fin(cz))
      ev.status = SectionStatus::Insufficient;
    else if (anom <= 0.0)
      ev.status = SectionStatus::Absent;
    else if (anom > T)
      ev.status = SectionStatus::Supported;
    else
      ev.status = SectionStatus::Weak;
    out.ev.push_back(ev);
  }
  return true;
}

// ---------------- section classification ----------------
void classify(SectionEvidence &ev, const Profile &pr, const SrcHit &h, double T)
{
  ev.marginM = pr.margin, ev.centerZ = pr.cz, ev.leftZ = pr.lz, ev.rightZ = pr.rz, ev.reliefM = pr.relief;
  ev.thresholdM = T;
  ev.nCentreSoundings = h.nCentre;
  ev.bracketLevel = h.level;
  if (!fin(pr.margin))
    ev.status = SectionStatus::Insufficient;
  else if (pr.margin <= 0.0)
    ev.status = SectionStatus::Absent;
  else if (!h.constrained)
  {
    ev.status = SectionStatus::Insufficient;
    ev.unconstrained = pr.margin > T;
  }
  else if (pr.margin > T)
    ev.status = SectionStatus::Supported;
  else
    ev.status = SectionStatus::Weak;
}

[[nodiscard]] std::vector<std::pair<int, int>> supportedRuns(const std::vector<char> &sup)
{
  std::vector<std::pair<int, int>> runs;
  const int n = static_cast<int>(sup.size());
  for (int k = 0; k < n; ++k)
  {
    if (!sup[static_cast<std::size_t>(k)])
      continue;
    const int r0 = k;
    while (k + 1 < n && sup[static_cast<std::size_t>(k + 1)])
      ++k;
    runs.push_back({r0, k});
  }
  return runs;
}

[[nodiscard]] double supLen(const Poly &rs, const std::vector<char> &sup)
{
  double s = 0.0;
  for (std::size_t k = 0; k + 1 < rs.size(); ++k)
    if (sup[k] && sup[k + 1])
      s += std::hypot(rs[k + 1][0] - rs[k][0], rs[k + 1][1] - rs[k][1]);
  return s;
}

[[nodiscard]] double medianSup(const std::vector<double> &w, const std::vector<char> &sup)
{
  std::vector<double> v;
  for (std::size_t k = 0; k < w.size(); ++k)
    if (sup[k])
      v.push_back(w[k]);
  return medianOf(v);
}

} // namespace

std::vector<ChannelAxis> detectChannelAxes(const AnalysisGrid &grid, const ChartSources &csrc)
{
  std::vector<ChannelAxis> axesOut;
  const G g{grid.nx, grid.ny, grid.dx, grid.x0, grid.y0};
  const Field &z = grid.z;
  if (g.nx < 3 || g.ny < 3 || z.size() != static_cast<std::size_t>(g.nx) * g.ny)
    return axesOut;
  const double wmax = WIDTH_MAX_GRID * std::min(g.nx, g.ny) * g.dx;
  const Ridge rr = ridgeResponse(z, g);
  if (!fin(rr.zRng) || rr.zRng <= 0 || *std::max_element(rr.R.begin(), rr.R.end()) <= R_MIN)
    return axesOut;
  const std::vector<char> ridge = nmsRidge(rr, g);
  const int minLenPx = std::max(4, static_cast<int>(std::lround(MIN_AXIS_LEN_DX * 0.5)));
  const std::vector<std::vector<Pix>> paths = extractPaths(ridge, g, minLenPx);
  if (paths.empty())
    return axesOut;
  const double tolZ = Z_MARGIN_FRAC * rr.zRng;
  Src S;
  buildSrc(S, csrc, g.dx);
  std::vector<int> compOf;
  std::vector<CompInfo> comps;
  contourComponents(csrc, compOf, comps);
  double sSnd = csrc.soundings.empty() ? kInf : medianNN(csrc.soundings);
  if (!fin(sSnd))
    sSnd = 0.0;
  const double bridgeLen = sSnd > 0 ? BRIDGE_SND * sSnd : 0.0;
  bool anyClosedComp = false;
  for (const CompInfo &ci : comps)
    anyClosedComp = anyClosedComp || ci.closed;

  for (const std::vector<Pix> &path : paths)
  {
    Poly arr;
    for (const Pix &p : path)
      arr.push_back({g.x0 + p.second * g.dx, g.y0 + p.first * g.dx});
    if (arr.size() < 2)
      continue;
    if (cumLen(arr).back() < MIN_AXIS_LEN_DX * g.dx)
      continue;
    Poly rs = resamplePolyline(arr, DX_FRAC * g.dx);
    if (rs.size() < 2)
      continue;
    {
      Poly kept{rs[0]};
      for (std::size_t k = 1; k < rs.size(); ++k)
        if (std::hypot(rs[k][0] - rs[k - 1][0], rs[k][1] - rs[k - 1][1]) > 1e-6)
          kept.push_back(rs[k]);
      rs = kept;
    }
    if (rs.size() < 2)
      continue;
    rs = smoothPolyline(rs, PATH_SMOOTH);
    std::vector<double> tx, ty;
    estimateTangents(rs, tx, ty);
    const std::size_t n = rs.size();
    std::vector<double> widths(n);
    Poly shifted = rs;
    for (std::size_t k = 0; k < n; ++k)
    {
      const int ii = static_cast<int>(std::lround((rs[k][0] - g.x0) / g.dx));
      const int jj = static_cast<int>(std::lround((rs[k][1] - g.y0) / g.dx));
      const bool ok = ii >= 0 && ii < g.nx && jj >= 0 && jj < g.ny;
      const double sig0 = ok ? rr.smap[static_cast<std::size_t>(jj) * g.nx + ii] : 2.0 * g.dx;
      const auto [w, off] = estimateWidth(z, g, rs[k][0], rs[k][1], tx[k], ty[k], 2.0 * sig0, wmax);
      widths[k] = w;
      shifted[k] = {rs[k][0] - ty[k] * off, rs[k][1] + tx[k] * off};
    }
    rs = smoothPolyline(shifted, PATH_SMOOTH);
    estimateTangents(rs, tx, ty);
    std::vector<SectionEvidence> evid(n);
    for (std::size_t k = 0; k < n; ++k)
    {
      const Profile pr = profileEvidence(z, g, rs[k][0], rs[k][1], tx[k], ty[k], widths[k]);
      const double T = sig(tolZ, pr.cz);
      SrcHit h;
      if (fin(pr.margin))
        h = sectionSource(S, rs[k], {tx[k], ty[k]}, widths[k], pr.cz, pr.relief, g.dx, sSnd);
      classify(evid[k], pr, h, T);
      if (h.brIds[0] >= 0 && !compOf.empty())
        evid[k].bracketComp = {compOf[static_cast<std::size_t>(h.brIds[0])],
                               compOf[static_cast<std::size_t>(h.brIds[1])]};
    }
    // bridging: short unconstrained runs with significant margin between supported sections
    {
      const int nn = static_cast<int>(n);
      int kq = 0;
      while (kq < nn)
      {
        if (!evid[static_cast<std::size_t>(kq)].unconstrained)
        {
          ++kq;
          continue;
        }
        const int q0 = kq;
        while (kq + 1 < nn && evid[static_cast<std::size_t>(kq + 1)].unconstrained)
          ++kq;
        const int q1 = kq;
        ++kq;
        if (q0 == 0 || q1 == nn - 1)
          continue;
        if (evid[static_cast<std::size_t>(q0 - 1)].status != SectionStatus::Supported ||
            evid[static_cast<std::size_t>(q1 + 1)].status != SectionStatus::Supported)
          continue;
        double glen = 0.0;
        for (int q = q0 - 1; q <= q1; ++q)
          glen += std::hypot(rs[static_cast<std::size_t>(q + 1)][0] - rs[static_cast<std::size_t>(q)][0],
                             rs[static_cast<std::size_t>(q + 1)][1] - rs[static_cast<std::size_t>(q)][1]);
        if (glen <= bridgeLen)
          for (int q = q0; q <= q1; ++q)
          {
            evid[static_cast<std::size_t>(q)].status = SectionStatus::Supported;
            evid[static_cast<std::size_t>(q)].bridged = true;
          }
      }
    }
    std::vector<char> sup(n);
    bool anySup = false;
    for (std::size_t k = 0; k < n; ++k)
    {
      sup[k] = evid[k].status == SectionStatus::Supported ? 1 : 0;
      anySup = anySup || sup[k];
    }
    if (!anySup)
      continue;
    std::vector<double> seglen(n - 1);
    for (std::size_t k = 0; k + 1 < n; ++k)
      seglen[k] = std::hypot(rs[k + 1][0] - rs[k][0], rs[k + 1][1] - rs[k][1]);
    const auto bothSupportedEndsClosed = [&]()
    {
      std::size_t s0 = 0, s1 = n - 1;
      while (!sup[s0])
        ++s0;
      while (!sup[s1])
        --s1;
      const std::size_t q0 = s0 + 1 < n ? s0 + 1 : (s0 > 0 ? s0 - 1 : 0);
      const std::size_t q1 = s1 >= 1 ? s1 - 1 : std::min(n - 1, s1 + 1);
      return axisEndClosed(z, g, rs[s0], rs[q0], widths[s0], tolZ) &&
             axisEndClosed(z, g, rs[s1], rs[q1], widths[s1], tolZ);
    };
    const std::vector<std::pair<int, int>> runs = supportedRuns(sup);
    bool reject = false;
    if (!runs.empty())
    {
      auto best = runs[0];
      for (const auto &r : runs)
        if (r.second - r.first > best.second - best.first)
          best = r;
      const int ra = best.first, rb = best.second, nrun = rb - ra + 1;
      std::vector<double> rel, zall;
      for (int k = ra; k <= rb; ++k)
      {
        if (fin(evid[static_cast<std::size_t>(k)].reliefM))
          rel.push_back(evid[static_cast<std::size_t>(k)].reliefM);
        if (fin(evid[static_cast<std::size_t>(k)].centerZ))
          zall.push_back(evid[static_cast<std::size_t>(k)].centerZ);
      }
      const double relMed = rel.empty() ? 0.0 : std::abs(medianOf(rel));
      const double zMed = zall.empty() ? kNaN : medianOf(zall);
      if (nrun >= 4)
      {
        const int aa = std::max(1, nrun / 4);
        const int bb = std::min(nrun - 1, std::max(aa + 1, nrun - aa));
        bool allFin = true;
        std::vector<double> zrun;
        for (int k = ra; k <= rb; ++k)
        {
          zrun.push_back(evid[static_cast<std::size_t>(k)].centerZ);
          allFin = allFin && fin(zrun.back());
        }
        if (bb > aa && allFin && relMed > 1e-9)
        {
          const double za = medianOf(std::vector<double>(zrun.begin(), zrun.begin() + aa));
          const double zm = medianOf(std::vector<double>(zrun.begin() + aa, zrun.begin() + bb));
          const double zb = medianOf(std::vector<double>(zrun.begin() + (nrun - aa), zrun.end()));
          if (zm - std::max(za, zb) > HUMP_FRAC * relMed)
            reject = true;
        }
      }
      if (!reject && fin(zMed) && nrun >= 2)
      {
        double runLen = 0.0;
        for (int k = ra; k < rb; ++k)
          runLen += seglen[static_cast<std::size_t>(k)];
        const double tolPl = std::max(0.05 * relMed, 1e-9);
        const auto plateau = [&](const SectionEvidence &e)
        {
          if (!(fin(e.centerZ) && fin(e.leftZ) && fin(e.rightZ) && fin(e.marginM)))
            return false;
          const double mx = std::max(e.leftZ, e.rightZ);
          return e.centerZ >= 0.85 * zMed && e.marginM <= 0.0 && std::abs(mx - e.centerZ) <= tolPl;
        };
        double plL = 0.0, plR = 0.0;
        for (int j = ra - 1; j >= 0 && plateau(evid[static_cast<std::size_t>(j)]); --j)
          plL += seglen[static_cast<std::size_t>(j)];
        for (int j = rb + 1; j < static_cast<int>(n) && plateau(evid[static_cast<std::size_t>(j)]); ++j)
          plR += seglen[static_cast<std::size_t>(j - 1)];
        if (std::max(plL, plR) >= PLATEAU_FRAC * runLen && runLen > 0)
          reject = true;
      }
    }
    if (reject)
      continue;
    // centre-depth continuity (pit chain)
    bool closedChain = false;
    for (std::size_t r = 0; r + 1 < runs.size() && !closedChain; ++r)
    {
      const auto [a0, b0] = runs[r];
      const auto [a1, b1] = runs[r + 1];
      if (b0 + 1 >= a1)
        continue;
      bool okGap = true;
      std::vector<double> gapZ;
      for (int q = b0 + 1; q < a1; ++q)
      {
        const SectionEvidence &e = evid[static_cast<std::size_t>(q)];
        const double lim = GAP_SIG_FRAC * std::max(e.thresholdM, 0.0);
        if (!fin(e.marginM) || !fin(e.centerZ) || !fin(e.reliefM))
        {
          okGap = false;
          break;
        }
        const bool isReturn = e.marginM <= 0.0 || (e.marginM <= lim && std::abs(e.reliefM) <= lim);
        if (!isReturn)
        {
          okGap = false;
          break;
        }
        gapZ.push_back(e.centerZ);
      }
      if (!okGap)
        continue;
      std::vector<double> peaks, rels;
      for (const auto &[lo, hi] : {runs[r], runs[r + 1]})
      {
        std::vector<double> zs, rv;
        for (int k = lo; k <= hi; ++k)
        {
          if (fin(evid[static_cast<std::size_t>(k)].centerZ))
            zs.push_back(evid[static_cast<std::size_t>(k)].centerZ);
          if (fin(evid[static_cast<std::size_t>(k)].reliefM))
            rv.push_back(std::abs(evid[static_cast<std::size_t>(k)].reliefM));
        }
        if (!zs.empty())
          peaks.push_back(*std::max_element(zs.begin(), zs.end()));
        if (!rv.empty())
          rels.push_back(medianOf(rv));
      }
      if (peaks.size() == 2 && !rels.empty())
      {
        const double gz = medianOf(gapZ), relG = medianOf(rels);
        if (std::min(peaks[0], peaks[1]) - gz >= HUMP_FRAC * std::max(relG, 1e-9))
          closedChain = true;
      }
    }
    if (closedChain)
      continue;
    // compact closed-isobath gate and enclosed-hollow gates
    bool brAny = false, brAllCompact = true, brAllClosed = true;
    for (std::size_t k = 0; k < n; ++k)
    {
      if (!sup[k] || evid[k].bracketComp[0] < 0)
        continue;
      brAny = true;
      for (int c : evid[k].bracketComp)
      {
        if (c < 0 || c >= static_cast<int>(comps.size()))
        {
          brAllCompact = brAllClosed = false;
          break;
        }
        const CompInfo &ci = comps[static_cast<std::size_t>(c)];
        if (!ci.closed)
          brAllClosed = false;
        if (!ci.closed || ci.p2a >= COMPACT_RATIO)
          brAllCompact = false;
      }
    }
    if (brAny && brAllCompact)
      continue;
    if (brAny && brAllClosed)
    {
      bool allLens = true;
      std::set<int> seenC;
      for (std::size_t k = 0; k < n && allLens; ++k)
      {
        if (!sup[k] || evid[k].bracketComp[0] < 0)
          continue;
        for (int c : evid[k].bracketComp)
        {
          if (seenC.count(c))
            continue;
          seenC.insert(c);
          if (c < 0 || c >= static_cast<int>(comps.size()))
          {
            allLens = false;
            break;
          }
          const double lr = comps[static_cast<std::size_t>(c)].lensRatio;
          if (!fin(lr) || lr >= LENS_SHAPE_MIN)
          {
            allLens = false;
            break;
          }
        }
      }
      if (allLens && !seenC.empty() && bothSupportedEndsClosed())
        continue;
      const double aspect = supLen(rs, sup) / std::max(medianSup(widths, sup), g.dx);
      if (aspect <= CLOSED_PIT_ASPECT_MAX && bothSupportedEndsClosed())
        continue;
    }
    if (!anyClosedComp)
    {
      const double aspect = supLen(rs, sup) / std::max(medianSup(widths, sup), g.dx);
      if (aspect <= CLOSED_PIT_ASPECT_MAX && axisEndClosed(z, g, rs[0], rs[1], widths[0], tolZ) &&
          axisEndClosed(z, g, rs[n - 1], rs[n - 2], widths[n - 1], tolZ))
        continue;
    }
    const double sl = supLen(rs, sup);
    if (sl < MIN_AXIS_LEN_DX * g.dx)
      continue;
    if (sl < MIN_ASPECT * std::max(medianSup(widths, sup), g.dx))
      continue;
    for (double &w : widths)
      if (!(fin(w) && w > 0))
        w = 2.0 * g.dx;
    const std::vector<Section> e0 = extendOpenEnd(z, g, rs, widths, 0, tolZ);
    const std::vector<Section> e1 = extendOpenEnd(z, g, rs, widths, 1, tolZ);
    ChannelAxis axis;
    for (auto it = e0.rbegin(); it != e0.rend(); ++it)
      axis.points.push_back(it->p), axis.widthM.push_back(it->w), axis.evidence.push_back(it->ev);
    for (std::size_t k = 0; k < n; ++k)
      axis.points.push_back(rs[k]), axis.widthM.push_back(widths[k]), axis.evidence.push_back(evid[k]);
    for (const Section &s : e1)
      axis.points.push_back(s.p), axis.widthM.push_back(s.w), axis.evidence.push_back(s.ev);
    axesOut.push_back(std::move(axis));
  }

  // sounding-only contour-free channels (P5)
  bool contourFree = csrc.soundings.size() >= 2;
  for (const CompInfo &ci : comps)
    contourFree = contourFree && (!ci.closed || ci.n < CLOSED_COMP_SMALL_N);
  if (contourFree)
  {
    Candidate cand;
    if (soundingOnlyAxis(z, g, S, tolZ, cand))
    {
      std::vector<char> supc(cand.rs.size());
      bool anyc = false;
      for (std::size_t k = 0; k < supc.size(); ++k)
      {
        supc[k] = cand.ev[k].status == SectionStatus::Supported ? 1 : 0;
        anyc = anyc || supc[k];
      }
      if (anyc)
      {
        const double slc = supLen(cand.rs, supc);
        const double mwc = medianSup(cand.w, supc);
        if (slc >= MIN_AXIS_LEN_DX * g.dx && slc >= MIN_ASPECT * std::max(mwc, g.dx))
        {
          std::array<double, 3> coef{};
          Field resCs = z, den;
          if (fitBackgroundPlane(z, g, coef))
          {
            Field resC;
            planeResidual(z, g, coef, resC);
            blurFinite(resC, g.nx, g.ny, SND_RIDGE_SIGMA, resCs, den);
          }
          std::size_t s0 = 0, s1 = supc.size() - 1;
          while (!supc[s0])
            ++s0;
          while (!supc[s1])
            --s1;
          const std::size_t q0 = std::min(cand.rs.size() - 1, s0 + 1);
          const std::size_t q1 = s1 >= 1 ? s1 - 1 : 0;
          const bool closedC = sndEndClosed(resCs, z, g, cand.rs[s0], cand.rs[q0], mwc, tolZ, sSnd) &&
                               sndEndClosed(resCs, z, g, cand.rs[s1], cand.rs[q1], mwc, tolZ, sSnd);
          const double aspC = slc / std::max(mwc, g.dx);
          if (!(closedC && aspC <= CLOSED_PIT_ASPECT_MAX))
          {
            bool replaceOk = axesOut.empty();
            if (!replaceOk)
              replaceOk = axisMinContourDist(csrc, cand.rs, g.dx) > mwc;
            if (replaceOk)
            {
              axesOut.clear();
              ChannelAxis a;
              a.points = cand.rs;
              a.widthM = cand.w;
              a.evidence = cand.ev;
              axesOut.push_back(std::move(a));
            }
          }
        }
      }
    }
  }

  // data-gap bridging over missing depth
  bool anyNaN = false;
  for (double v : z)
    anyNaN = anyNaN || !fin(v);
  if (axesOut.size() >= 2 && anyNaN)
  {
    struct EndInfo
    {
      P2 p, out;
      SectionStatus st;
      double w;
      bool ok;
    };
    const auto endInfo = [](const ChannelAxis &a, int side)
    {
      EndInfo e{};
      const std::size_t m = a.points.size();
      const P2 p = side == 0 ? a.points[0] : a.points[m - 1];
      const P2 q = side == 0 ? (m > 1 ? a.points[1] : a.points[0]) : (m > 1 ? a.points[m - 2] : a.points[m - 1]);
      const double nr = std::hypot(p[0] - q[0], p[1] - q[1]);
      e.ok = nr > 1e-9;
      if (!e.ok)
        return e;
      e.p = p;
      e.out = {(p[0] - q[0]) / nr, (p[1] - q[1]) / nr};
      e.st = side == 0 ? a.evidence.front().status : a.evidence.back().status;
      e.w = side == 0 ? a.widthM.front() : a.widthM.back();
      return e;
    };
    const auto good = [](SectionStatus s) { return s == SectionStatus::Supported || s == SectionStatus::Weak; };
    bool merged = true;
    while (merged && axesOut.size() >= 2)
    {
      merged = false;
      double bestD = kInf;
      std::size_t bia = 0, bib = 0;
      int bsa = 0, bsb = 0;
      P2 bgd{0, 0};
      for (std::size_t ia = 0; ia < axesOut.size(); ++ia)
        for (std::size_t ib = ia + 1; ib < axesOut.size(); ++ib)
          for (int sa = 0; sa < 2; ++sa)
          {
            const EndInfo ea = endInfo(axesOut[ia], sa);
            if (!ea.ok || !good(ea.st))
              continue;
            for (int sb = 0; sb < 2; ++sb)
            {
              const EndInfo eb = endInfo(axesOut[ib], sb);
              if (!eb.ok || !good(eb.st))
                continue;
              const double gx = eb.p[0] - ea.p[0], gy = eb.p[1] - ea.p[1];
              const double dg = std::hypot(gx, gy);
              const double wmed = 0.5 * (ea.w + eb.w);
              if (dg <= 1e-6 || dg > BRIDGE_GAP_W * std::max(wmed, g.dx))
                continue;
              const P2 gd{gx / dg, gy / dg};
              if (ea.out[0] * gd[0] + ea.out[1] * gd[1] < BRIDGE_GAP_COS ||
                  -(eb.out[0] * gd[0] + eb.out[1] * gd[1]) < BRIDGE_GAP_COS ||
                  -(ea.out[0] * eb.out[0] + ea.out[1] * eb.out[1]) < BRIDGE_GAP_COS)
                continue;
              const int ns = std::max(3, static_cast<int>(std::ceil(dg / std::max(g.dx * 0.5, 1e-6))) + 1);
              bool allFin = true;
              for (int q = 1; q < ns - 1; ++q)
              {
                const double s = dg * q / (ns - 1);
                allFin = allFin && fin(bilinear(z, g, ea.p[0] + gd[0] * s, ea.p[1] + gd[1] * s));
              }
              if (allFin)
                continue;
              if (dg < bestD)
                bestD = dg, bia = ia, bib = ib, bsa = sa, bsb = sb, bgd = gd;
            }
          }
      if (!fin(bestD))
        break;
      ChannelAxis A = axesOut[bia], B = axesOut[bib];
      if (bsa == 0)
      {
        std::reverse(A.points.begin(), A.points.end());
        std::reverse(A.widthM.begin(), A.widthM.end());
        std::reverse(A.evidence.begin(), A.evidence.end());
      }
      if (bsb == 1)
      {
        std::reverse(B.points.begin(), B.points.end());
        std::reverse(B.widthM.begin(), B.widthM.end());
        std::reverse(B.evidence.begin(), B.evidence.end());
      }
      const P2 pA = A.points.back(), pB = B.points.front();
      const double wA = A.widthM.back(), wB = B.widthM.front();
      const int nb = std::max(1, static_cast<int>(std::ceil(bestD / (DX_FRAC * g.dx))) - 1);
      ChannelAxis M = A;
      for (int q = 1; q <= nb; ++q)
      {
        const double t = q / static_cast<double>(nb + 1);
        const P2 p{pA[0] + t * (pB[0] - pA[0]), pA[1] + t * (pB[1] - pA[1])};
        const double wq = wA + t * (wB - wA);
        const Profile pr = profileEvidence(z, g, p[0], p[1], bgd[0], bgd[1], wq);
        SrcHit h;
        if (fin(pr.margin))
          h = sectionSource(S, p, bgd, wq, pr.cz, pr.relief, g.dx, sSnd);
        SectionEvidence ev;
        classify(ev, pr, h, sig(tolZ, pr.cz));
        M.points.push_back(p), M.widthM.push_back(wq), M.evidence.push_back(ev);
      }
      M.points.insert(M.points.end(), B.points.begin(), B.points.end());
      M.widthM.insert(M.widthM.end(), B.widthM.begin(), B.widthM.end());
      M.evidence.insert(M.evidence.end(), B.evidence.begin(), B.evidence.end());
      const std::size_t lo = std::min(bia, bib), hi = std::max(bia, bib);
      axesOut.erase(axesOut.begin() + static_cast<std::ptrdiff_t>(hi));
      axesOut.erase(axesOut.begin() + static_cast<std::ptrdiff_t>(lo));
      axesOut.insert(axesOut.begin() + static_cast<std::ptrdiff_t>(lo), std::move(M));
      merged = true;
    }
  }
  return axesOut;
}

namespace
{

// One axis piece kept by a tile: cut[0]/cut[1] mark a front/back end that stops only because the
// axis left the tile core (a seam), not because the detector ended the axis there.
struct TilePiece
{
  ChannelAxis axis;
  std::array<bool, 2> cut{false, false};
  int tile = 0;
};

// Outward unit direction of a piece end (side 0 = front, 1 = back); zero when degenerate.
std::array<double, 2> pieceEndOut(const ChannelAxis &a, int side)
{
  const std::size_t n = a.points.size();
  const std::array<double, 2> &e = side == 0 ? a.points[0] : a.points[n - 1];
  const std::array<double, 2> &in = side == 0 ? a.points[1] : a.points[n - 2];
  const double dx = e[0] - in[0], dy = e[1] - in[1];
  const double len = std::hypot(dx, dy);
  if (len <= 0.0)
    return {0.0, 0.0};
  return {dx / len, dy / len};
}

void reverseAxis(ChannelAxis &a)
{
  std::reverse(a.points.begin(), a.points.end());
  std::reverse(a.widthM.begin(), a.widthM.end());
  std::reverse(a.evidence.begin(), a.evidence.end());
}

void appendAxis(ChannelAxis &into, const ChannelAxis &tail)
{
  into.points.insert(into.points.end(), tail.points.begin(), tail.points.end());
  into.widthM.insert(into.widthM.end(), tail.widthM.begin(), tail.widthM.end());
  into.evidence.insert(into.evidence.end(), tail.evidence.begin(), tail.evidence.end());
}

// Seam link candidate: piece a's end sa meets piece b's end sb.
struct SeamLink
{
  double gap = 0.0;
  std::size_t a = 0;
  int sa = 0;
  std::size_t b = 0;
  int sb = 0;
};

// Collect every admissible seam link: both ends cut, different tiles, ends within `tol` and the two
// pieces leaving the seam in opposite directions. Sorted by (gap, a, sa, b, sb) for determinism.
std::vector<SeamLink> seamLinks(const std::vector<TilePiece> &pieces, double tol)
{
  constexpr double kOppositeCos = 0.5;
  std::vector<SeamLink> links;
  for (std::size_t a = 0; a < pieces.size(); ++a)
    for (std::size_t b = a + 1; b < pieces.size(); ++b)
    {
      if (pieces[a].tile == pieces[b].tile)
        continue;
      for (int sa = 0; sa < 2; ++sa)
        for (int sb = 0; sb < 2; ++sb)
        {
          if (!pieces[a].cut[static_cast<std::size_t>(sa)] || !pieces[b].cut[static_cast<std::size_t>(sb)])
            continue;
          const ChannelAxis &A = pieces[a].axis, &B = pieces[b].axis;
          const std::array<double, 2> &pa = sa == 0 ? A.points.front() : A.points.back();
          const std::array<double, 2> &pb = sb == 0 ? B.points.front() : B.points.back();
          const double gap = std::hypot(pb[0] - pa[0], pb[1] - pa[1]);
          if (gap > tol)
            continue;
          const std::array<double, 2> oa = pieceEndOut(A, sa), ob = pieceEndOut(B, sb);
          if (oa[0] * ob[0] + oa[1] * ob[1] > -kOppositeCos)
            continue;
          links.push_back({gap, a, sa, b, sb});
        }
    }
  std::sort(links.begin(), links.end(), [](const SeamLink &x, const SeamLink &y)
            { return std::tie(x.gap, x.a, x.sa, x.b, x.sb) < std::tie(y.gap, y.a, y.sa, y.b, y.sb); });
  return links;
}

// Rejoin axis pieces cut at tile seams into whole axes (#238 review: a channel crossing a seam was
// emitted as separate axes). Greedy shortest-gap matching, each cut end used once; a chain is
// emitted at the position of its first piece, so the order stays row-major and deterministic.
std::vector<ChannelAxis> stitchSeamPieces(std::vector<TilePiece> &pieces, double tol)
{
  const std::size_t n = pieces.size();
  std::vector<std::array<long, 2>> partner(n, {-1, -1}); // linked (piece * 2 + side) per end
  for (const SeamLink &l : seamLinks(pieces, tol))
  {
    std::array<long, 2> &pa = partner[l.a];
    std::array<long, 2> &pb = partner[l.b];
    if (pa[static_cast<std::size_t>(l.sa)] >= 0 || pb[static_cast<std::size_t>(l.sb)] >= 0)
      continue;
    pa[static_cast<std::size_t>(l.sa)] = static_cast<long>(l.b * 2) + l.sb;
    pb[static_cast<std::size_t>(l.sb)] = static_cast<long>(l.a * 2) + l.sa;
  }
  std::vector<bool> used(n, false);
  std::vector<ChannelAxis> out;
  for (std::size_t first = 0; first < n; ++first)
  {
    if (used[first])
      continue;
    // Walk back to a chain end (or around a ring to `first` itself), then emit forward from it.
    std::size_t head = first;
    int headFree = 0; // the side of `head` that starts the chain
    for (std::size_t steps = 0; steps < n; ++steps)
    {
      const long back = partner[head][static_cast<std::size_t>(headFree)];
      if (back < 0)
        break;
      const std::size_t prev = static_cast<std::size_t>(back / 2);
      if (prev == first)
        break;
      headFree = 1 - static_cast<int>(back % 2);
      head = prev;
    }
    ChannelAxis chain;
    std::size_t cur = head;
    int inSide = headFree;
    while (!used[cur])
    {
      used[cur] = true;
      ChannelAxis piece = std::move(pieces[cur].axis);
      if (inSide == 1)
        reverseAxis(piece);
      appendAxis(chain, piece);
      const long next = partner[cur][static_cast<std::size_t>(1 - inSide)];
      if (next < 0)
        break;
      cur = static_cast<std::size_t>(next / 2);
      inSide = static_cast<int>(next % 2);
    }
    out.push_back(std::move(chain));
  }
  return out;
}

} // namespace

std::vector<ChannelAxis> detectChannelAxesTiled(const AnalysisGrid &grid, const ChartSources &src, int tileCells,
                                                int haloCells, int threads)
{
  const int ntx = std::max(1, (grid.nx + tileCells - 1) / tileCells);
  const int nty = std::max(1, (grid.ny + tileCells - 1) / tileCells);
  const int ntiles = ntx * nty;
  std::vector<std::vector<TilePiece>> perTile(static_cast<std::size_t>(ntiles));
  std::atomic<int> next{0};
  const auto work = [&]()
  {
    for (int t = next++; t < ntiles; t = next++)
    {
      const int tx = t % ntx, ty = t / ntx;
      const int ci0 = tx * tileCells, cj0 = ty * tileCells;
      const int ci1 = std::min(grid.nx, ci0 + tileCells), cj1 = std::min(grid.ny, cj0 + tileCells);
      const int i0 = std::max(0, ci0 - haloCells), j0 = std::max(0, cj0 - haloCells);
      const int i1 = std::min(grid.nx, ci1 + haloCells), j1 = std::min(grid.ny, cj1 + haloCells);
      AnalysisGrid sub;
      sub.nx = i1 - i0, sub.ny = j1 - j0, sub.dx = grid.dx;
      sub.x0 = grid.x0 + i0 * grid.dx, sub.y0 = grid.y0 + j0 * grid.dx;
      sub.z.resize(static_cast<std::size_t>(sub.nx) * sub.ny);
      bool anyFin = false;
      for (int j = j0; j < j1; ++j)
        for (int i = i0; i < i1; ++i)
        {
          const double v = grid.z[static_cast<std::size_t>(j) * grid.nx + i];
          sub.z[static_cast<std::size_t>(j - j0) * sub.nx + (i - i0)] = v;
          anyFin = anyFin || std::isfinite(v);
        }
      if (!anyFin)
        continue;
      const double bx0 = sub.x0, by0 = sub.y0, bx1 = sub.x0 + (sub.nx - 1) * grid.dx,
                   by1 = sub.y0 + (sub.ny - 1) * grid.dx;
      ChartSources ss;
      for (const auto &s : src.soundings)
        if (s[0] >= bx0 && s[0] <= bx1 && s[1] >= by0 && s[1] <= by1)
          ss.soundings.push_back(s);
      for (std::size_t e = 0; e < src.contourSegs.size(); ++e)
      {
        const auto &sg = src.contourSegs[e];
        if (std::max(sg[0], sg[2]) < bx0 || std::min(sg[0], sg[2]) > bx1 || std::max(sg[1], sg[3]) < by0 ||
            std::min(sg[1], sg[3]) > by1)
          continue;
        ss.contourSegs.push_back(sg);
        ss.contourLevel.push_back(src.contourLevel[e]);
      }
      // Core box: half-open, with edges half a cell outside the core's first and last grid nodes, so
      // every grid node (and every axis point, which stays inside the grid) has exactly one owning tile.
      const double cx0 = grid.x0 + (ci0 - 0.5) * grid.dx, cy0 = grid.y0 + (cj0 - 0.5) * grid.dx;
      const double cx1 = grid.x0 + (ci1 - 0.5) * grid.dx, cy1 = grid.y0 + (cj1 - 0.5) * grid.dx;
      const auto inCore = [&](const std::array<double, 2> &p)
      { return p[0] >= cx0 && p[0] < cx1 && p[1] >= cy0 && p[1] < cy1; };
      for (ChannelAxis &a : detectChannelAxes(sub, ss))
      {
        TilePiece piece;
        piece.tile = t;
        const auto flush = [&](bool cutBack)
        {
          piece.cut[1] = cutBack;
          if (piece.axis.points.size() >= 2)
            perTile[static_cast<std::size_t>(t)].push_back(std::move(piece));
          piece = TilePiece{};
          piece.tile = t;
        };
        for (std::size_t k = 0; k < a.points.size(); ++k)
        {
          if (inCore(a.points[k]))
          {
            if (piece.axis.points.empty())
              piece.cut[0] = k > 0; // the axis entered the core from a neighbouring tile
            piece.axis.points.push_back(a.points[k]);
            piece.axis.widthM.push_back(a.widthM[k]);
            piece.axis.evidence.push_back(a.evidence[k]);
          }
          else if (!piece.axis.points.empty())
            flush(true);
        }
        flush(false);
      }
    }
  };
  // Peak RSS, not CPU, bounds the tiled detector: a 320-core + 96-halo tile is ~512 x 512 cells and
  // the detector holds ~20 full-tile double fields, so each worker costs tens of MB. #241 measured
  // 312 MB peak at 8 workers; kMaxTileWorkers keeps the whole-chart run inside the 160 MB target.
  // The output does not depend on the worker count: tiles are appended in tile order.
  constexpr int kMaxTileWorkers = 3;
  int nth = threads > 0 ? threads
                        : static_cast<int>(std::max(1u, std::min(static_cast<unsigned>(kMaxTileWorkers),
                                                                 std::thread::hardware_concurrency())));
  nth = std::min(nth, ntiles);
  std::vector<std::thread> pool;
  for (int k = 1; k < nth; ++k)
    pool.emplace_back(work);
  work();
  for (std::thread &th : pool)
    th.join();
  std::vector<TilePiece> pieces;
  for (auto &v : perTile)
    for (TilePiece &p : v)
      pieces.push_back(std::move(p));
  // Neighbouring tiles see the same channel through different windows, so the two sides of a seam
  // can be offset by a cell or two; kSeamGapDx bounds the gap that still counts as one axis.
  constexpr double kSeamGapDx = 3.0;
  return stitchSeamPieces(pieces, kSeamGapDx * grid.dx);
}

} // namespace leadline::channels
