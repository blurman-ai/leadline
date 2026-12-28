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
void blurRows(const Field &a, int nx, int ny, const std::vector<double> &k, Field &tmp)
{
  const int r = static_cast<int>(k.size() / 2);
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
}

void blurCols(const Field &tmp, int nx, int ny, const std::vector<double> &k, Field &out)
{
  const int r = static_cast<int>(k.size() / 2);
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
}

[[nodiscard]] Field blurZero(const Field &a, int nx, int ny, double sigma)
{
  if (nx < 2 || ny < 2)
    return a;
  const std::vector<double> k = gaussKernel(sigma);
  Field tmp(a.size(), 0.0);
  blurRows(a, nx, ny, k, tmp);
  Field out(a.size(), 0.0);
  blurCols(tmp, nx, ny, k, out);
  return out;
}

struct BlurOut
{
  Field &value;
  Field &weight;
};

// Normalised blur over finite cells; NaN where the finite weight is <= 0.08.
void blurFinite(const Field &z, int nx, int ny, double sigma, BlurOut out)
{
  Field zf(z.size()), w(z.size());
  for (std::size_t q = 0; q < z.size(); ++q)
  {
    const bool f = fin(z[q]);
    zf[q] = f ? z[q] : 0.0;
    w[q] = f ? 1.0 : 0.0;
  }
  const Field num = blurZero(zf, nx, ny, sigma);
  out.weight = blurZero(w, nx, ny, sigma);
  out.value.assign(z.size(), kNaN);
  for (std::size_t q = 0; q < z.size(); ++q)
    if (out.weight[q] > 0.08)
      out.value[q] = num[q] / out.weight[q];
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

[[nodiscard]] double robustRange(const Field &z)
{
  std::vector<double> zw;
  for (double v : z)
    if (fin(v))
      zw.push_back(v);
  if (zw.size() < 16)
    return 0.0;
  double zr = percentile(zw, 95) - percentile(zw, 5);
  if (!fin(zr) || zr <= 1e-9)
    zr = std::max(*std::max_element(zw.begin(), zw.end()) - *std::min_element(zw.begin(), zw.end()), 1e-9);
  return zr;
}

struct RidgeUpdate
{
  double xx, yy, xy;
  double scale, sigM;
  bool denOk;
};

void updateRidgeAt(std::size_t q, RidgeUpdate u, Ridge &rr)
{
  if (!(fin(u.xx) && fin(u.yy) && fin(u.xy)))
    u.xx = u.yy = u.xy = 0.0;
  const double half = 0.5 * (u.xx - u.yy);
  const double disc = std::sqrt(half * half + u.xy * u.xy);
  const double tr = u.xx + u.yy;
  const double l1 = 0.5 * tr - disc, l2 = 0.5 * tr + disc;
  const double a = std::max(-l1, 0.0);
  const double linefac = a > 1e-12 ? std::clamp((a + l2) / a, 0.0, 1.0) : 0.0;
  const double Rs = (u.denOk && fin(linefac * a * u.scale)) ? linefac * a * u.scale : 0.0;
  if (Rs > rr.R[q] && Rs > 0.0)
  {
    const double theta = 0.5 * std::atan2(2.0 * u.xy, u.xx - u.yy);
    rr.R[q] = Rs;
    rr.vnx[q] = -std::sin(theta);
    rr.vny[q] = std::cos(theta);
    rr.smap[q] = u.sigM;
  }
}

void accumulateSigma(const Field &z, const G &g, double sigPx, double zr, Ridge &rr)
{
  Field zs, den;
  blurFinite(z, g.nx, g.ny, sigPx, {zs, den});
  std::size_t okN = 0;
  for (double d : den)
    okN += d > 0.08 ? 1 : 0;
  if (okN < 16)
    return;
  const int nx = g.nx, ny = g.ny;
  const Field gy = gradient(zs, nx, ny, g.dx, false), gx = gradient(zs, nx, ny, g.dx, true);
  const Field dxx = gradient(gx, nx, ny, g.dx, true), dyy = gradient(gy, nx, ny, g.dx, false);
  const Field gyx = gradient(gy, nx, ny, g.dx, true), gxy = gradient(gx, nx, ny, g.dx, false);
  const double sigM = sigPx * g.dx;
  const double scale = std::pow(sigM, HP_EXP) / zr;
  for (std::size_t q = 0; q < z.size(); ++q)
    updateRidgeAt(q, {dxx[q], dyy[q], 0.5 * (gyx[q] + gxy[q]), scale, sigM, den[q] > 0.08}, rr);
}

[[nodiscard]] Ridge ridgeResponse(const Field &z, const G &g)
{
  const std::size_t N = z.size();
  Ridge rr{Field(N, 0.0), Field(N, 0.0), Field(N, 1.0), Field(N, g.dx), 0.0};
  const double zr = robustRange(z);
  if (zr <= 0.0)
    return rr;
  rr.zRng = zr;
  for (double sigPx : SIGMA_CELLS)
    accumulateSigma(z, g, sigPx, zr, rr);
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

using PixHeap = std::priority_queue<std::pair<double, int>, std::vector<std::pair<double, int>>, std::greater<>>;

struct PathTree
{
  std::vector<double> dist;
  std::vector<int> prev;
  int far = 0;
};

struct RelaxCtx
{
  const std::vector<Pix> &pix;
  const std::map<Pix, int> &index;
  std::vector<double> &dist;
  std::vector<int> &prev;
  PixHeap &heap;
};

void relaxNeighbors(int u, double d, RelaxCtx c)
{
  const auto [j, i] = c.pix[static_cast<std::size_t>(u)];
  for (int dj = -1; dj <= 1; ++dj)
    for (int di = -1; di <= 1; ++di)
    {
      if (dj == 0 && di == 0)
        continue;
      const auto it = c.index.find({j + dj, i + di});
      if (it == c.index.end())
        continue;
      const int v = it->second;
      const double nd = d + ((dj != 0 && di != 0) ? 1.41421356237 : 1.0);
      if (nd < c.dist[static_cast<std::size_t>(v)] - 1e-12)
      {
        c.dist[static_cast<std::size_t>(v)] = nd;
        c.prev[static_cast<std::size_t>(v)] = u;
        c.heap.push({nd, v});
      }
    }
}

// Dijkstra over 8-connected pixels of `pix` from `start`; returns (dist, prev, farthest).
[[nodiscard]] PathTree dijkstraPath(const std::vector<Pix> &pix, const std::map<Pix, int> &index, int start)
{
  PathTree tree;
  tree.dist.assign(pix.size(), kInf);
  tree.prev.assign(pix.size(), -1);
  tree.dist[static_cast<std::size_t>(start)] = 0.0;
  PixHeap heap;
  heap.push({0.0, start});
  while (!heap.empty())
  {
    const auto [d, u] = heap.top();
    heap.pop();
    if (d > tree.dist[static_cast<std::size_t>(u)] + 1e-12)
      continue;
    relaxNeighbors(u, d, {pix, index, tree.dist, tree.prev, heap});
  }
  tree.far = start;
  double best = -1.0;
  for (std::size_t k = 0; k < tree.dist.size(); ++k)
    if (fin(tree.dist[k]) && tree.dist[k] > best)
    {
      best = tree.dist[k];
      tree.far = static_cast<int>(k);
    }
  return tree;
}

[[nodiscard]] std::vector<Pix> floodComponent(const std::set<Pix> &work, const Pix &start, std::set<Pix> &seen)
{
  std::vector<Pix> sub;
  std::queue<Pix> q;
  q.push(start);
  seen.insert(start);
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
  return sub;
}

[[nodiscard]] std::vector<std::vector<Pix>> connected8(const std::set<Pix> &work)
{
  std::vector<std::vector<Pix>> subs;
  std::set<Pix> seen;
  for (const Pix &p : work)
  {
    if (seen.count(p))
      continue;
    subs.push_back(floodComponent(work, p, seen));
  }
  return subs;
}

[[nodiscard]] std::set<Pix> maskPixels(const std::vector<char> &mask, const G &g)
{
  std::set<Pix> all;
  for (int j = 0; j < g.ny; ++j)
    for (int i = 0; i < g.nx; ++i)
      if (mask[static_cast<std::size_t>(j) * g.nx + i])
        all.insert({j, i});
  return all;
}

void dropPixels(const std::vector<Pix> &sub, std::set<Pix> &work)
{
  for (const Pix &p : sub)
    work.erase(p);
}

// Longest shortest path inside one 8-connected component, as pixel indices into `sub`.
[[nodiscard]] std::vector<Pix> longestPathIn(const std::vector<Pix> &sub, int minLenPx)
{
  std::map<Pix, int> index;
  for (std::size_t k = 0; k < sub.size(); ++k)
    index[sub[k]] = static_cast<int>(k);
  std::size_t start = 0;
  for (std::size_t k = 1; k < sub.size(); ++k)
    if (sub[k].first + sub[k].second < sub[start].first + sub[start].second)
      start = k;
  const PathTree t1 = dijkstraPath(sub, index, static_cast<int>(start));
  const PathTree t2 = dijkstraPath(sub, index, t1.far);
  std::vector<int> pidx;
  for (int cur = t2.far; cur != -1; cur = t2.prev[static_cast<std::size_t>(cur)])
  {
    pidx.push_back(cur);
    if (cur == t1.far)
      break;
  }
  std::reverse(pidx.begin(), pidx.end());
  std::vector<Pix> path;
  if (static_cast<int>(pidx.size()) < minLenPx)
    return path;
  for (int t : pidx)
    path.push_back(sub[static_cast<std::size_t>(t)]);
  return path;
}

[[nodiscard]] std::vector<std::vector<Pix>> extractPaths(const std::vector<char> &mask, const G &g, int minLenPx)
{
  std::vector<std::vector<Pix>> paths;
  for (const std::vector<Pix> &comp : connected8(maskPixels(mask, g)))
  {
    if (static_cast<int>(comp.size()) < minLenPx)
      continue;
    std::set<Pix> work(comp.begin(), comp.end());
    while (static_cast<int>(work.size()) >= minLenPx)
    {
      std::vector<Pix> bestPath;
      for (const std::vector<Pix> &sub : connected8(work))
      {
        std::vector<Pix> path = longestPathIn(sub, minLenPx);
        if (path.empty())
        {
          dropPixels(sub, work);
          continue;
        }
        if (bestPath.empty() || path.size() > bestPath.size())
          bestPath = std::move(path);
      }
      if (bestPath.empty())
        break;
      dropPixels(bestPath, work);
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

void polylineGradients(const Poly &pts, std::vector<double> &gx, std::vector<double> &gy, std::vector<double> &nr)
{
  const std::size_t n = pts.size();
  gx.assign(n, 0.0);
  gy.assign(n, 0.0);
  nr.assign(n, 0.0);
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
}

[[nodiscard]] std::size_t nearestGood(const std::vector<std::size_t> &good, std::size_t k)
{
  std::size_t best = good[0];
  for (std::size_t gk : good)
    if ((gk > k ? gk - k : k - gk) < (best > k ? best - k : k - best))
      best = gk;
  return best;
}

void estimateTangents(const Poly &pts, std::vector<double> &tx, std::vector<double> &ty)
{
  const std::size_t n = pts.size();
  tx.assign(n, 1.0);
  ty.assign(n, 0.0);
  if (n <= 1)
    return;
  std::vector<double> gx, gy, nr;
  polylineGradients(pts, gx, gy, nr);
  std::vector<std::size_t> good;
  for (std::size_t k = 0; k < n; ++k)
    if (nr[k] >= 1e-12)
      good.push_back(k);
  if (good.empty())
    return;
  for (std::size_t k = 0; k < n; ++k)
  {
    const std::size_t s = nr[k] < 1e-12 ? nearestGood(good, k) : k;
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

[[nodiscard]] Profile profileEvidence(const Field &z, const G &g, P2 c, P2 t, double w)
{
  const double x = c[0], y = c[1];
  const double tx = t[0], ty = t[1];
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

struct EndRun
{
  P2 p, t;
  double ww, tolZ, bankRef;
};

[[nodiscard]] bool closedRunAhead(const Field &z, const G &g, const EndRun &r)
{
  const int nStep = static_cast<int>(std::lround(CLOSED_END_REACH_W / CLOSED_END_STEP_W));
  for (int k = 1; k <= nStep; ++k)
  {
    const double m = k * CLOSED_END_STEP_W;
    const double xx = r.p[0] + r.t[0] * m * r.ww, yy = r.p[1] + r.t[1] * m * r.ww;
    if (!g.inside(xx, yy))
      return false;
    const Profile e = profileEvidence(z, g, {xx, yy}, r.t, r.ww);
    if (!fin(e.margin))
      return false;
    const double T = sig(r.tolZ, e.cz);
    if (e.margin <= T)
      return fin(e.cz) && e.cz <= r.bankRef + T;
  }
  return false;
}

struct EndProbe
{
  P2 p, q;
  double w;
};

[[nodiscard]] bool axisEndClosed(const Field &z, const G &g, const EndProbe &e, double tolZ)
{
  const P2 p = e.p, q = e.q;
  const double ex = p[0] - q[0], ey = p[1] - q[1];
  const double nt = std::hypot(ex, ey);
  if (nt <= 1e-9)
    return false;
  const double tx = ex / nt, ty = ey / nt;
  if (std::min({p[0] - g.x0, g.xmax() - p[0], p[1] - g.y0, g.ymax() - p[1]}) <= 1.5 * g.dx)
    return false;
  const double ww = std::max(e.w, 2.0 * g.dx);
  const Profile e0 = profileEvidence(z, g, p, {tx, ty}, ww);
  if (!fin(e0.margin))
    return false;
  const double bankRef = std::max(e0.lz, e0.rz);
  return closedRunAhead(z, g, {p, {tx, ty}, ww, tolZ, bankRef});
}

// Half-depth crossing width along the normal; returns (width, centre offset).
struct WidthGeom
{
  const Field &z;
  const G &g;
  P2 c, t;
  double w0, wmax;
};

struct SampleLine
{
  std::vector<double> ss, zs;
};

[[nodiscard]] SampleLine sampleAcross(const WidthGeom &geo, double w, double step)
{
  const int ns = static_cast<int>(std::ceil(WIDTH_SEARCH * w / step));
  const int n = 2 * ns + 1;
  const P2 nrm{-geo.t[1], geo.t[0]};
  SampleLine s;
  s.ss.resize(static_cast<std::size_t>(n));
  s.zs.resize(static_cast<std::size_t>(n));
  for (int q = 0; q < n; ++q)
  {
    s.ss[static_cast<std::size_t>(q)] = (q - ns) * step;
    s.zs[static_cast<std::size_t>(q)] = bilinear(geo.z, geo.g, geo.c[0] + nrm[0] * s.ss[static_cast<std::size_t>(q)],
                                                 geo.c[1] + nrm[1] * s.ss[static_cast<std::size_t>(q)]);
  }
  return s;
}

void medianSmooth(std::vector<double> &zs)
{
  if (zs.size() < 5)
    return;
  std::vector<double> zp = zs;
  for (std::size_t k = 1; k + 1 < zs.size(); ++k)
    zp[k] = medianOf({zs[k - 1], zs[k], zs[k + 1]});
  zs = zp;
}

struct BandMedians
{
  double c, l, r;
};

[[nodiscard]] BandMedians bandMedians(const SampleLine &s, double w)
{
  std::vector<double> c, l, r;
  for (std::size_t q = 0; q < s.ss.size(); ++q)
  {
    const double x = s.ss[q], v = s.zs[q];
    if (std::abs(x) <= 0.25 * w)
      c.push_back(v);
    if (x <= -0.75 * w && x >= -1.5 * w)
      l.push_back(v);
    if (x >= 0.75 * w && x <= 1.5 * w)
      r.push_back(v);
  }
  return {medianOf(c), medianOf(l), medianOf(r)};
}

[[nodiscard]] double leftCrossing(const SampleLine &s, double w, double lvl)
{
  const int n = static_cast<int>(s.ss.size());
  for (int k = n - 1; k >= 0; --k)
  {
    const std::size_t uk = static_cast<std::size_t>(k);
    if (!(s.ss[uk] < -0.25 * w) || !fin(s.zs[uk]))
      continue;
    if (s.zs[uk] <= lvl)
    {
      const std::size_t k2 = uk + 1;
      if (k2 < s.zs.size() && fin(s.zs[k2]) && s.zs[k2] != s.zs[uk])
        return -(s.ss[uk] + (lvl - s.zs[uk]) / (s.zs[k2] - s.zs[uk]) * (s.ss[k2] - s.ss[uk]));
      return -s.ss[uk];
    }
  }
  return kNaN;
}

[[nodiscard]] double rightCrossing(const SampleLine &s, double w, double lvl)
{
  const int n = static_cast<int>(s.ss.size());
  for (int k = 0; k < n; ++k)
  {
    const std::size_t uk = static_cast<std::size_t>(k);
    if (!(s.ss[uk] > 0.25 * w) || !fin(s.zs[uk]))
      continue;
    if (s.zs[uk] <= lvl)
    {
      const int k2 = k - 1;
      if (k2 >= 0 && fin(s.zs[static_cast<std::size_t>(k2)]) && s.zs[static_cast<std::size_t>(k2)] != s.zs[uk])
        return s.ss[uk] + (lvl - s.zs[uk]) / (s.zs[static_cast<std::size_t>(k2)] - s.zs[uk]) *
                              (s.ss[static_cast<std::size_t>(k2)] - s.ss[uk]);
      return s.ss[uk];
    }
  }
  return kNaN;
}

// Half-depth crossing width along the normal; returns (width, centre offset).
[[nodiscard]] std::pair<double, double> estimateWidth(const WidthGeom &geo)
{
  const G &g = geo.g;
  const double wcap = std::clamp(geo.w0 * WIDTH_GROW, 2.0 * g.dx, std::max(geo.wmax, 2.0 * g.dx));
  double w = std::clamp(geo.w0, 2.0 * g.dx, std::max(geo.wmax, 2.0 * g.dx));
  const double step = std::max(g.dx * WIDTH_STEP_FRAC, g.dx * 0.25);
  double off = 0.0;
  for (int it = 0; it < WIDTH_ITERS; ++it)
  {
    SampleLine s = sampleAcross(geo, w, step);
    if (!std::any_of(s.zs.begin(), s.zs.end(), [](double v) { return fin(v); }))
      break;
    medianSmooth(s.zs);
    const BandMedians bm = bandMedians(s, w);
    if (!(fin(bm.c) && fin(bm.l) && fin(bm.r)) || !(bm.l < bm.c && bm.r < bm.c))
      break;
    const double rl = leftCrossing(s, w, 0.5 * (bm.c + bm.l));
    const double rr = rightCrossing(s, w, 0.5 * (bm.c + bm.r));
    if (!fin(rl) || !fin(rr))
      continue;
    const double wn = rl + rr;
    if (fin(wn) && wn > 0)
    {
      w = std::clamp(wn, 2.0 * g.dx, std::max(wcap, 2.0 * g.dx));
      off = std::clamp(0.5 * (rr - rl), -RECENTER_MAX * wcap, RECENTER_MAX * wcap);
    }
  }
  return {w, off};
}

using SndGrid = std::unordered_map<std::int64_t, std::vector<std::size_t>>;

struct GridGeo
{
  double xmin, ymin, cell;
};

[[nodiscard]] std::int64_t cellKey(long a, long b)
{
  return (static_cast<std::int64_t>(a) << 32) ^ static_cast<std::int64_t>(b & 0xffffffff);
}

void buildSndGrid(const std::vector<std::array<double, 3>> &snd, const GridGeo &geo, SndGrid &grid)
{
  for (std::size_t k = 0; k < snd.size(); ++k)
    grid[cellKey(static_cast<long>(std::floor((snd[k][0] - geo.xmin) / geo.cell)),
                 static_cast<long>(std::floor((snd[k][1] - geo.ymin) / geo.cell)))]
        .push_back(k);
}

[[nodiscard]] double nearestNeighborInRing(const std::vector<std::array<double, 3>> &snd, const SndGrid &grid,
                                           std::size_t k, const GridGeo &geo)
{
  const long ci = static_cast<long>(std::floor((snd[k][0] - geo.xmin) / geo.cell));
  const long cj = static_cast<long>(std::floor((snd[k][1] - geo.ymin) / geo.cell));
  double best = kInf;
  for (long r = 0;; ++r)
  {
    for (long a = ci - r; a <= ci + r; ++a)
      for (long b = cj - r; b <= cj + r; ++b)
      {
        if (std::max(std::labs(a - ci), std::labs(b - cj)) != r)
          continue;
        const auto it = grid.find(cellKey(a, b));
        if (it == grid.end())
          continue;
        for (std::size_t m : it->second)
          if (m != k)
            best = std::min(best, std::hypot(snd[m][0] - snd[k][0], snd[m][1] - snd[k][1]));
      }
    if (best <= r * geo.cell || r > 4096)
      break;
  }
  return best;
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
  const GridGeo geo{xmin, ymin, std::max(std::sqrt(area / static_cast<double>(n)), 1e-6)};
  SndGrid grid;
  buildSndGrid(snd, geo, grid);
  std::vector<double> d(n);
  for (std::size_t k = 0; k < n; ++k)
    d[k] = nearestNeighborInRing(snd, grid, k, geo);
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

struct SndQuery
{
  const Src &S;
  P2 p, nv, t;
  double win, tol, cz;
};

[[nodiscard]] int countSndInWindow(const SndQuery &q)
{
  int count = 0;
  const auto &snd = q.S.c->soundings;
  const double rad = q.win * 1.4143;
  for (long a = static_cast<long>(std::floor((q.p[0] - rad) / q.S.sndCell));
       a <= static_cast<long>(std::floor((q.p[0] + rad) / q.S.sndCell)); ++a)
    for (long b = static_cast<long>(std::floor((q.p[1] - rad) / q.S.sndCell));
         b <= static_cast<long>(std::floor((q.p[1] + rad) / q.S.sndCell)); ++b)
    {
      const auto it = q.S.sndGrid.find(Src::key(a, b));
      if (it == q.S.sndGrid.end())
        continue;
      for (std::size_t k : it->second)
      {
        const double qx = snd[k][0] - q.p[0], qy = snd[k][1] - q.p[1];
        const double ss = qx * q.nv[0] + qy * q.nv[1], uu = qx * q.t[0] + qy * q.t[1];
        if (std::abs(ss) <= q.win && std::abs(uu) <= q.win && snd[k][2] >= q.cz - q.tol)
          ++count;
      }
    }
  return count;
}

struct Box
{
  double lox, hix, loy, hiy;
};

struct Bracket
{
  double level = kNaN;
  std::array<int, 2> ids{-1, -1};
};

[[nodiscard]] Box bracketBox(P2 p, P2 nv, double hs)
{
  const P2 q0{p[0] - hs * nv[0], p[1] - hs * nv[1]}, q1{p[0] + hs * nv[0], p[1] + hs * nv[1]};
  return {std::min(q0[0], q1[0]), std::max(q0[0], q1[0]), std::min(q0[1], q1[1]), std::max(q0[1], q1[1])};
}

[[nodiscard]] std::set<std::size_t> bracketCandidates(const Src &S, const Box &b)
{
  std::set<std::size_t> cand;
  for (long a = static_cast<long>(std::floor(b.lox / S.cell)); a <= static_cast<long>(std::floor(b.hix / S.cell)); ++a)
    for (long c = static_cast<long>(std::floor(b.loy / S.cell)); c <= static_cast<long>(std::floor(b.hiy / S.cell));
         ++c)
    {
      const auto it = S.segGrid.find(Src::key(a, c));
      if (it != S.segGrid.end())
        cand.insert(it->second.begin(), it->second.end());
    }
  return cand;
}

struct BracketQuery
{
  const Src &S;
  const std::set<std::size_t> &cand;
  Box box;
  P2 p, nv;
  double hs, cz;
};

using LevelFirst = std::map<double, std::pair<int, int>>; // level -> first segment id

void firstBySide(const BracketQuery &q, LevelFirst &left, LevelFirst &right)
{
  for (std::size_t e : q.cand) // ascending index, as numpy nonzero
  {
    if (!(q.S.xmin[e] <= q.box.hix && q.S.xmax[e] >= q.box.lox && q.S.ymin[e] <= q.box.hiy &&
          q.S.ymax[e] >= q.box.loy && q.S.c->contourLevel[e] < q.cz))
      continue;
    const auto &sg = q.S.c->contourSegs[e];
    const double vx = sg[2] - sg[0], vy = sg[3] - sg[1];
    const double den = q.nv[0] * vy - q.nv[1] * vx;
    if (!(std::abs(den) > 1e-12))
      continue;
    const double wx = sg[0] - q.p[0], wy = sg[1] - q.p[1];
    const double s = (wx * vy - wy * vx) / den;
    const double u = (wx * q.nv[1] - wy * q.nv[0]) / den;
    if (!(u >= 0 && u <= 1 && std::abs(s) <= q.hs))
      continue;
    const double lv = q.S.c->contourLevel[e];
    if (s < 0)
      left.emplace(lv, std::make_pair(static_cast<int>(e), 0));
    else if (s > 0)
      right.emplace(lv, std::make_pair(static_cast<int>(e), 0));
  }
}

[[nodiscard]] Bracket matchBrackets(const LevelFirst &left, const LevelFirst &right)
{
  Bracket br;
  for (auto it = left.rbegin(); it != left.rend(); ++it)
  {
    const auto jt = right.find(it->first);
    if (jt != right.end())
    {
      br.level = it->first;
      br.ids = {it->second.first, jt->second.first};
      break;
    }
  }
  return br;
}

struct SectionQuery
{
  const Src &S;
  P2 p, t;
  double w, cz, relief, mSnd;
};

[[nodiscard]] SrcHit sectionSource(const SectionQuery &q)
{
  SrcHit h;
  const P2 nv{-q.t[1], q.t[0]};
  const double hs = BRACKET_W * q.w;
  if (!q.S.c->soundings.empty() && fin(q.cz))
  {
    const double win = std::min(std::max(0.5 * q.w, SND_ALONG * q.mSnd), SND_WIN * q.w);
    const double tol = std::max(ZOC_A + ZOC_B * std::max(q.cz, 0.0),
                                SND_CONSIST_RELIEF * std::max(fin(q.relief) ? q.relief : 0.0, 0.0));
    h.nCentre = countSndInWindow({q.S, q.p, nv, q.t, win, tol, q.cz});
  }
  if (!q.S.c->contourSegs.empty() && fin(q.cz))
  {
    const Box box = bracketBox(q.p, nv, hs);
    LevelFirst left, right;
    firstBySide({q.S, bracketCandidates(q.S, box), box, q.p, nv, hs, q.cz}, left, right);
    const Bracket br = matchBrackets(left, right);
    h.level = br.level;
    h.brIds = br.ids;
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

using ContourKey = std::tuple<std::int64_t, std::int64_t, std::int64_t>;
using SegAdj = std::map<ContourKey, std::vector<std::size_t>>;
using EdgeAdj = std::map<ContourKey, std::vector<std::pair<ContourKey, std::size_t>>>;

struct ContourGraph
{
  std::vector<std::pair<ContourKey, ContourKey>> keys;
  SegAdj adj;
  std::vector<std::size_t> valid;
};

[[nodiscard]] ContourKey contourKey(double lev, double x, double y)
{
  return {std::llround(lev * 1e6), std::llround(x * 100.0), std::llround(y * 100.0)};
}

[[nodiscard]] ContourGraph buildContourGraph(const ChartSources &c)
{
  ContourGraph gr;
  gr.keys.resize(c.contourSegs.size());
  for (std::size_t e = 0; e < c.contourSegs.size(); ++e)
  {
    const auto &s = c.contourSegs[e];
    const ContourKey ka = contourKey(c.contourLevel[e], s[0], s[1]);
    const ContourKey kb = contourKey(c.contourLevel[e], s[2], s[3]);
    gr.keys[e] = {ka, kb};
    if (ka == kb || std::hypot(s[2] - s[0], s[3] - s[1]) <= 1e-9)
      continue;
    gr.valid.push_back(e);
    gr.adj[ka].push_back(e);
    gr.adj[kb].push_back(e);
  }
  return gr;
}

void collectComponent(std::size_t e0, ContourGraph &gr, std::vector<char> &seen, std::vector<std::size_t> &eset)
{
  std::vector<std::size_t> stack{e0};
  seen[e0] = 1;
  while (!stack.empty())
  {
    const std::size_t e = stack.back();
    stack.pop_back();
    eset.push_back(e);
    for (const ContourKey &k : {gr.keys[e].first, gr.keys[e].second})
      for (std::size_t e2 : gr.adj[k])
        if (!seen[e2])
        {
          seen[e2] = 1;
          stack.push_back(e2);
        }
  }
}

[[nodiscard]] bool isClosedRing(const std::vector<std::size_t> &eset, const ContourGraph &gr,
                                std::map<ContourKey, int> &vdeg)
{
  for (std::size_t e : eset)
    ++vdeg[gr.keys[e].first], ++vdeg[gr.keys[e].second];
  bool closed = eset.size() >= 3;
  for (const auto &kv : vdeg)
    closed = closed && kv.second == 2;
  return closed;
}

// Walks the ring edge by edge; empty when it is not a single closed loop.
[[nodiscard]] std::vector<ContourKey> walkRing(const std::vector<std::size_t> &eset, const ContourGraph &gr,
                                               const ContourKey &start)
{
  EdgeAdj eadj;
  for (std::size_t e : eset)
  {
    eadj[gr.keys[e].first].push_back({gr.keys[e].second, e});
    eadj[gr.keys[e].second].push_back({gr.keys[e].first, e});
  }
  std::set<std::size_t> un(eset.begin(), eset.end());
  ContourKey cur = start;
  std::vector<ContourKey> poly{start};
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
      return {};
  }
  return cur == start && poly.size() >= 4 ? poly : std::vector<ContourKey>{};
}

[[nodiscard]] double lensRatio(const std::vector<P2> &arr)
{
  if (arr.size() < 4)
    return kNaN;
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
  if (!(L > 1e-6 && W > 1e-6))
    return kNaN;
  const double wc = width2At(X, ax, pe, a0 + 0.5 * L);
  const double wl = width2At(X, ax, pe, a0 + LENS_END_FRAC * L);
  const double wr = width2At(X, ax, pe, a1 - LENS_END_FRAC * L);
  return (fin(wc) && fin(wl) && fin(wr) && wc > 1e-9) ? std::min(wl, wr) / wc : kNaN;
}

void fillShapeInfo(CompInfo &info, const std::vector<ContourKey> &poly, const std::vector<std::size_t> &eset,
                   const ChartSources &c)
{
  std::vector<P2> arr;
  for (const ContourKey &k : poly)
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
  info.lensRatio = lensRatio(arr);
}

void contourComponents(const ChartSources &c, std::vector<int> &compOf, std::vector<CompInfo> &infos)
{
  ContourGraph gr = buildContourGraph(c);
  compOf.assign(c.contourSegs.size(), -1);
  infos.clear();
  std::vector<char> seen(c.contourSegs.size(), 0);
  int cid = 0;
  for (std::size_t e0 : gr.valid)
  {
    if (seen[e0])
      continue;
    std::vector<std::size_t> eset;
    collectComponent(e0, gr, seen, eset);
    std::map<ContourKey, int> vdeg;
    CompInfo info;
    info.closed = isClosedRing(eset, gr, vdeg);
    info.n = static_cast<int>(eset.size());
    if (info.closed)
    {
      const std::vector<ContourKey> poly = walkRing(eset, gr, vdeg.begin()->first);
      if (!poly.empty())
        fillShapeInfo(info, poly, eset, c);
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

struct ExtendQuery
{
  const Field &z;
  const G &g;
  const Poly &pts;
  const std::vector<double> &widths;
  int side;
  double tolZ;
};

struct OpenWalk
{
  P2 cur, t;
  double w;
};

[[nodiscard]] bool turnToward(OpenWalk &walk, P2 nxt)
{
  const double dvx = nxt[0] - walk.cur[0], dvy = nxt[1] - walk.cur[1];
  const double dn = std::hypot(dvx, dvy);
  if (dn < 1e-9)
    return false;
  walk.t = {(1.0 - OPEN_EXT_TURN) * walk.t[0] + OPEN_EXT_TURN * dvx / dn,
            (1.0 - OPEN_EXT_TURN) * walk.t[1] + OPEN_EXT_TURN * dvy / dn};
  const double tn = std::hypot(walk.t[0], walk.t[1]);
  if (tn <= 1e-9)
    return false;
  walk.t = {walk.t[0] / tn, walk.t[1] / tn};
  return true;
}

[[nodiscard]] bool advanceOpen(const ExtendQuery &q, OpenWalk &walk, std::vector<Section> &out)
{
  P2 nxt{walk.cur[0] + walk.t[0] * q.g.dx, walk.cur[1] + walk.t[1] * q.g.dx};
  if (!q.g.inside(nxt[0], nxt[1]))
    return false;
  Profile e = profileEvidence(q.z, q.g, nxt, walk.t, walk.w);
  if (!fin(e.margin) || !fin(e.cz) || e.margin <= 0.0)
    return false;
  const auto [wn, off] = estimateWidth({q.z, q.g, nxt, walk.t, walk.w, 1e9});
  if (fin(wn) && wn > 0 && std::abs(off) <= 0.75 * walk.w)
  {
    nxt = {nxt[0] - walk.t[1] * off, nxt[1] + walk.t[0] * off};
    walk.w = std::clamp(wn, 2.0 * q.g.dx, 4.0 * walk.w);
    e = profileEvidence(q.z, q.g, nxt, walk.t, walk.w);
    if (!fin(e.margin))
      return false;
  }
  if (!turnToward(walk, nxt))
    return false;
  walk.cur = nxt;
  Section s{walk.cur, walk.w, {}, e};
  s.ev.status = SectionStatus::Insufficient;
  s.ev.marginM = e.margin;
  s.ev.thresholdM = sig(q.tolZ, e.cz);
  s.ev.extended = true;
  s.ev.bracketLevel = kNaN;
  out.push_back(s);
  return true;
}

[[nodiscard]] std::vector<Section> extendOpenEnd(const ExtendQuery &q)
{
  std::vector<Section> out;
  if (q.pts.size() < 2)
    return out;
  const P2 p = q.side == 0 ? q.pts[0] : q.pts.back();
  const P2 qq = q.side == 0 ? q.pts[1] : q.pts[q.pts.size() - 2];
  OpenWalk walk{p, {0.0, 0.0}, std::max(q.side == 0 ? q.widths.front() : q.widths.back(), 2.0 * q.g.dx)};
  const double n0 = std::hypot(p[0] - qq[0], p[1] - qq[1]);
  if (n0 <= 1e-9)
    return out;
  walk.t = {(p[0] - qq[0]) / n0, (p[1] - qq[1]) / n0};
  if (axisEndClosed(q.z, q.g, {p, qq, walk.w}, q.tolZ))
    return out;
  const int maxSteps = static_cast<int>(std::lround(OPEN_EXT_REACH_W * walk.w / q.g.dx));
  for (int step = 0; step < maxSteps; ++step)
    if (!advanceOpen(q, walk, out))
      break;
  return out;
}

// ---------------- sounding-only (P5) ----------------
void planeNormalEquations(const Field &z, const G &g, const std::vector<double> &wgt, double M[3][3], double b[3])
{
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
}

[[nodiscard]] int pivotRow(const double A[3][4], int col)
{
  int piv = col;
  for (int r = col + 1; r < 3; ++r)
    if (std::abs(A[r][col]) > std::abs(A[piv][col]))
      piv = r;
  return piv;
}

// Solve 3x3 by Gaussian elimination with partial pivoting.
[[nodiscard]] bool solve3(const double M[3][3], const double b[3], std::array<double, 3> &coef)
{
  double A[3][4];
  for (int a = 0; a < 3; ++a)
  {
    for (int c2 = 0; c2 < 3; ++c2)
      A[a][c2] = M[a][c2];
    A[a][3] = b[a];
  }
  for (int col = 0; col < 3; ++col)
  {
    const int piv = pivotRow(A, col);
    if (std::abs(A[piv][col]) < 1e-300)
      return false;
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
  return true;
}

void reweightPlane(const Field &z, const G &g, const std::array<double, 3> &coef, std::vector<double> &wgt)
{
  Field resAll(z.size(), kNaN);
  std::vector<double> res;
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
    planeNormalEquations(z, g, wgt, M, b);
    if (!solve3(M, b, coef))
      return have;
    have = true;
    reweightPlane(z, g, coef, wgt);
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

struct SndEnd
{
  P2 p, q;
  double w, tolZ, sSnd;
};

struct SndStep
{
  P2 p, t;
  double wscale, tolZ;
};

[[nodiscard]] bool sndReachesEnd(const Field &resS, const Field &z, const G &g, const SndStep &s)
{
  const int nStep = static_cast<int>(std::lround(CLOSED_END_REACH_W / CLOSED_END_STEP_W));
  for (int k = 1; k <= nStep; ++k)
  {
    const double m = k * CLOSED_END_STEP_W * s.wscale;
    const double xx = s.p[0] + s.t[0] * m, yy = s.p[1] + s.t[1] * m;
    if (!g.inside(xx, yy))
      return false;
    const double an = bilinear(resS, g, xx, yy);
    if (!fin(an))
      return false;
    if (an <= sig(s.tolZ, bilinear(z, g, xx, yy)))
      return true;
  }
  return false;
}

[[nodiscard]] bool sndEndClosed(const Field &resS, const Field &z, const G &g, const SndEnd &e)
{
  const double ex = e.p[0] - e.q[0], ey = e.p[1] - e.q[1];
  const double nt = std::hypot(ex, ey);
  if (nt <= 1e-9)
    return false;
  if (std::min({e.p[0] - g.x0, g.xmax() - e.p[0], e.p[1] - g.y0, g.ymax() - e.p[1]}) <= 1.5 * g.dx)
    return false;
  const double ww = std::max(e.w, 2.0 * g.dx);
  const double wsnd = (fin(e.sSnd) && e.sSnd > 0) ? e.sSnd : 0.0;
  return sndReachesEnd(resS, z, g, {e.p, {ex / nt, ey / nt}, std::max(ww, wsnd), e.tolZ});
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

struct SndAxis
{
  const Field &z;
  const G &g;
  const Src &S;
  double tolZ;
  std::array<double, 3> coef{};
  Field resGrid{}, resS{};
  double mSnd = 0.0;
  Poly rs{};
  std::vector<double> tx{}, ty{}, widths{};
};

[[nodiscard]] bool sndResiduals(SndAxis &A)
{
  std::size_t nf = 0;
  for (double v : A.z)
    nf += fin(v) ? 1 : 0;
  if (nf < 16 || A.S.c->soundings.size() < 2)
    return false;
  if (!fitBackgroundPlane(A.z, A.g, A.coef))
    return false;
  Field den;
  planeResidual(A.z, A.g, A.coef, A.resGrid);
  blurFinite(A.resGrid, A.g.nx, A.g.ny, SND_RIDGE_SIGMA, {A.resS, den});
  A.mSnd = medianNN(A.S.c->soundings);
  if (!fin(A.mSnd) || A.mSnd <= 0)
    A.mSnd = 2.0 * A.g.dx;
  return true;
}

[[nodiscard]] std::vector<P2> anomalousSoundings(const SndAxis &A)
{
  std::vector<P2> pts;
  for (const auto &s : A.S.c->soundings)
  {
    const double r = s[2] - (A.coef[0] + A.coef[1] * s[0] + A.coef[2] * s[1]);
    if (r > ZOC_A + ZOC_B * std::max(s[2], 0.0))
      pts.push_back({s[0], s[1]});
  }
  return pts;
}

[[nodiscard]] P2 clusterMean(const std::vector<P2> &pts, const std::vector<std::size_t> &idx)
{
  P2 m{0, 0};
  for (std::size_t k : idx)
    m[0] += pts[k][0], m[1] += pts[k][1];
  return {m[0] / static_cast<double>(idx.size()), m[1] / static_cast<double>(idx.size())};
}

void projectOnMajor(const std::vector<P2> &pts, std::vector<double> &proj, std::vector<std::size_t> &order)
{
  P2 c{0, 0};
  for (const P2 &p : pts)
    c[0] += p[0], c[1] += p[1];
  c[0] /= static_cast<double>(pts.size()), c[1] /= static_cast<double>(pts.size());
  std::vector<P2> X;
  for (const P2 &p : pts)
    X.push_back({p[0] - c[0], p[1] - c[1]});
  P2 ax, pe;
  principalAxes(X, ax, pe);
  proj.resize(pts.size());
  for (std::size_t k = 0; k < pts.size(); ++k)
    proj[k] = X[k][0] * ax[0] + X[k][1] * ax[1];
  order.resize(pts.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return proj[a] < proj[b]; });
}

[[nodiscard]] Poly clusterSoundings(const std::vector<P2> &pts, double mSnd)
{
  std::vector<double> proj;
  std::vector<std::size_t> order;
  projectOnMajor(pts, proj, order);
  Poly nodes;
  std::vector<std::size_t> cur{order[0]};
  for (std::size_t q = 1; q < order.size(); ++q)
  {
    const std::size_t k = order[q];
    if (proj[k] - proj[cur.back()] <= CLUSTER_SND_FRAC * mSnd)
      cur.push_back(k);
    else
    {
      nodes.push_back(clusterMean(pts, cur));
      cur = {k};
    }
  }
  nodes.push_back(clusterMean(pts, cur));
  return nodes;
}

[[nodiscard]] bool prepareSndAxis(SndAxis &A)
{
  if (!sndResiduals(A))
    return false;
  const std::vector<P2> pts = anomalousSoundings(A);
  if (pts.size() < 2 || static_cast<double>(pts.size()) > SND_ANOM_FRAC * static_cast<double>(A.S.c->soundings.size()))
    return false;
  const Poly nodes = clusterSoundings(pts, A.mSnd);
  if (nodes.size() < 2)
    return false;
  const std::vector<double> cum = cumLen(nodes);
  const double total = cum.back();
  if (total < MIN_AXIS_LEN_DX * A.g.dx)
    return false;
  const int nseg = std::max(2, static_cast<int>(std::ceil(total / (DX_FRAC * A.g.dx))) + 1);
  A.rs = smoothPolyline(resampleN(nodes, cum, nseg), PATH_SMOOTH);
  return true;
}

struct RecenterCtx
{
  const Field &z;
  const G &g;
  const Field &resS;
  double stepO, searchM, tolZ;
};

[[nodiscard]] std::vector<double> normalProfile(const RecenterCtx &c, P2 p, P2 nv)
{
  const int no = static_cast<int>(std::ceil(c.searchM / c.stepO));
  std::vector<double> vals(static_cast<std::size_t>(2 * no + 1));
  for (int o = -no; o <= no; ++o)
    vals[static_cast<std::size_t>(o + no)] =
        bilinear(c.resS, c.g, p[0] + nv[0] * o * c.stepO, p[1] + nv[1] * o * c.stepO, -1e9);
  return vals;
}

[[nodiscard]] double minValue(const std::vector<double> &vals, std::size_t lo, std::size_t hi)
{
  double mn = kInf;
  for (std::size_t q = lo; q < hi; ++q)
    mn = std::min(mn, vals[q]);
  return mn;
}

[[nodiscard]] double refinePeak(const std::vector<double> &vals, std::size_t imax, double off, double stepO)
{
  const double y0v = vals[imax - 1], y1v = vals[imax], y2v = vals[imax + 1];
  const double dd = y0v - 2.0 * y1v + y2v;
  return std::abs(dd) > 1e-12 ? off + 0.5 * (y0v - y2v) / dd * stepO : off;
}

[[nodiscard]] double peakOffset(const std::vector<double> &vals, int no, double stepO, double Th)
{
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
  if (nanHit || vals[imax] <= Th || imax == 0 || imax >= vals.size() - 1)
    return kNaN;
  if (!(fin(vals[imax - 1]) && fin(vals[imax + 1])))
    return kNaN;
  if (vals[imax] < vals[imax - 1] || vals[imax] < vals[imax + 1])
    return kNaN;
  const double lmin = minValue(vals, 0, imax), rmin = minValue(vals, imax + 1, vals.size());
  if (std::max(vals[imax] - lmin, vals[imax] - rmin) <= 2.0 * Th)
    return kNaN;
  return refinePeak(vals, imax, (static_cast<double>(imax) - no) * stepO, stepO);
}

void recenterSndAxis(SndAxis &A)
{
  const double searchM = std::max(1.5 * A.mSnd, 3.0 * A.g.dx);
  const double stepO = std::max(0.5 * A.g.dx, 1.0);
  const RecenterCtx ctx{A.z, A.g, A.resS, stepO, searchM, A.tolZ};
  const int no = static_cast<int>(std::ceil(searchM / stepO));
  for (int it = 0; it < SND_RECENTER_ITERS; ++it)
  {
    estimateTangents(A.rs, A.tx, A.ty);
    Poly nrs = A.rs;
    for (std::size_t k = 0; k < A.rs.size(); ++k)
    {
      const P2 nv{-A.ty[k], A.tx[k]};
      const double Th = sig(A.tolZ, bilinear(A.z, A.g, A.rs[k][0], A.rs[k][1]));
      const double off = peakOffset(normalProfile(ctx, A.rs[k], nv), no, stepO, Th);
      if (fin(off))
        nrs[k] = {A.rs[k][0] + nv[0] * off, A.rs[k][1] + nv[1] * off};
    }
    A.rs = smoothPolyline(nrs, PATH_SMOOTH);
  }
}

struct OffVal
{
  std::vector<double> offs, vals;
  bool any = false;
};

struct WidthCtx
{
  const Field &z;
  const Field &resGrid;
  const G &g;
  double stepO, wSpan, wSnd0, tolZ;
};

[[nodiscard]] OffVal sampleOffsets(const WidthCtx &c, P2 p, P2 nv)
{
  const int no = static_cast<int>(std::ceil(std::max(c.wSpan, 4.0 * c.g.dx) / c.stepO));
  OffVal s;
  for (int o = -no; o <= no; ++o)
  {
    s.offs.push_back(o * c.stepO);
    s.vals.push_back(bilinear(c.resGrid, c.g, p[0] + nv[0] * o * c.stepO, p[1] + nv[1] * o * c.stepO));
    s.any = s.any || fin(s.vals.back());
  }
  return s;
}

[[nodiscard]] double peakNearCentre(const OffVal &s, const G &g)
{
  double peak = -kInf;
  bool cAny = false;
  for (std::size_t q = 0; q < s.vals.size(); ++q)
    if (std::abs(s.offs[q]) <= std::max(g.dx, 1.0) && fin(s.vals[q]))
      peak = std::max(peak, s.vals[q]), cAny = true;
  if (!cAny)
    for (double v : s.vals)
      if (fin(v))
        peak = std::max(peak, v);
  return peak;
}

[[nodiscard]] double sideDrop(const std::vector<double> &vals, std::size_t lo, std::size_t hi, double peak)
{
  double mn = kInf;
  for (std::size_t q = lo; q < hi; ++q)
    if (fin(vals[q]))
      mn = std::min(mn, vals[q]);
  return fin(mn) ? peak - mn : 0.0;
}

[[nodiscard]] std::size_t indexOfMax(const std::vector<double> &vals)
{
  std::size_t vmax = 0;
  double best = -kInf;
  for (std::size_t q = 0; q < vals.size(); ++q)
    if (fin(vals[q]) && vals[q] > best)
      best = vals[q], vmax = q;
  return vmax;
}

[[nodiscard]] double fallbackWidth(const WidthCtx &c, P2 p, P2 t)
{
  double w = c.wSnd0;
  for (int r = 0; r < 2; ++r)
  {
    const auto [wn, o] = estimateWidth({c.z, c.g, p, t, w, 1e9});
    (void)o;
    if (fin(wn) && wn > 0)
      w = std::clamp(wn, 2.0 * c.g.dx, 1.5 * w);
  }
  return w;
}

[[nodiscard]] std::size_t indexNearestZero(const std::vector<double> &offs)
{
  std::size_t i0 = 0;
  for (std::size_t q = 1; q < offs.size(); ++q)
    if (std::abs(offs[q]) < std::abs(offs[i0]))
      i0 = q;
  return i0;
}

constexpr std::size_t kNoIndex = std::numeric_limits<std::size_t>::max();

[[nodiscard]] std::size_t thresholdStart(const OffVal &s, std::size_t i0, double thr)
{
  if (fin(s.vals[i0]) && s.vals[i0] >= thr)
    return i0;
  bool found = false;
  std::size_t bi = 0;
  for (std::size_t q = 0; q < s.vals.size(); ++q)
    if (fin(s.vals[q]) && s.vals[q] >= thr && (!found || std::abs(s.offs[q]) < std::abs(s.offs[bi])))
      bi = q, found = true;
  return found ? bi : kNoIndex;
}

[[nodiscard]] double thresholdWidth(const OffVal &s, std::size_t i0, double thr, const G &g, double wSpan)
{
  const std::size_t start = thresholdStart(s, i0, thr);
  if (start == kNoIndex)
    return kNaN;
  std::size_t l = start, r = start;
  while (l > 0 && fin(s.vals[l - 1]) && s.vals[l - 1] >= thr)
    --l;
  while (r < s.vals.size() - 1 && fin(s.vals[r + 1]) && s.vals[r + 1] >= thr)
    ++r;
  double we = s.offs[r] - s.offs[l];
  if (!fin(we) || we <= 0)
    we = 2.0 * g.dx;
  return std::clamp(we, 2.0 * g.dx, std::max(4.0 * wSpan, 4.0 * g.dx));
}

[[nodiscard]] double widthAtPoint(const WidthCtx &c, P2 p, P2 t)
{
  const OffVal s = sampleOffsets(c, p, {-t[1], t[0]});
  const double Th = sig(c.tolZ, bilinear(c.z, c.g, p[0], p[1]));
  if (!s.any)
    return 2.0 * c.g.dx;
  const double peak = peakNearCentre(s, c.g);
  const std::size_t i0 = indexNearestZero(s.offs);
  const std::size_t vmax = indexOfMax(s.vals);
  const double ldrop = vmax > 0 ? sideDrop(s.vals, 0, vmax, peak) : 0.0;
  const double rdrop = vmax < s.vals.size() - 1 ? sideDrop(s.vals, vmax + 1, s.vals.size(), peak) : 0.0;
  if (!fin(peak) || peak <= Th || std::max(ldrop, rdrop) <= 2.0 * Th)
    return fallbackWidth(c, p, t);
  if (peak <= 0.0)
    return 2.0 * c.g.dx;
  const double we = thresholdWidth(s, i0, W_BED_WIDTH_FRAC * peak, c.g, c.wSpan);
  return fin(we) ? we : 2.0 * c.g.dx;
}

void measureSndWidths(SndAxis &A)
{
  estimateTangents(A.rs, A.tx, A.ty);
  const WidthCtx c{A.z,
                   A.resGrid,
                   A.g,
                   std::max(0.5 * A.g.dx, 1.0),
                   std::max(2.0 * A.mSnd, 6.0 * A.g.dx),
                   std::clamp(2.0 * A.mSnd, 2.0 * A.g.dx, 1e9),
                   A.tolZ};
  A.widths.assign(A.rs.size(), 0.0);
  for (std::size_t k = 0; k < A.rs.size(); ++k)
    A.widths[k] = widthAtPoint(c, A.rs[k], {A.tx[k], A.ty[k]});
  if (A.widths.size() < 3)
    return;
  std::vector<double> ws = A.widths;
  for (std::size_t k = 1; k + 1 < A.widths.size(); ++k)
    ws[k] = medianOf({A.widths[k - 1], A.widths[k], A.widths[k + 1]});
  A.widths = ws;
}

[[nodiscard]] SectionEvidence sndEvidenceAt(const SndAxis &A, std::size_t k)
{
  const Profile pr = profileEvidence(A.z, A.g, A.rs[k], {A.tx[k], A.ty[k]}, A.widths[k]);
  const double cz = fin(pr.cz) ? pr.cz : bilinear(A.z, A.g, A.rs[k][0], A.rs[k][1]);
  const double anom = bilinear(A.resS, A.g, A.rs[k][0], A.rs[k][1]);
  const double T = sig(A.tolZ, cz);
  SectionEvidence ev;
  ev.centerZ = cz, ev.leftZ = pr.lz, ev.rightZ = pr.rz, ev.reliefM = pr.relief, ev.thresholdM = T;
  ev.bracketLevel = kNaN;
  if (fin(pr.margin) && fin(cz))
  {
    const SrcHit h = sectionSource({A.S, A.rs[k], {A.tx[k], A.ty[k]}, A.widths[k], cz, pr.relief, A.mSnd});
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
  return ev;
}

[[nodiscard]] bool soundingOnlyAxis(const Field &z, const G &g, const Src &S, double tolZ, Candidate &out)
{
  SndAxis A{z, g, S, tolZ};
  if (!prepareSndAxis(A))
    return false;
  recenterSndAxis(A);
  measureSndWidths(A);
  out.rs = A.rs;
  out.w = A.widths;
  out.ev.clear();
  for (std::size_t k = 0; k < A.rs.size(); ++k)
    out.ev.push_back(sndEvidenceAt(A, k));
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

struct DetectCtx
{
  const G &g;
  const Field &z;
  const Ridge &rr;
  const Src &S;
  const std::vector<int> &compOf;
  const std::vector<CompInfo> &comps;
  double wmax, tolZ, sSnd, bridgeLen;
  bool anyClosedComp;
};

[[nodiscard]] bool pathPolyline(const std::vector<Pix> &path, const G &g, Poly &rs)
{
  Poly arr;
  for (const Pix &p : path)
    arr.push_back({g.x0 + p.second * g.dx, g.y0 + p.first * g.dx});
  if (arr.size() < 2 || cumLen(arr).back() < MIN_AXIS_LEN_DX * g.dx)
    return false;
  rs = resamplePolyline(arr, DX_FRAC * g.dx);
  if (rs.size() < 2)
    return false;
  Poly kept{rs[0]};
  for (std::size_t k = 1; k < rs.size(); ++k)
    if (std::hypot(rs[k][0] - rs[k - 1][0], rs[k][1] - rs[k - 1][1]) > 1e-6)
      kept.push_back(rs[k]);
  rs = smoothPolyline(kept, PATH_SMOOTH);
  return rs.size() >= 2;
}

struct PathGeom
{
  const Poly &rs;
  const std::vector<double> &tx, &ty, &widths;
};

void shiftByWidths(const DetectCtx &C, Poly &rs, std::vector<double> &widths, std::vector<double> &tx,
                   std::vector<double> &ty)
{
  estimateTangents(rs, tx, ty);
  const std::size_t n = rs.size();
  widths.assign(n, 0.0);
  Poly shifted = rs;
  for (std::size_t k = 0; k < n; ++k)
  {
    const int ii = static_cast<int>(std::lround((rs[k][0] - C.g.x0) / C.g.dx));
    const int jj = static_cast<int>(std::lround((rs[k][1] - C.g.y0) / C.g.dx));
    const bool ok = ii >= 0 && ii < C.g.nx && jj >= 0 && jj < C.g.ny;
    const double sig0 = ok ? C.rr.smap[static_cast<std::size_t>(jj) * C.g.nx + ii] : 2.0 * C.g.dx;
    const auto [w, off] = estimateWidth({C.z, C.g, rs[k], {tx[k], ty[k]}, 2.0 * sig0, C.wmax});
    widths[k] = w;
    shifted[k] = {rs[k][0] - ty[k] * off, rs[k][1] + tx[k] * off};
  }
  rs = smoothPolyline(shifted, PATH_SMOOTH);
  estimateTangents(rs, tx, ty);
}

void fillPathEvidence(const DetectCtx &C, const PathGeom &pg, std::vector<SectionEvidence> &evid)
{
  evid.assign(pg.rs.size(), {});
  for (std::size_t k = 0; k < pg.rs.size(); ++k)
  {
    const Profile pr = profileEvidence(C.z, C.g, pg.rs[k], {pg.tx[k], pg.ty[k]}, pg.widths[k]);
    const double T = sig(C.tolZ, pr.cz);
    SrcHit h;
    if (fin(pr.margin))
      h = sectionSource({C.S, pg.rs[k], {pg.tx[k], pg.ty[k]}, pg.widths[k], pr.cz, pr.relief, C.sSnd});
    classify(evid[k], pr, h, T);
    if (h.brIds[0] >= 0 && !C.compOf.empty())
      evid[k].bracketComp = {C.compOf[static_cast<std::size_t>(h.brIds[0])],
                             C.compOf[static_cast<std::size_t>(h.brIds[1])]};
  }
}

[[nodiscard]] bool supportedOnBothSides(const std::vector<SectionEvidence> &evid, int q0, int q1)
{
  if (q0 == 0 || q1 + 1 >= static_cast<int>(evid.size()))
    return false;
  return evid[static_cast<std::size_t>(q0 - 1)].status == SectionStatus::Supported &&
         evid[static_cast<std::size_t>(q1 + 1)].status == SectionStatus::Supported;
}

[[nodiscard]] double runLength(const Poly &rs, int q0, int q1)
{
  double glen = 0.0;
  for (int q = q0 - 1; q <= q1; ++q)
    glen += std::hypot(rs[static_cast<std::size_t>(q + 1)][0] - rs[static_cast<std::size_t>(q)][0],
                       rs[static_cast<std::size_t>(q + 1)][1] - rs[static_cast<std::size_t>(q)][1]);
  return glen;
}

// Bridging: short unconstrained runs with significant margin between supported sections.
void bridgeUnconstrained(const Poly &rs, double bridgeLen, std::vector<SectionEvidence> &evid)
{
  const int nn = static_cast<int>(rs.size());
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
    if (!supportedOnBothSides(evid, q0, q1) || runLength(rs, q0, q1) > bridgeLen)
      continue;
    for (int q = q0; q <= q1; ++q)
    {
      evid[static_cast<std::size_t>(q)].status = SectionStatus::Supported;
      evid[static_cast<std::size_t>(q)].bridged = true;
    }
  }
}

[[nodiscard]] std::vector<char> supportedMask(const std::vector<SectionEvidence> &evid, bool &anySup)
{
  std::vector<char> sup(evid.size());
  anySup = false;
  for (std::size_t k = 0; k < evid.size(); ++k)
  {
    sup[k] = evid[k].status == SectionStatus::Supported ? 1 : 0;
    anySup = anySup || sup[k];
  }
  return sup;
}

[[nodiscard]] std::vector<double> segmentLengths(const Poly &rs)
{
  std::vector<double> seglen(rs.size() - 1);
  for (std::size_t k = 0; k + 1 < rs.size(); ++k)
    seglen[k] = std::hypot(rs[k + 1][0] - rs[k][0], rs[k + 1][1] - rs[k][1]);
  return seglen;
}

[[nodiscard]] bool bothEndsClosed(const DetectCtx &C, const Poly &rs, const std::vector<double> &widths,
                                  const std::vector<char> &sup)
{
  const std::size_t n = rs.size();
  std::size_t s0 = 0, s1 = n - 1;
  while (!sup[s0])
    ++s0;
  while (!sup[s1])
    --s1;
  const std::size_t q0 = s0 + 1 < n ? s0 + 1 : (s0 > 0 ? s0 - 1 : 0);
  const std::size_t q1 = s1 >= 1 ? s1 - 1 : std::min(n - 1, s1 + 1);
  return axisEndClosed(C.z, C.g, {rs[s0], rs[q0], widths[s0]}, C.tolZ) &&
         axisEndClosed(C.z, C.g, {rs[s1], rs[q1], widths[s1]}, C.tolZ);
}

struct RunStats
{
  double relMed, zMed;
};

[[nodiscard]] RunStats runStats(const std::vector<SectionEvidence> &evid, int ra, int rb)
{
  std::vector<double> rel, zall;
  for (int k = ra; k <= rb; ++k)
  {
    if (fin(evid[static_cast<std::size_t>(k)].reliefM))
      rel.push_back(evid[static_cast<std::size_t>(k)].reliefM);
    if (fin(evid[static_cast<std::size_t>(k)].centerZ))
      zall.push_back(evid[static_cast<std::size_t>(k)].centerZ);
  }
  return {rel.empty() ? 0.0 : std::abs(medianOf(rel)), zall.empty() ? kNaN : medianOf(zall)};
}

struct RunCtx
{
  const std::vector<SectionEvidence> &evid;
  const std::vector<double> &seglen;
  int ra, rb;
  double relMed, zMed;
};

[[nodiscard]] std::pair<int, int> longestRun(const std::vector<std::pair<int, int>> &runs)
{
  auto best = runs[0];
  for (const auto &r : runs)
    if (r.second - r.first > best.second - best.first)
      best = r;
  return best;
}

[[nodiscard]] bool humpRejected(const RunCtx &rc)
{
  const int nrun = rc.rb - rc.ra + 1;
  if (nrun < 4 || !(rc.relMed > 1e-9))
    return false;
  const int aa = std::max(1, nrun / 4);
  const int bb = std::min(nrun - 1, std::max(aa + 1, nrun - aa));
  std::vector<double> zrun;
  for (int k = rc.ra; k <= rc.rb; ++k)
    zrun.push_back(rc.evid[static_cast<std::size_t>(k)].centerZ);
  if (!(bb > aa) || !std::all_of(zrun.begin(), zrun.end(), [](double v) { return fin(v); }))
    return false;
  const double za = medianOf(std::vector<double>(zrun.begin(), zrun.begin() + aa));
  const double zm = medianOf(std::vector<double>(zrun.begin() + aa, zrun.begin() + bb));
  const double zb = medianOf(std::vector<double>(zrun.begin() + (nrun - aa), zrun.end()));
  return zm - std::max(za, zb) > HUMP_FRAC * rc.relMed;
}

[[nodiscard]] bool isPlateau(const SectionEvidence &e, double zMed, double tolPl)
{
  if (!(fin(e.centerZ) && fin(e.leftZ) && fin(e.rightZ) && fin(e.marginM)))
    return false;
  const double mx = std::max(e.leftZ, e.rightZ);
  return e.centerZ >= 0.85 * zMed && e.marginM <= 0.0 && std::abs(mx - e.centerZ) <= tolPl;
}

[[nodiscard]] bool plateauRejected(const RunCtx &rc)
{
  if (!fin(rc.zMed) || rc.rb - rc.ra + 1 < 2)
    return false;
  double runLen = 0.0;
  for (int k = rc.ra; k < rc.rb; ++k)
    runLen += rc.seglen[static_cast<std::size_t>(k)];
  const double tolPl = std::max(0.05 * rc.relMed, 1e-9);
  double plL = 0.0, plR = 0.0;
  for (int j = rc.ra - 1; j >= 0 && isPlateau(rc.evid[static_cast<std::size_t>(j)], rc.zMed, tolPl); --j)
    plL += rc.seglen[static_cast<std::size_t>(j)];
  for (int j = rc.rb + 1;
       j < static_cast<int>(rc.evid.size()) && isPlateau(rc.evid[static_cast<std::size_t>(j)], rc.zMed, tolPl); ++j)
    plR += rc.seglen[static_cast<std::size_t>(j - 1)];
  return std::max(plL, plR) >= PLATEAU_FRAC * runLen && runLen > 0;
}

[[nodiscard]] bool gapIsReturn(const std::vector<SectionEvidence> &evid, int b0, int a1, std::vector<double> &gapZ)
{
  for (int q = b0 + 1; q < a1; ++q)
  {
    const SectionEvidence &e = evid[static_cast<std::size_t>(q)];
    const double lim = GAP_SIG_FRAC * std::max(e.thresholdM, 0.0);
    if (!fin(e.marginM) || !fin(e.centerZ) || !fin(e.reliefM))
      return false;
    if (!(e.marginM <= 0.0 || (e.marginM <= lim && std::abs(e.reliefM) <= lim)))
      return false;
    gapZ.push_back(e.centerZ);
  }
  return true;
}

void appendPeakRelief(const std::vector<SectionEvidence> &evid, int lo, int hi, std::vector<double> &peaks,
                      std::vector<double> &rels)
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

[[nodiscard]] bool closedChainRejected(const std::vector<std::pair<int, int>> &runs,
                                       const std::vector<SectionEvidence> &evid)
{
  for (std::size_t r = 0; r + 1 < runs.size(); ++r)
  {
    const auto [a0, b0] = runs[r];
    const auto [a1, b1] = runs[r + 1];
    if (b0 + 1 >= a1)
      continue;
    std::vector<double> gapZ;
    if (!gapIsReturn(evid, b0, a1, gapZ))
      continue;
    std::vector<double> peaks, rels;
    appendPeakRelief(evid, a0, b0, peaks, rels);
    appendPeakRelief(evid, a1, b1, peaks, rels);
    if (peaks.size() == 2 && !rels.empty())
    {
      const double gz = medianOf(gapZ), relG = medianOf(rels);
      if (std::min(peaks[0], peaks[1]) - gz >= HUMP_FRAC * std::max(relG, 1e-9))
        return true;
    }
  }
  return false;
}

struct BracketSummary
{
  bool any = false, allCompact = true, allClosed = true;
};

[[nodiscard]] BracketSummary summarizeBrackets(const std::vector<char> &sup, const std::vector<SectionEvidence> &evid,
                                               const std::vector<CompInfo> &comps)
{
  BracketSummary bs;
  for (std::size_t k = 0; k < sup.size(); ++k)
  {
    if (!sup[k] || evid[k].bracketComp[0] < 0)
      continue;
    bs.any = true;
    for (int c : evid[k].bracketComp)
    {
      if (c < 0 || c >= static_cast<int>(comps.size()))
      {
        bs.allCompact = bs.allClosed = false;
        break;
      }
      const CompInfo &ci = comps[static_cast<std::size_t>(c)];
      if (!ci.closed)
        bs.allClosed = false;
      if (!ci.closed || ci.p2a >= COMPACT_RATIO)
        bs.allCompact = false;
    }
  }
  return bs;
}

[[nodiscard]] bool allLensShaped(const std::vector<char> &sup, const std::vector<SectionEvidence> &evid,
                                 const std::vector<CompInfo> &comps, bool &seenAny)
{
  std::set<int> seenC;
  for (std::size_t k = 0; k < sup.size(); ++k)
  {
    if (!sup[k] || evid[k].bracketComp[0] < 0)
      continue;
    for (int c : evid[k].bracketComp)
    {
      if (seenC.count(c))
        continue;
      seenC.insert(c);
      if (c < 0 || c >= static_cast<int>(comps.size()))
        return false;
      const double lr = comps[static_cast<std::size_t>(c)].lensRatio;
      if (!fin(lr) || lr >= LENS_SHAPE_MIN)
        return false;
    }
  }
  seenAny = !seenC.empty();
  return true;
}

struct AxisParts
{
  const Field &z;
  const G &g;
  const Poly &rs;
  const std::vector<double> &widths;
  const std::vector<SectionEvidence> &evid;
  double tolZ;
};

[[nodiscard]] ChannelAxis assembleAxis(const AxisParts &p)
{
  const std::vector<Section> e0 = extendOpenEnd({p.z, p.g, p.rs, p.widths, 0, p.tolZ});
  const std::vector<Section> e1 = extendOpenEnd({p.z, p.g, p.rs, p.widths, 1, p.tolZ});
  ChannelAxis axis;
  for (auto it = e0.rbegin(); it != e0.rend(); ++it)
    axis.points.push_back(it->p), axis.widthM.push_back(it->w), axis.evidence.push_back(it->ev);
  for (std::size_t k = 0; k < p.rs.size(); ++k)
    axis.points.push_back(p.rs[k]), axis.widthM.push_back(p.widths[k]), axis.evidence.push_back(p.evid[k]);
  for (const Section &s : e1)
    axis.points.push_back(s.p), axis.widthM.push_back(s.w), axis.evidence.push_back(s.ev);
  return axis;
}

[[nodiscard]] bool contourFreeCharts(const ChartSources &csrc, const std::vector<CompInfo> &comps)
{
  bool contourFree = csrc.soundings.size() >= 2;
  for (const CompInfo &ci : comps)
    contourFree = contourFree && (!ci.closed || ci.n < CLOSED_COMP_SMALL_N);
  return contourFree;
}

[[nodiscard]] Field sndResidual(const DetectCtx &C)
{
  std::array<double, 3> coef{};
  Field resCs = C.z, den;
  if (!fitBackgroundPlane(C.z, C.g, coef))
    return resCs;
  Field resC;
  planeResidual(C.z, C.g, coef, resC);
  blurFinite(resC, C.g.nx, C.g.ny, SND_RIDGE_SIGMA, {resCs, den});
  return resCs;
}

[[nodiscard]] bool sndEndsClosed(const DetectCtx &C, const Candidate &cand, const Field &resCs,
                                 const std::vector<char> &supc, double mwc)
{
  std::size_t s0 = 0, s1 = supc.size() - 1;
  while (!supc[s0])
    ++s0;
  while (!supc[s1])
    --s1;
  const std::size_t q0 = std::min(cand.rs.size() - 1, s0 + 1);
  const std::size_t q1 = s1 >= 1 ? s1 - 1 : 0;
  return sndEndClosed(resCs, C.z, C.g, {cand.rs[s0], cand.rs[q0], mwc, C.tolZ, C.sSnd}) &&
         sndEndClosed(resCs, C.z, C.g, {cand.rs[s1], cand.rs[q1], mwc, C.tolZ, C.sSnd});
}

void maybeReplaceAxes(const DetectCtx &C, const ChartSources &csrc, const Candidate &cand, double mwc,
                      std::vector<ChannelAxis> &axesOut)
{
  bool replaceOk = axesOut.empty();
  if (!replaceOk)
    replaceOk = axisMinContourDist(csrc, cand.rs, C.g.dx) > mwc;
  if (!replaceOk)
    return;
  axesOut.clear();
  ChannelAxis a;
  a.points = cand.rs;
  a.widthM = cand.w;
  a.evidence = cand.ev;
  axesOut.push_back(std::move(a));
}

void soundingOnlyFallback(const DetectCtx &C, const ChartSources &csrc, std::vector<ChannelAxis> &axesOut)
{
  if (!contourFreeCharts(csrc, C.comps))
    return;
  Candidate cand;
  if (!soundingOnlyAxis(C.z, C.g, C.S, C.tolZ, cand))
    return;
  bool anyc = false;
  const std::vector<char> supc = supportedMask(cand.ev, anyc);
  if (!anyc)
    return;
  const double slc = supLen(cand.rs, supc);
  const double mwc = medianSup(cand.w, supc);
  if (slc < MIN_AXIS_LEN_DX * C.g.dx || slc < MIN_ASPECT * std::max(mwc, C.g.dx))
    return;
  const Field resCs = sndResidual(C);
  const double aspC = slc / std::max(mwc, C.g.dx);
  if (!(sndEndsClosed(C, cand, resCs, supc, mwc) && aspC <= CLOSED_PIT_ASPECT_MAX))
    maybeReplaceAxes(C, csrc, cand, mwc, axesOut);
}

struct EndInfo
{
  std::size_t index = 0;
  P2 p{0, 0}, out{0, 0};
  SectionStatus st = SectionStatus::Insufficient;
  double w = 0.0;
  double z = 0.0;
  bool ok = false;
};

[[nodiscard]] bool goodEnd(SectionStatus s) { return s == SectionStatus::Supported || s == SectionStatus::Weak; }

[[nodiscard]] std::size_t supportedEnd(const ChannelAxis &a, int side)
{
  std::size_t at = side == 0 ? 0 : a.points.size() - 1;
  while (!goodEnd(a.evidence[at].status))
  {
    if (side == 0)
    {
      if (++at == a.points.size())
        return at;
    }
    else
    {
      if (at == 0)
        return a.points.size();
      --at;
    }
  }
  return at;
}

[[nodiscard]] P2 endTangent(const ChannelAxis &a, std::size_t at, int side, double dx)
{
  const std::size_t span =
      std::max<std::size_t>(2, static_cast<std::size_t>(std::ceil(a.widthM[at] / std::max(dx, 1e-6))));
  std::size_t inward = at;
  for (std::size_t q = 0; q < span; ++q)
  {
    const std::size_t next = side == 0 ? inward + 1 : (inward > 0 ? inward - 1 : inward);
    if (next >= a.points.size() || next == inward)
      break;
    inward = next;
  }
  const P2 d{a.points[at][0] - a.points[inward][0], a.points[at][1] - a.points[inward][1]};
  const double nr = std::hypot(d[0], d[1]);
  return nr > 1e-9 ? P2{d[0] / nr, d[1] / nr} : P2{0, 0};
}

[[nodiscard]] EndInfo endInfo(const ChannelAxis &a, int side, double dx)
{
  EndInfo e{};
  if (a.points.empty())
    return e;
  const std::size_t at = supportedEnd(a, side);
  if (at == a.points.size())
    return e;
  e.out = endTangent(a, at, side, dx);
  e.ok = std::hypot(e.out[0], e.out[1]) > 1e-9;
  e.index = at;
  e.p = a.points[at];
  e.st = a.evidence[at].status;
  e.w = a.widthM[at];
  e.z = a.evidence[at].centerZ;
  return e;
}

struct Gap
{
  double d = kInf;
  P2 dir{0, 0};
};

struct GapQuery
{
  const EndInfo &ea, &eb;
  const G &g;
  const Src &S;
  double tolZ;
};

struct GapBarrier
{
  const Src &S;
  P2 a, dir;
  double d, halfWidth, shallowLimit;
};

[[nodiscard]] bool crossesGap(const std::array<double, 4> &sg, const GapBarrier &b)
{
  const double vx = sg[2] - sg[0], vy = sg[3] - sg[1];
  const double den = b.dir[0] * vy - b.dir[1] * vx;
  if (!(std::abs(den) > 1e-12))
    return false;
  const double wx = sg[0] - b.a[0], wy = sg[1] - b.a[1];
  const double along = (wx * vy - wy * vx) / den;
  const double frac = (wx * b.dir[1] - wy * b.dir[0]) / den;
  return along > 0.0 && along < b.d && frac >= 0.0 && frac <= 1.0;
}

[[nodiscard]] bool contourBarrier(const GapBarrier &b)
{
  for (std::size_t e = 0; e < b.S.c->contourSegs.size(); ++e)
    if (b.S.c->contourLevel[e] < b.shallowLimit && crossesGap(b.S.c->contourSegs[e], b))
      return true;
  return false;
}

[[nodiscard]] bool soundingBarrier(const GapBarrier &b)
{
  for (const auto &s : b.S.c->soundings)
  {
    const double qx = s[0] - b.a[0], qy = s[1] - b.a[1];
    const double along = qx * b.dir[0] + qy * b.dir[1];
    const double across = std::abs(qx * b.dir[1] - qy * b.dir[0]);
    if (along > 0.0 && along < b.d && across <= b.halfWidth && s[2] < b.shallowLimit)
      return true;
  }
  return false;
}

[[nodiscard]] bool chartedBarrier(const GapQuery &q, const Gap &gap, double wmed)
{
  const double limit = std::min(q.ea.z, q.eb.z) - q.tolZ;
  if (!fin(limit))
    return true;
  const GapBarrier b{q.S, q.ea.p, gap.dir, gap.d, 0.5 * wmed, limit};
  return contourBarrier(b) || soundingBarrier(b);
}

[[nodiscard]] bool gapBridgeable(const GapQuery &q, Gap &gap)
{
  if (!q.ea.ok || !goodEnd(q.ea.st) || !q.eb.ok || !goodEnd(q.eb.st))
    return false;
  const double gx = q.eb.p[0] - q.ea.p[0], gy = q.eb.p[1] - q.ea.p[1];
  gap.d = std::hypot(gx, gy);
  const double wmed = 0.5 * (q.ea.w + q.eb.w);
  if (gap.d <= 1e-6 || gap.d > BRIDGE_GAP_W * std::max(wmed, q.g.dx))
    return false;
  gap.dir = {gx / gap.d, gy / gap.d};
  if (q.ea.out[0] * gap.dir[0] + q.ea.out[1] * gap.dir[1] < BRIDGE_GAP_COS ||
      -(q.eb.out[0] * gap.dir[0] + q.eb.out[1] * gap.dir[1]) < BRIDGE_GAP_COS)
    return false;
  return !chartedBarrier(q, gap, wmed);
}

struct BridgeLink
{
  double d = kInf;
  std::size_t ia = 0, ib = 0;
  std::size_t endA = 0, endB = 0;
  int sa = 0, sb = 0;
  P2 gd{0, 0};
};

[[nodiscard]] bool findBestBridge(const std::vector<ChannelAxis> &axes, const DetectCtx &C, BridgeLink &best)
{
  best = BridgeLink{};
  for (std::size_t ia = 0; ia < axes.size(); ++ia)
    for (std::size_t ib = ia + 1; ib < axes.size(); ++ib)
      for (int sa = 0; sa < 2; ++sa)
      {
        const EndInfo ea = endInfo(axes[ia], sa, C.g.dx);
        for (int sb = 0; sb < 2; ++sb)
        {
          const EndInfo eb = endInfo(axes[ib], sb, C.g.dx);
          Gap gap;
          const GapQuery query{ea, eb, C.g, C.S, C.tolZ};
          if (gapBridgeable(query, gap) && gap.d < best.d)
            best = {gap.d, ia, ib, ea.index, eb.index, sa, sb, gap.dir};
        }
      }
  return fin(best.d);
}

void reverseAxisItems(ChannelAxis &a)
{
  std::reverse(a.points.begin(), a.points.end());
  std::reverse(a.widthM.begin(), a.widthM.end());
  std::reverse(a.evidence.begin(), a.evidence.end());
}

struct MergeCtx
{
  const G &g;
  const Field &z;
  const Src &S;
  double tolZ, sSnd;
};

struct BridgeGeom
{
  P2 pA, pB, gd;
  double wA, wB, d;
};

void appendBridgeSections(ChannelAxis &M, const BridgeGeom &bg, const MergeCtx &mc)
{
  const int nb = std::max(1, static_cast<int>(std::ceil(bg.d / (DX_FRAC * mc.g.dx))) - 1);
  for (int q = 1; q <= nb; ++q)
  {
    const double t = q / static_cast<double>(nb + 1);
    const P2 p{bg.pA[0] + t * (bg.pB[0] - bg.pA[0]), bg.pA[1] + t * (bg.pB[1] - bg.pA[1])};
    const double wq = bg.wA + t * (bg.wB - bg.wA);
    const Profile pr = profileEvidence(mc.z, mc.g, p, bg.gd, wq);
    SrcHit h;
    if (fin(pr.margin))
      h = sectionSource({mc.S, p, bg.gd, wq, pr.cz, pr.relief, mc.sSnd});
    SectionEvidence ev;
    classify(ev, pr, h, sig(mc.tolZ, pr.cz));
    M.points.push_back(p), M.widthM.push_back(wq), M.evidence.push_back(ev);
  }
}

[[nodiscard]] ChannelAxis connectingPiece(const ChannelAxis &a, int side, std::size_t anchor, bool first)
{
  const std::size_t last = a.points.size() - 1;
  const bool suffix = side == 0;
  const std::size_t lo = suffix ? anchor : 0;
  const std::size_t hi = suffix ? last : anchor;
  const bool backwards = first ? side == 0 : side == 1;
  ChannelAxis out;
  for (std::size_t i = lo; i <= hi; ++i)
  {
    out.points.push_back(a.points[i]);
    out.widthM.push_back(a.widthM[i]);
    out.evidence.push_back(a.evidence[i]);
  }
  if (backwards)
    reverseAxisItems(out);
  return out;
}

void mergeAxes(std::vector<ChannelAxis> &axes, const BridgeLink &link, const MergeCtx &mc)
{
  const ChannelAxis A = connectingPiece(axes[link.ia], link.sa, link.endA, true);
  const ChannelAxis B = connectingPiece(axes[link.ib], link.sb, link.endB, false);
  ChannelAxis M = A;
  appendBridgeSections(M, {A.points.back(), B.points.front(), link.gd, A.widthM.back(), B.widthM.front(), link.d}, mc);
  M.points.insert(M.points.end(), B.points.begin(), B.points.end());
  M.widthM.insert(M.widthM.end(), B.widthM.begin(), B.widthM.end());
  M.evidence.insert(M.evidence.end(), B.evidence.begin(), B.evidence.end());
  const std::size_t lo = std::min(link.ia, link.ib), hi = std::max(link.ia, link.ib);
  axes.erase(axes.begin() + static_cast<std::ptrdiff_t>(hi));
  axes.erase(axes.begin() + static_cast<std::ptrdiff_t>(lo));
  axes.insert(axes.begin() + static_cast<std::ptrdiff_t>(lo), std::move(M));
}

// Bridge aligned source-supported fragments when no charted shallow source crosses the gap.
void bridgeGapAxes(const DetectCtx &C, std::vector<ChannelAxis> &axesOut)
{
  if (axesOut.size() < 2)
    return;
  const MergeCtx mc{C.g, C.z, C.S, C.tolZ, C.sSnd};
  BridgeLink link;
  while (axesOut.size() >= 2 && findBestBridge(axesOut, C, link))
    mergeAxes(axesOut, link, mc);
}

struct DetectSetup
{
  G g;
  double wmax = 0.0;
  Ridge rr;
  std::vector<std::vector<Pix>> paths;
  double tolZ = 0.0;
  Src S;
  std::vector<int> compOf;
  std::vector<CompInfo> comps;
  double sSnd = 0.0, bridgeLen = 0.0;
  bool anyClosedComp = false;
};

[[nodiscard]] bool prepareDetect(const AnalysisGrid &grid, const ChartSources &csrc, DetectSetup &D)
{
  D.g = {grid.nx, grid.ny, grid.dx, grid.x0, grid.y0};
  const Field &z = grid.z;
  if (D.g.nx < 3 || D.g.ny < 3 || z.size() != static_cast<std::size_t>(D.g.nx) * D.g.ny)
    return false;
  D.wmax = WIDTH_MAX_GRID * std::min(D.g.nx, D.g.ny) * D.g.dx;
  D.rr = ridgeResponse(z, D.g);
  if (!fin(D.rr.zRng) || D.rr.zRng <= 0 || *std::max_element(D.rr.R.begin(), D.rr.R.end()) <= R_MIN)
    return false;
  const std::vector<char> ridge = nmsRidge(D.rr, D.g);
  const int minLenPx = std::max(4, static_cast<int>(std::lround(MIN_AXIS_LEN_DX * 0.5)));
  D.paths = extractPaths(ridge, D.g, minLenPx);
  if (D.paths.empty())
    return false;
  D.tolZ = Z_MARGIN_FRAC * D.rr.zRng;
  buildSrc(D.S, csrc, D.g.dx);
  contourComponents(csrc, D.compOf, D.comps);
  D.sSnd = csrc.soundings.empty() ? kInf : medianNN(csrc.soundings);
  if (!fin(D.sSnd))
    D.sSnd = 0.0;
  D.bridgeLen = D.sSnd > 0 ? BRIDGE_SND * D.sSnd : 0.0;
  for (const CompInfo &ci : D.comps)
    D.anyClosedComp = D.anyClosedComp || ci.closed;
  return true;
}

struct PathState
{
  Poly rs;
  std::vector<double> tx, ty, widths;
  std::vector<SectionEvidence> evid;
  std::vector<char> sup;
  std::vector<double> seglen;
  std::vector<std::pair<int, int>> runs;
};

[[nodiscard]] bool buildPathState(const DetectCtx &C, const std::vector<Pix> &path, PathState &P)
{
  if (!pathPolyline(path, C.g, P.rs))
    return false;
  shiftByWidths(C, P.rs, P.widths, P.tx, P.ty);
  fillPathEvidence(C, {P.rs, P.tx, P.ty, P.widths}, P.evid);
  bridgeUnconstrained(P.rs, C.bridgeLen, P.evid);
  bool anySup = false;
  P.sup = supportedMask(P.evid, anySup);
  if (!anySup)
    return false;
  P.seglen = segmentLengths(P.rs);
  P.runs = supportedRuns(P.sup);
  return true;
}

[[nodiscard]] bool runRejected(const PathState &P)
{
  if (P.runs.empty())
    return false;
  const auto best = longestRun(P.runs);
  const RunStats st = runStats(P.evid, best.first, best.second);
  const RunCtx rc{P.evid, P.seglen, best.first, best.second, st.relMed, st.zMed};
  return humpRejected(rc) || plateauRejected(rc);
}

[[nodiscard]] double aspectOf(const PathState &P, const G &g)
{
  return supLen(P.rs, P.sup) / std::max(medianSup(P.widths, P.sup), g.dx);
}

[[nodiscard]] bool closedShapeRejected(const DetectCtx &C, const PathState &P)
{
  const auto bothClosed = [&]() { return bothEndsClosed(C, P.rs, P.widths, P.sup); };
  const BracketSummary bs = summarizeBrackets(P.sup, P.evid, C.comps);
  if (bs.any && bs.allCompact)
    return true;
  if (bs.any && bs.allClosed)
  {
    bool seenAny = false;
    if (allLensShaped(P.sup, P.evid, C.comps, seenAny) && seenAny && bothClosed())
      return true;
    if (aspectOf(P, C.g) <= CLOSED_PIT_ASPECT_MAX && bothClosed())
      return true;
  }
  if (C.anyClosedComp)
    return false;
  const std::size_t n = P.rs.size();
  return aspectOf(P, C.g) <= CLOSED_PIT_ASPECT_MAX &&
         axisEndClosed(C.z, C.g, {P.rs[0], P.rs[1], P.widths[0]}, C.tolZ) &&
         axisEndClosed(C.z, C.g, {P.rs[n - 1], P.rs[n - 2], P.widths[n - 1]}, C.tolZ);
}

[[nodiscard]] bool pathRejected(const DetectCtx &C, const PathState &P)
{
  if (runRejected(P) || closedChainRejected(P.runs, P.evid) || closedShapeRejected(C, P))
    return true;
  const double sl = supLen(P.rs, P.sup);
  return sl < MIN_AXIS_LEN_DX * C.g.dx || sl < MIN_ASPECT * std::max(medianSup(P.widths, P.sup), C.g.dx);
}

void processPath(const DetectCtx &C, const std::vector<Pix> &path, std::vector<ChannelAxis> &axesOut)
{
  PathState P;
  if (!buildPathState(C, path, P) || pathRejected(C, P))
    return;
  for (double &w : P.widths)
    if (!(fin(w) && w > 0))
      w = 2.0 * C.g.dx;
  axesOut.push_back(assembleAxis({C.z, C.g, P.rs, P.widths, P.evid, C.tolZ}));
}

} // namespace

std::vector<ChannelAxis> detectChannelAxes(const AnalysisGrid &grid, const ChartSources &csrc)
{
  DetectSetup D;
  if (!prepareDetect(grid, csrc, D))
    return {};
  const DetectCtx C{D.g, grid.z, D.rr, D.S, D.compOf, D.comps, D.wmax, D.tolZ, D.sSnd, D.bridgeLen, D.anyClosedComp};
  std::vector<ChannelAxis> axesOut;
  for (const std::vector<Pix> &path : D.paths)
    processPath(C, path, axesOut);
  // sounding-only contour-free channels (P5)
  soundingOnlyFallback(C, csrc, axesOut);

  // source-aware bridging over uncharted gaps
  bridgeGapAxes(C, axesOut);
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
using Partners = std::vector<std::array<long, 2>>; // linked (piece * 2 + side) per end

void linkPartners(const std::vector<SeamLink> &links, Partners &partner)
{
  for (const SeamLink &l : links)
  {
    std::array<long, 2> &pa = partner[l.a];
    std::array<long, 2> &pb = partner[l.b];
    if (pa[static_cast<std::size_t>(l.sa)] >= 0 || pb[static_cast<std::size_t>(l.sb)] >= 0)
      continue;
    pa[static_cast<std::size_t>(l.sa)] = static_cast<long>(l.b * 2) + l.sb;
    pb[static_cast<std::size_t>(l.sb)] = static_cast<long>(l.a * 2) + l.sa;
  }
}

// Walk back from `first` to a chain end (or around a ring back to `first`); returns (head, free side).
[[nodiscard]] std::pair<std::size_t, int> chainHead(std::size_t first, const Partners &partner)
{
  std::size_t head = first;
  int headFree = 0;
  for (std::size_t steps = 0; steps < partner.size(); ++steps)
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
  return {head, headFree};
}

[[nodiscard]] ChannelAxis walkChain(std::size_t head, int headFree, std::vector<TilePiece> &pieces,
                                    const Partners &partner, std::vector<bool> &used)
{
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
  return chain;
}

std::vector<ChannelAxis> stitchSeamPieces(std::vector<TilePiece> &pieces, double tol)
{
  const std::size_t n = pieces.size();
  Partners partner(n, {-1, -1});
  linkPartners(seamLinks(pieces, tol), partner);
  std::vector<bool> used(n, false);
  std::vector<ChannelAxis> out;
  for (std::size_t first = 0; first < n; ++first)
  {
    if (used[first])
      continue;
    const auto [head, headFree] = chainHead(first, partner);
    out.push_back(walkChain(head, headFree, pieces, partner, used));
  }
  return out;
}

struct Rect
{
  int i0, j0, i1, j1;
};

struct TileJob
{
  int t, tileCells, haloCells, ntx;
};

[[nodiscard]] AnalysisGrid cropGrid(const AnalysisGrid &grid, Rect r)
{
  AnalysisGrid sub;
  sub.nx = r.i1 - r.i0, sub.ny = r.j1 - r.j0, sub.dx = grid.dx;
  sub.x0 = grid.x0 + r.i0 * grid.dx, sub.y0 = grid.y0 + r.j0 * grid.dx;
  sub.z.resize(static_cast<std::size_t>(sub.nx) * sub.ny);
  for (int j = r.j0; j < r.j1; ++j)
    for (int i = r.i0; i < r.i1; ++i)
      sub.z[static_cast<std::size_t>(j - r.j0) * sub.nx + (i - r.i0)] =
          grid.z[static_cast<std::size_t>(j) * grid.nx + i];
  return sub;
}

[[nodiscard]] bool anyFinite(const AnalysisGrid &g)
{
  return std::any_of(g.z.begin(), g.z.end(), [](double v) { return std::isfinite(v); });
}

[[nodiscard]] ChartSources cropSources(const ChartSources &src, const AnalysisGrid &sub)
{
  ChartSources ss;
  const double bx0 = sub.x0, by0 = sub.y0, bx1 = sub.x0 + (sub.nx - 1) * sub.dx, by1 = sub.y0 + (sub.ny - 1) * sub.dx;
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
  return ss;
}

void appendCorePieces(const ChannelAxis &a, int tile, const std::function<bool(const P2 &)> &inCore,
                      std::vector<TilePiece> &out)
{
  TilePiece piece;
  piece.tile = tile;
  const auto flush = [&](bool cutBack)
  {
    piece.cut[1] = cutBack;
    if (piece.axis.points.size() >= 2)
      out.push_back(std::move(piece));
    piece = TilePiece{};
    piece.tile = tile;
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

[[nodiscard]] std::vector<TilePiece> detectTile(const AnalysisGrid &grid, const ChartSources &src, TileJob job)
{
  const int tx = job.t % job.ntx, ty = job.t / job.ntx;
  const int ci0 = tx * job.tileCells, cj0 = ty * job.tileCells;
  const int ci1 = std::min(grid.nx, ci0 + job.tileCells), cj1 = std::min(grid.ny, cj0 + job.tileCells);
  const int i0 = std::max(0, ci0 - job.haloCells), j0 = std::max(0, cj0 - job.haloCells);
  const int i1 = std::min(grid.nx, ci1 + job.haloCells), j1 = std::min(grid.ny, cj1 + job.haloCells);
  const AnalysisGrid sub = cropGrid(grid, {i0, j0, i1, j1});
  std::vector<TilePiece> out;
  if (!anyFinite(sub))
    return out;
  const ChartSources ss = cropSources(src, sub);
  // Core box: half-open, with edges half a cell outside the core's first and last grid nodes, so
  // every grid node (and every axis point, which stays inside the grid) has exactly one owning tile.
  const double cx0 = grid.x0 + (ci0 - 0.5) * grid.dx, cy0 = grid.y0 + (cj0 - 0.5) * grid.dx;
  const double cx1 = grid.x0 + (ci1 - 0.5) * grid.dx, cy1 = grid.y0 + (cj1 - 0.5) * grid.dx;
  const auto inCore = [&](const std::array<double, 2> &p)
  { return p[0] >= cx0 && p[0] < cx1 && p[1] >= cy0 && p[1] < cy1; };
  for (const ChannelAxis &a : detectChannelAxes(sub, ss))
    appendCorePieces(a, job.t, inCore, out);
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
      perTile[static_cast<std::size_t>(t)] = detectTile(grid, src, {t, tileCells, haloCells, ntx});
  };
  // Peak RSS, not CPU, bounds the tiled detector: a 320-core + 96-halo tile is ~512 x 512 cells and
  // the detector holds ~20 full-tile double fields, so each worker costs tens of MB. #241 measured
  // 312 MB peak at 8 workers; kMaxTileWorkers keeps the whole-chart run inside the 160 MB target.
  // The output does not depend on the worker count: tiles are appended in tile order.
  constexpr int kMaxTileWorkers = 3;
  const int autoThreads = static_cast<int>(
      std::max(1u, std::min(static_cast<unsigned>(kMaxTileWorkers), std::thread::hardware_concurrency())));
  const int nth = std::min(threads > 0 ? threads : autoThreads, ntiles);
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
