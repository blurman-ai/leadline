// Clean-room Clough-Tocher C1 cubic macroelement contour extractor over a leadline TIN.
// Public references:
//   - R. W. Clough & J. L. Tocher (1965), "Finite element stiffness matrices for analysis of plates in bending"
//   - G. Farin (1986), "Triangular Bernstein-Bezier patches", CAGD 3(2):83-127, Section 5
//   - F. N. Fritsch & R. E. Carlson (1980), "Monotone piecewise cubic interpolation", SIAM J. Numer. Anal. 17(2)
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

#include "chart.h"
#include "densify.h"
#include "land_mask.h"
#include "quantizer.h"
#include "validate/strip_bench.h"

namespace
{

struct Vec2
{
  double x = 0.0;
  double y = 0.0;
};

Vec2 operator+(Vec2 a, Vec2 b) { return {a.x + b.x, a.y + b.y}; }
Vec2 operator-(Vec2 a, Vec2 b) { return {a.x - b.x, a.y - b.y}; }
Vec2 operator*(double s, Vec2 a) { return {s * a.x, s * a.y}; }
double dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
double cross(Vec2 a, Vec2 b) { return a.x * b.y - a.y * b.x; }
double norm(Vec2 a) { return std::hypot(a.x, a.y); }

// Cubic Bernstein-Bezier patch on a micro-triangle (v0, v1, v2).
// 10 control ordinates indexed by (i, j, k) with i+j+k = 3:
//   0:300, 1:030, 2:003,
//   3:210, 4:120, 5:021, 6:012, 7:102, 8:201,
//   9:111.
struct CubicPatch
{
  Vec2 v[3];
  double b[10] = {};

  double eval(double u, double v1, double w) const
  {
    const double u2 = u * u, v2 = v1 * v1, w2 = w * w;
    return b[0] * u2 * u + b[1] * v2 * v1 + b[2] * w2 * w +
           3.0 * (b[3] * u2 * v1 + b[4] * u * v2 + b[5] * v2 * w + b[6] * v1 * w2 + b[7] * u * w2 + b[8] * u2 * w) +
           6.0 * b[9] * u * v1 * w;
  }

  // Exact world-space gradient at barycentric (u, v1, w).
  Vec2 grad(double u, double v1, double w) const
  {
    const double du = 3.0 * (b[0] * u * u + 2.0 * b[3] * u * v1 + b[4] * v1 * v1 + b[7] * w * w + 2.0 * b[8] * u * w +
                             2.0 * b[9] * v1 * w);
    const double dv = 3.0 * (b[3] * u * u + 2.0 * b[4] * u * v1 + b[1] * v1 * v1 + 2.0 * b[5] * v1 * w + b[6] * w * w +
                             2.0 * b[9] * u * w);
    const double dw = 3.0 * (b[8] * u * u + 2.0 * b[9] * u * v1 + b[5] * v1 * v1 + 2.0 * b[6] * v1 * w + b[2] * w * w +
                             2.0 * b[7] * u * w);
    // Solve [v0-v2, v1-v2]^T * grad = [du - dw, dv - dw]^T
    const Vec2 e0 = v[0] - v[2];
    const Vec2 e1 = v[1] - v[2];
    const double det = cross(e0, e1);
    if (std::abs(det) < 1e-18)
      return {0.0, 0.0};
    const double r0 = du - dw;
    const double r1 = dv - dw;
    return {(e1.y * r0 - e0.y * r1) / det, (-e1.x * r0 + e0.x * r1) / det};
  }
};

struct CloughTocherTri
{
  CubicPatch micro[3]; // micro[0]=(c,p1,p2), micro[1]=(c,p2,p0), micro[2]=(c,p0,p1)
};

// Build exact C1 Clough-Tocher macroelement on triangle (p0,p1,p2) with values z[3] and gradients g[3].
CloughTocherTri buildCloughTocher(const Vec2 p[3], const double z[3], const Vec2 g[3])
{
  const Vec2 c = (1.0 / 3.0) * (p[0] + p[1] + p[2]);
  // Corner-to-corner edge ordinates: eOrd[i][j] = z[i] + (1/3) g[i] . (p[j] - p[i])
  double eOrd[3][3] = {};
  double cOrd[3] = {}; // corner-to-centroid ordinate b_{p_i -> c}
  for (int i = 0; i < 3; ++i)
  {
    for (int j = 0; j < 3; ++j)
      eOrd[i][j] = z[i] + (1.0 / 3.0) * dot(g[i], p[j] - p[i]);
    cOrd[i] = z[i] + (1.0 / 3.0) * dot(g[i], c - p[i]);
  }

  // For each opposite edge k (between p[i] and p[j], i=(k+1)%3, j=(k+2)%3),
  // compute the interior center ordinate q[k] of micro-triangle (c, p[i], p[j])
  // from the linear cross-boundary normal derivative condition at edge midpoint.
  double q[3] = {};
  for (int k = 0; k < 3; ++k)
  {
    const int i = (k + 1) % 3;
    const int j = (k + 2) % 3;
    const Vec2 edge = p[j] - p[i];
    const double len = norm(edge);
    if (len < 1e-12)
    {
      q[k] = (z[i] + z[j]) * 0.5;
      continue;
    }
    // Unit normal pointing INTO triangle T (toward c / p[k])
    Vec2 n = {-edge.y / len, edge.x / len};
    if (dot(n, c - p[i]) < 0.0)
      n = (-1.0) * n;

    // Express n as barycentric direction (dc, di, dj) in micro-triangle (c, p[i], p[j]):
    // dc*c + di*p[i] + dj*p[j] = n, dc + di + dj = 0
    // => dc*(c - p[j]) + di*(p[i] - p[j]) = n
    const Vec2 u0 = c - p[j];
    const Vec2 u1 = p[i] - p[j];
    const double det = cross(u0, u1);
    if (std::abs(det) < 1e-18)
    {
      q[k] = (cOrd[i] + cOrd[j] + eOrd[i][j] + eOrd[j][i]) * 0.25;
      continue;
    }
    const double dc = cross(n, u1) / det;
    const double di = cross(u0, n) / det;
    const double dj = -(dc + di);

    // Target normal derivative at edge midpoint (0, 1/2, 1/2): linear average of endpoint gradients.
    const double dnMid = 0.5 * dot(g[i] + g[j], n);
    // Directional derivative at (0, 1/2, 1/2) on (c, p[i], p[j]):
    // 3 * [ 0.25*(dc*cOrd[i] + di*z[i] + dj*eOrd[i][j])
    //     + 0.50*(dc*q[k]    + di*eOrd[i][j] + dj*eOrd[j][i])
    //     + 0.25*(dc*cOrd[j] + di*eOrd[j][i] + dj*z[j]) ] = dnMid
    const double known = 0.25 * (dc * cOrd[i] + di * z[i] + dj * eOrd[i][j]) +
                         0.50 * (di * eOrd[i][j] + dj * eOrd[j][i]) +
                         0.25 * (dc * cOrd[j] + di * eOrd[j][i] + dj * z[j]);
    q[k] = (dnMid / 3.0 - known) / (0.50 * dc);
  }

  // Exact internal C1 across split edges (c, p[m]) and at centroid c:
  double r[3] = {};
  for (int m = 0; m < 3; ++m)
  {
    const int k1 = (m + 1) % 3;
    const int k2 = (m + 2) % 3;
    r[m] = (cOrd[m] + q[k1] + q[k2]) / 3.0;
  }
  const double bc = (r[0] + r[1] + r[2]) / 3.0;

  CloughTocherTri out;
  for (int k = 0; k < 3; ++k)
  {
    const int i = (k + 1) % 3;
    const int j = (k + 2) % 3;
    CubicPatch &m = out.micro[k];
    m.v[0] = c;
    m.v[1] = p[i];
    m.v[2] = p[j];
    m.b[0] = bc;          // 300 (c)
    m.b[1] = z[i];        // 030 (p[i])
    m.b[2] = z[j];        // 003 (p[j])
    m.b[3] = r[i];        // 210 (2c + p[i])
    m.b[4] = cOrd[i];     // 120 (c + 2p[i])
    m.b[5] = eOrd[i][j];  // 021 (2p[i] + p[j])
    m.b[6] = eOrd[j][i];  // 012 (p[i] + 2p[j])
    m.b[7] = cOrd[j];     // 102 (c + 2p[j])
    m.b[8] = r[j];        // 201 (2c + p[j])
    m.b[9] = q[k];        // 111 (center of micro)
  }
  return out;
}

bool runSelfTest()
{
  // Test 1: Exact C0 + C1 across shared edge of two asymmetric triangles with arbitrary values & gradients.
  const Vec2 pA[3] = {{0.0, 0.0}, {10.0, 1.0}, {3.0, 8.0}};
  const Vec2 pB[3] = {{10.0, 1.0}, {0.0, 0.0}, {6.0, -7.0}};
  const double zA[3] = {10.3, 25.0, 18.2};
  const double zB[3] = {25.0, 10.3, 30.0};
  const Vec2 gA[3] = {{0.0, 0.0}, {1.2, -0.4}, {-0.5, 0.9}};
  const Vec2 gB[3] = {{1.2, -0.4}, {0.0, 0.0}, {0.8, -1.5}};
  const CloughTocherTri ctA = buildCloughTocher(pA, zA, gA);
  const CloughTocherTri ctB = buildCloughTocher(pB, zB, gB);

  double maxValDiff = 0.0;
  double maxGradDiff = 0.0;
  // Shared edge (pA[0], pA[1]) is micro[2] of A = (cA, pA[0], pA[1]) and micro[2] of B = (cB, pB[0], pB[1])
  for (int s = 1; s < 10; ++s)
  {
    const double t = s / 10.0;
    const double vA = ctA.micro[2].eval(0.0, 1.0 - t, t);
    const double vB = ctB.micro[2].eval(0.0, t, 1.0 - t);
    const Vec2 grA = ctA.micro[2].grad(0.0, 1.0 - t, t);
    const Vec2 grB = ctB.micro[2].grad(0.0, t, 1.0 - t);
    maxValDiff = std::max(maxValDiff, std::abs(vA - vB));
    maxGradDiff = std::max(maxGradDiff, norm(grA - grB));
  }
  // Also check internal split edge (cA, pA[0]) shared by micro[1]=(cA,pA[2],pA[0]) and micro[2]=(cA,pA[0],pA[1])
  for (int s = 1; s < 10; ++s)
  {
    const double t = s / 10.0;
    const double v1 = ctA.micro[1].eval(1.0 - t, 0.0, t);
    const double v2 = ctA.micro[2].eval(1.0 - t, t, 0.0);
    const Vec2 gr1 = ctA.micro[1].grad(1.0 - t, 0.0, t);
    const Vec2 gr2 = ctA.micro[2].grad(1.0 - t, t, 0.0);
    maxValDiff = std::max(maxValDiff, std::abs(v1 - v2));
    maxGradDiff = std::max(maxGradDiff, norm(gr1 - gr2));
  }
  // Test 2: Exact reproduction of quadratic f(x,y) = 1.5 + 0.3x - 0.7y + 0.05x^2 - 0.02xy + 0.04y^2
  auto fQuad = [](Vec2 p) { return 1.5 + 0.3 * p.x - 0.7 * p.y + 0.05 * p.x * p.x - 0.02 * p.x * p.y + 0.04 * p.y * p.y; };
  auto gQuad = [](Vec2 p) -> Vec2 { return {0.3 + 0.1 * p.x - 0.02 * p.y, -0.7 - 0.02 * p.x + 0.08 * p.y}; };
  double zQ[3];
  Vec2 gQ[3];
  for (int i = 0; i < 3; ++i)
  {
    zQ[i] = fQuad(pA[i]);
    gQ[i] = gQuad(pA[i]);
  }
  const CloughTocherTri ctQ = buildCloughTocher(pA, zQ, gQ);
  double maxQuadErr = 0.0;
  for (int k = 0; k < 3; ++k)
  {
    const CubicPatch &m = ctQ.micro[k];
    const Vec2 pt = 0.25 * m.v[0] + 0.35 * m.v[1] + 0.40 * m.v[2];
    maxQuadErr = std::max(maxQuadErr, std::abs(m.eval(0.25, 0.35, 0.40) - fQuad(pt)));
  }
  std::printf("SELFTEST C0_diff=%.3e C1_grad_diff=%.3e quad_err=%.3e\n", maxValDiff, maxGradDiff, maxQuadErr);
  return maxValDiff < 1e-11 && maxGradDiff < 1e-10 && maxQuadErr < 1e-11;
}

// Polish a point on a cubic patch onto the exact isoline p(u,v,w) = level via 2 Newton steps along grad.
Vec2 polishPoint(const CubicPatch &m, double u, double v1, double w, double level)
{
  Vec2 pt = u * m.v[0] + v1 * m.v[1] + w * m.v[2];
  const Vec2 e0 = m.v[0] - m.v[2];
  const Vec2 e1 = m.v[1] - m.v[2];
  const double det = cross(e0, e1);
  if (std::abs(det) < 1e-18)
    return pt;
  for (int it = 0; it < 2; ++it)
  {
    const Vec2 dp = pt - m.v[2];
    const double bu = cross(dp, e1) / det;
    const double bv = cross(e0, dp) / det;
    const double bw = 1.0 - bu - bv;
    if (bu < -0.05 || bv < -0.05 || bw < -0.05)
      break;
    const double val = m.eval(bu, bv, bw) - level;
    const Vec2 gr = m.grad(bu, bv, bw);
    const double g2 = dot(gr, gr);
    if (g2 < 1e-18)
      break;
    const Vec2 step = (-val / g2) * gr;
    // Cap step to stay local inside sub-cell
    if (norm(step) > 0.25 * std::max(norm(e0), norm(e1)))
      break;
    pt = pt + step;
  }
  return pt;
}

void slicePatch(const CubicPatch &m, double level, int subdiv, std::vector<std::pair<Vec2, Vec2>> &segs)
{
  // Quick Bernstein convex-hull reject!
  double mn = m.b[0], mx = m.b[0];
  for (int i = 1; i < 10; ++i)
  {
    mn = std::min(mn, m.b[i]);
    mx = std::max(mx, m.b[i]);
  }
  if (level < mn - 1e-9 || level > mx + 1e-9)
    return;

  // Evaluate on barycentric lattice (i, j) with i >= 0, j >= 0, i + j <= subdiv
  const int stride = subdiv + 1;
  std::vector<double> val(static_cast<std::size_t>(stride * stride), 0.0);
  auto idx = [stride](int i, int j) { return static_cast<std::size_t>(i * stride + j); };
  const double invN = 1.0 / static_cast<double>(subdiv);
  for (int i = 0; i <= subdiv; ++i)
  {
    for (int j = 0; j <= subdiv - i; ++j)
    {
      const double u = i * invN;
      const double v1 = j * invN;
      val[idx(i, j)] = m.eval(u, v1, 1.0 - u - v1) - level;
    }
  }

  auto emitSubTri = [&](int i0, int j0, int i1, int j1, int i2, int j2) {
    const double d[3] = {val[idx(i0, j0)], val[idx(i1, j1)], val[idx(i2, j2)]};
    const double us[3] = {i0 * invN, i1 * invN, i2 * invN};
    const double vs[3] = {j0 * invN, j1 * invN, j2 * invN};
    Vec2 hits[2];
    int nHit = 0;
    for (int e = 0; e < 3; ++e)
    {
      const int a = e;
      const int b = (e + 1) % 3;
      const bool sa = d[a] >= 0.0;
      const bool sb = d[b] >= 0.0;
      if (sa != sb)
      {
        const double t = d[a] / (d[a] - d[b]);
        const double u = us[a] + t * (us[b] - us[a]);
        const double v1 = vs[a] + t * (vs[b] - vs[a]);
        if (nHit < 2)
          hits[nHit++] = polishPoint(m, u, v1, 1.0 - u - v1, level);
      }
    }
    if (nHit == 2 && norm(hits[1] - hits[0]) > 1e-6)
      segs.push_back({hits[0], hits[1]});
  };

  for (int i = 0; i < subdiv; ++i)
  {
    for (int j = 0; j < subdiv - i; ++j)
    {
      emitSubTri(i, j, i + 1, j, i, j + 1);
      if (i + j + 1 < subdiv)
        emitSubTri(i + 1, j, i + 1, j + 1, i, j + 1);
    }
  }
}

double ptSegDist(Vec2 p, Vec2 a, Vec2 b)
{
  const Vec2 ab = b - a;
  const double l2 = dot(ab, ab);
  if (l2 < 1e-18)
    return norm(p - a);
  const double t = std::clamp(dot(p - a, ab) / l2, 0.0, 1.0);
  return norm(p - (a + t * ab));
}

} // namespace

int main(int argc, char **argv)
{
  std::string chartPath = "data-local/inverse/GR4APP12.chart";
  std::string plotOut = "data-local/inverse/shallow197/gr4_h20_ct_c1.plot";
  double holdout = 20.0;
  double cx = 34000.0, cy = 50000.0, halfBox = 800.0;
  int subdiv = 10;
  int gradSmooth = 3;
  double slopeLimit = 2.0; // Fritsch-Carlson edge slope cap (in multiples of secant)
  double crestSpan = 0.0;  // 0..1: pull deep neighbor gradients to flatten shoal crests further
  double ctWeight = 4.0;   // underlying TIN crestTangent weight
  int fairIters = 0;       // H12: bending-stress-weighted biharmonic fairing passes on free vertices
  double fairGain = 4.0;   // H12: stress-weighting multiplier lambda in W_i = 1 + lambda*(kappa_i/kappa_med)^2
  bool selfTestOnly = false;

  for (int i = 1; i < argc; ++i)
  {
    const std::string a = argv[i];
    if (a == "--selftest")
      selfTestOnly = true;
    else if (a == "--chart" && i + 1 < argc)
      chartPath = argv[++i];
    else if (a == "--holdout" && i + 1 < argc)
      holdout = std::stod(argv[++i]);
    else if (a == "--out" && i + 1 < argc)
      plotOut = argv[++i];
    else if (a == "--subdiv" && i + 1 < argc)
      subdiv = std::stoi(argv[++i]);
    else if (a == "--grad-smooth" && i + 1 < argc)
      gradSmooth = std::stoi(argv[++i]);
    else if (a == "--slope-limit" && i + 1 < argc)
      slopeLimit = std::stod(argv[++i]);
    else if (a == "--crest-span" && i + 1 < argc)
      crestSpan = std::stod(argv[++i]);
    else if (a == "--crest-tangent" && i + 1 < argc)
      ctWeight = std::stod(argv[++i]);
    else if (a == "--fair-iters" && i + 1 < argc)
      fairIters = std::stoi(argv[++i]);
    else if (a == "--fair-gain" && i + 1 < argc)
      fairGain = std::stod(argv[++i]);
    else if (a == "--center" && i + 2 < argc)
    {
      cx = std::stod(argv[++i]);
      cy = std::stod(argv[++i]);
    }
  }

  if (!runSelfTest())
  {
    std::fprintf(stderr, "SELFTEST FAILED\n");
    return 1;
  }
  if (selfTestOnly)
    return 0;

  const leadline::SparseChart full = leadline::readChart(chartPath);
  const leadline::HoldoutChart ho = leadline::holdOutLevel(full, holdout);
  const leadline::Quantizer q(ho.chart.scaleX, ho.chart.scaleY, ho.chart.originX, ho.chart.originY);

  // Build economical canonical TIN (U1 + hop-gated H12 IRLS)
  leadline::SurfaceParams params;
  params.scheduler.budget = 4096;
  params.scheduler.maxDepth = 50.0;
  params.scheduler.maxDensityRatio = 5.0;
  params.tension.slopeAdaptiveFc = true;
  params.tension.crestTangent = ctWeight;
  params.tension.shoalContourLiftM = 0.1;
  params.scheduler.profileWarp = true;
  params.tension.profileWarpWeight = 1.0;
  params.tension.tensionScale = 6.0;
  params.tension.anisoGain = 3.0;
  params.tension.stressFairWeight = fairGain;

  const leadline::SurfaceBuild surf = leadline::buildSurface(ho.chart, leadline::surface::SurfaceMethod::Canonical, params);
  const std::size_t nV = surf.input.nodes.size();
  const int origN = surf.originalNodeCount;
  const std::vector<bool> land = leadline::landFaceMask(surf.tin, ho.chart);

  auto toW = [&](const leadline::Point &pt) -> Vec2 { return {q.toWorldX(pt.x), q.toWorldY(pt.y)}; };
  std::vector<Vec2> pos(nV);
  for (std::size_t i = 0; i < nV; ++i)
    pos[i] = toW(surf.input.nodes[i]);
  std::vector<double> z = surf.input.depth;

  // Build water adjacency list
  std::vector<std::vector<int>> adj(nV);
  for (std::size_t f = 0; f < surf.tin.ct.mesh.triangles.size(); ++f)
  {
    if (land[f])
      continue;
    const auto &t = surf.tin.ct.mesh.triangles[f];
    const int vs[3] = {t.a, t.b, t.c};
    for (int e = 0; e < 3; ++e)
    {
      adj[static_cast<std::size_t>(vs[e])].push_back(vs[(e + 1) % 3]);
      adj[static_cast<std::size_t>(vs[e])].push_back(vs[(e + 2) % 3]);
    }
  }
  for (auto &nbrs : adj)
  {
    std::sort(nbrs.begin(), nbrs.end());
    nbrs.erase(std::unique(nbrs.begin(), nbrs.end()), nbrs.end());
  }

  // H12 (Desbrun et al. 1999; Bobenko & Schroder 2005): bending-stress-weighted fairing on free TIN vertices.
  // Measures discrete umbrella/cotan bending stress kappa_i = avg(z_nb) - z_i, weights high-stress vertices
  // by W_i = 1 + fairGain * (kappa_i / kappa_med)^2, and applies damped biharmonic straightening (Taubin-style
  // curvature flow on free vertices only, originals strictly pinned, staying inside [z_nb_min, z_nb_max]).
  if (fairIters > 0)
  {
    std::vector<double> zMinB(nV, -1e18), zMaxB(nV, 1e18);
    // Keep free vertices strictly inside their initial chart bracket (never cross contours)
    std::vector<double> levels;
    for (const auto &c : ho.chart.contours)
      levels.push_back(c.level);
    std::sort(levels.begin(), levels.end());
    levels.erase(std::unique(levels.begin(), levels.end()), levels.end());
    for (std::size_t i = static_cast<std::size_t>(origN); i < nV; ++i)
    {
      for (std::size_t k = 0; k + 1 < levels.size(); ++k)
      {
        if (z[i] >= levels[k] && z[i] <= levels[k + 1])
        {
          zMinB[i] = levels[k] + 1e-4;
          zMaxB[i] = levels[k + 1] - 1e-4;
          break;
        }
      }
    }
    std::vector<double> kappa(nV, 0.0), lkappa(nV, 0.0), absK;
    for (int it = 0; it < fairIters; ++it)
    {
      absK.clear();
      for (std::size_t i = 0; i < nV; ++i)
      {
        if (adj[i].empty())
          continue;
        double sum = 0.0, wSum = 0.0;
        for (int nb : adj[i])
        {
          const double w = 1.0 / std::max(1.0, norm(pos[static_cast<std::size_t>(nb)] - pos[i]));
          sum += w * z[static_cast<std::size_t>(nb)];
          wSum += w;
        }
        kappa[i] = sum / wSum - z[i]; // discrete Laplacian (bending stress)
        if (i >= static_cast<std::size_t>(origN))
          absK.push_back(std::abs(kappa[i]));
      }
      double kMed = 0.05;
      if (!absK.empty())
      {
        std::nth_element(absK.begin(), absK.begin() + absK.size() / 2, absK.end());
        kMed = std::max(1e-3, absK[absK.size() / 2]);
      }
      // Biharmonic step: L(kappa) straightens ripples without shrinking domes/slopes
      for (std::size_t i = static_cast<std::size_t>(origN); i < nV; ++i)
      {
        if (adj[i].empty())
          continue;
        double sum = 0.0, wSum = 0.0;
        for (int nb : adj[i])
        {
          const double w = 1.0 / std::max(1.0, norm(pos[static_cast<std::size_t>(nb)] - pos[i]));
          sum += w * kappa[static_cast<std::size_t>(nb)];
          wSum += w;
        }
        lkappa[i] = sum / wSum - kappa[i];
      }
      for (std::size_t i = static_cast<std::size_t>(origN); i < nV; ++i)
      {
        const double ratio = std::min(5.0, std::abs(kappa[i]) / kMed);
        const double stressW = 1.0 + fairGain * ratio * ratio;
        const double step = std::clamp(0.15 * stressW / (1.0 + 0.5 * stressW), 0.0, 0.25);
        // -L(kappa) = -(L^2 z) minimizes bending energy int (Delta z)^2
        z[i] = std::clamp(z[i] - step * lkappa[i], zMinB[i], zMaxB[i]);
      }
    }
  }

  // Mark constrained original vertices (contours/walls) vs interior soundings
  std::vector<bool> onConstraint(nV, false);
  for (const auto &ce : surf.input.constraints)
  {
    if (ce.u >= 0 && ce.u < origN)
      onConstraint[static_cast<std::size_t>(ce.u)] = true;
    if (ce.v >= 0 && ce.v < origN)
      onConstraint[static_cast<std::size_t>(ce.v)] = true;
  }

  // Identify shoal crests/noses: original interior soundings strictly shallower than the mean of
  // their 1-ring water neighbors (convex shoal feature, positive discrete Laplacian, Wood 1996).
  std::vector<bool> isShoalCrest(nV, false);
  int shoalCrestCount = 0;
  for (int i = 0; i < origN; ++i)
  {
    const auto idx = static_cast<std::size_t>(i);
    if (onConstraint[idx] || surf.input.wallNode[idx] || adj[idx].empty())
      continue;
    double meanNb = 0.0;
    int deeperCnt = 0;
    for (int nb : adj[idx])
    {
      meanNb += z[static_cast<std::size_t>(nb)];
      if (z[static_cast<std::size_t>(nb)] > z[idx] + 0.1)
        ++deeperCnt;
    }
    meanNb /= static_cast<double>(adj[idx].size());
    double minNb = 1e18, maxNb = -1e18;
    for (int nb : adj[idx]) { minNb = std::min(minNb, z[static_cast<std::size_t>(nb)]); maxNb = std::max(maxNb, z[static_cast<std::size_t>(nb)]); }
    if ((z[idx] < meanNb - 0.1 || z[idx] < 0.5 * (minNb + maxNb) - 0.1) && deeperCnt >= 2)
    {
      isShoalCrest[idx] = true;
      ++shoalCrestCount;
    }
  }

  // 1-2. Nielson (1983) Minimum-Norm Network (MNN) global C1 gradients minimizing total cubic
  //      bending energy sum_e int (f_e''(s))^2 ds over all water TIN edges (Math. Comp. 40:253-271).
  //      Eliminates per-triangle S-wiggles while keeping shoal crests pinned at g = (0,0).
  std::vector<Vec2> grad(nV, {0.0, 0.0});
  const int mnnIters = std::max(20, gradSmooth * 4);
  for (int it = 0; it < mnnIters; ++it)
  {
    for (std::size_t i = 0; i < nV; ++i)
    {
      if (isShoalCrest[i] || adj[i].size() < 2)
        continue;
      double a00 = 0.0, a01 = 0.0, a11 = 0.0, b0 = 0.0, b1 = 0.0;
      for (int nb : adj[i])
      {
        const Vec2 d = pos[static_cast<std::size_t>(nb)] - pos[i];
        const double len = norm(d);
        if (len < 1e-6)
          continue;
        const Vec2 u = (1.0 / len) * d;
        const double w = 1.0 / len;
        const double sec = (z[static_cast<std::size_t>(nb)] - z[i]) / len;
        const double rhs = 3.0 * sec - dot(grad[static_cast<std::size_t>(nb)], u);
        a00 += 2.0 * w * u.x * u.x;
        a01 += 2.0 * w * u.x * u.y;
        a11 += 2.0 * w * u.y * u.y;
        b0 += w * rhs * u.x;
        b1 += w * rhs * u.y;
      }
      const double det = a00 * a11 - a01 * a01;
      if (det > 1e-12)
      {
        const Vec2 gNew = {(a11 * b0 - a01 * b1) / det, (-a01 * b0 + a00 * b1) / det};
        grad[i] = 0.5 * grad[i] + 0.5 * gNew; // damped Gauss-Seidel (unconditionally convergent)
      }
    }
  }

  // 3. Fritsch-Carlson monotone slope limiter per vertex so cubic edges stay inside [z_min, z_max]
  if (slopeLimit > 0.0)
  {
    for (std::size_t i = 0; i < nV; ++i)
    {
      if (isShoalCrest[i])
        continue;
      double scale = 1.0;
      for (int nb : adj[i])
      {
        const Vec2 d = pos[static_cast<std::size_t>(nb)] - pos[i];
        const double dz = z[static_cast<std::size_t>(nb)] - z[i];
        const double proj = dot(grad[i], d);
        if (std::abs(dz) < 1e-6)
        {
          if (std::abs(proj) > 0.15)
            scale = std::min(scale, 0.15 / std::abs(proj));
        }
        else if (proj * dz < 0.0)
        {
          scale = std::min(scale, 0.15);
        }
        else if (std::abs(proj) > slopeLimit * std::abs(dz))
        {
          scale = std::min(scale, slopeLimit * std::abs(dz) / std::abs(proj));
        }
      }
      grad[i] = scale * grad[i];
    }
  }

  // 4. Crest-span extension (horizontal tangent length on the Hermite cubic):
  //    For direct downslope neighbors j of a shoal crest i (where g[i] = 0), blend the radial
  //    outward gradient at j toward 3.0 * secant (exact monotone upper bound for g_0 = 0,
  //    producing z(t) = z_0 + (z_1 - z_0)*t^3: flat horizontal crest without overshoot).
  if (crestSpan > 0.0)
  {
    for (std::size_t i = 0; i < nV; ++i)
    {
      if (!isShoalCrest[i])
        continue;
      for (int nb : adj[i])
      {
        const auto j = static_cast<std::size_t>(nb);
        if (isShoalCrest[j] || z[j] <= z[i] + 0.1)
          continue;
        const Vec2 d = pos[j] - pos[i];
        const double len = norm(d);
        if (len < 1e-6)
          continue;
        const Vec2 u = (1.0 / len) * d;
        const double secant = (z[j] - z[i]) / len;
        const double curRad = dot(grad[j], u);
        const double maxMono = 2.95 * secant;
        const double targetRad = curRad + crestSpan * (maxMono - curRad);
        if (targetRad > curRad)
          grad[j] = grad[j] + (targetRad - curRad) * u;
      }
    }
  }

  for (int i = 0; i < origN; ++i)
  {
    if (std::abs(pos[i].x - 33750.0) < 30.0 && std::abs(pos[i].y - 49400.0) < 30.0)
    {
      std::printf("DIAG 19m v=%d pos=(%.1f,%.1f) z=%.2f onC=%d crest=%d grad=(%.4f,%.4f) deg=%zu\n",
                  i, pos[i].x, pos[i].y, z[i], (int)onConstraint[i], (int)isShoalCrest[i], grad[i].x, grad[i].y, adj[i].size());
      for (int nb : adj[i])
        std::printf("  nb=%d orig=%d pos=(%.1f,%.1f) z=%.2f grad=(%.4f,%.4f)\n",
                    nb, nb < origN ? 1 : 0, pos[nb].x, pos[nb].y, z[nb], grad[nb].x, grad[nb].y);
    }
  }
  // 5. Han & Schumaker (1997) iterative vertex-gradient damping so Clough-Tocher control ordinates
  //    never overshoot [zmin(T), zmax(T)] on skinny/obtuse triangles while preserving EXACT C1.
  for (int pass = 0; pass < 6; ++pass)
  {
    std::vector<double> damp(nV, 1.0);
    int badTris = 0;
    for (std::size_t f = 0; f < surf.tin.ct.mesh.triangles.size(); ++f)
    {
      if (land[f])
        continue;
      const auto &t = surf.tin.ct.mesh.triangles[f];
      const Vec2 tp[3] = {pos[t.a], pos[t.b], pos[t.c]};
      const double tz[3] = {z[t.a], z[t.b], z[t.c]};
      const Vec2 tg[3] = {grad[t.a], grad[t.b], grad[t.c]};
      const CloughTocherTri ct = buildCloughTocher(tp, tz, tg);
      const double zmin = std::min({tz[0], tz[1], tz[2]});
      const double zmax = std::max({tz[0], tz[1], tz[2]});
      double bmin = zmin, bmax = zmax;
      for (int k = 0; k < 3; ++k)
      {
        for (int bi = 0; bi < 10; ++bi)
        {
          bmin = std::min(bmin, ct.micro[k].b[bi]);
          bmax = std::max(bmax, ct.micro[k].b[bi]);
        }
      }
      const double over = std::max(zmin - bmin, bmax - zmax);
      if (over > 0.05)
      {
        ++badTris;
        const double span = std::max(0.5, zmax - zmin);
        const double factor = std::clamp(span / (span + 2.0 * over), 0.1, 0.85);
        damp[static_cast<std::size_t>(t.a)] = std::min(damp[static_cast<std::size_t>(t.a)], factor);
        damp[static_cast<std::size_t>(t.b)] = std::min(damp[static_cast<std::size_t>(t.b)], factor);
        damp[static_cast<std::size_t>(t.c)] = std::min(damp[static_cast<std::size_t>(t.c)], factor);
      }
    }
    if (badTris == 0)
      break;
    for (std::size_t i = 0; i < nV; ++i)
      grad[i] = damp[i] * grad[i];
  }

  // Extract C1 Clough-Tocher isobath segments inside the plot window (+margin)
  const double x0 = cx - halfBox, y0 = cy - halfBox, x1 = cx + halfBox, y1 = cy + halfBox;
  std::vector<std::pair<Vec2, Vec2>> reconSegs;
  for (std::size_t f = 0; f < surf.tin.ct.mesh.triangles.size(); ++f)
  {
    if (land[f])
      continue;
    const auto &t = surf.tin.ct.mesh.triangles[f];
    const Vec2 tp[3] = {pos[t.a], pos[t.b], pos[t.c]};
    const double tminX = std::min({tp[0].x, tp[1].x, tp[2].x});
    const double tmaxX = std::max({tp[0].x, tp[1].x, tp[2].x});
    const double tminY = std::min({tp[0].y, tp[1].y, tp[2].y});
    const double tmaxY = std::max({tp[0].y, tp[1].y, tp[2].y});
    if (tmaxX < x0 - 200.0 || tminX > x1 + 200.0 || tmaxY < y0 - 200.0 || tminY > y1 + 200.0)
      continue;
    const double tz[3] = {z[t.a], z[t.b], z[t.c]};
    const Vec2 tg[3] = {grad[t.a], grad[t.b], grad[t.c]};
    const CloughTocherTri ct = buildCloughTocher(tp, tz, tg);
    if (tminX <= 33505.0 && tmaxX >= 33500.0 && tminY <= 50010.0 && tmaxY >= 50000.0)
    {
      double bmin = 1e18, bmax = -1e18;
      for (int k = 0; k < 3; ++k) for (int bi = 0; bi < 10; ++bi) { bmin = std::min(bmin, ct.micro[k].b[bi]); bmax = std::max(bmax, ct.micro[k].b[bi]); }
      const double zmin = std::min({tz[0], tz[1], tz[2]}), zmax = std::max({tz[0], tz[1], tz[2]});
      std::printf("TRI f=%zu z=[%.2f,%.2f,%.2f] bRange=[%.2f,%.2f] overshoot=%.2f p=(%.0f,%.0f)(%.0f,%.0f)(%.0f,%.0f)\n",
                  f, tz[0], tz[1], tz[2], bmin, bmax, std::max(zmin - bmin, bmax - zmax),
                  tp[0].x, tp[0].y, tp[1].x, tp[1].y, tp[2].x, tp[2].y);
    }
    for (int k = 0; k < 3; ++k)
      slicePatch(ct.micro[k], holdout, subdiv, reconSegs);
  }

  // Collect REF segments in window + compute mean/p95 error of RECON midpoints to REF
  std::vector<std::pair<Vec2, Vec2>> refSegs;
  for (const auto &s : ho.referenceSegments)
  {
    const Vec2 a = toW(s.a);
    const Vec2 b = toW(s.b);
    if (std::max(a.x, b.x) < x0 || std::min(a.x, b.x) > x1 || std::max(a.y, b.y) < y0 || std::min(a.y, b.y) > y1)
      continue;
    refSegs.push_back({a, b});
  }

  std::vector<double> dists;
  for (const auto &rs : reconSegs)
  {
    const Vec2 mid = 0.5 * (rs.first + rs.second);
    if (mid.x < x0 || mid.x > x1 || mid.y < y0 || mid.y > y1)
      continue;
    double best = std::numeric_limits<double>::infinity();
    for (const auto &rf : refSegs)
      best = std::min(best, ptSegDist(mid, rf.first, rf.second));
    if (std::isfinite(best))
      dists.push_back(best);
  }
  double meanD = 0.0, p95D = 0.0;
  if (!dists.empty())
  {
    for (double d : dists)
      meanD += d;
    meanD /= static_cast<double>(dists.size());
    std::sort(dists.begin(), dists.end());
    p95D = dists[static_cast<std::size_t>(0.95 * (dists.size() - 1))];
  }

  // Write .plot file compatible with iso_quality
  std::ofstream out(plotOut);
  out << std::fixed << std::setprecision(4);
  out << "META variant=ct_c1 holdout=" << holdout << " recon_mean=" << meanD << " recon_p95=" << p95D
      << " x0=" << x0 << " y0=" << y0 << " x1=" << x1 << " y1=" << y1 << "\n";
  for (const auto &s : refSegs)
    out << "PLAN REF " << s.first.x << " " << s.first.y << " " << s.second.x << " " << s.second.y << "\n";
  // Find bracket levels L1, L2
  double l1 = -1e18, l2 = 1e18;
  for (const auto &c : ho.chart.contours)
  {
    if (c.level < holdout - 1e-6)
      l1 = std::max(l1, c.level);
    if (c.level > holdout + 1e-6)
      l2 = std::min(l2, c.level);
  }
  for (const auto &c : ho.chart.contours)
  {
    const char *tag = (std::abs(c.level - l1) < 1e-6) ? "L1" : ((std::abs(c.level - l2) < 1e-6) ? "L2" : nullptr);
    if (!tag)
      continue;
    for (const auto &s : c.segments)
    {
      const Vec2 a = toW(s.a);
      const Vec2 b = toW(s.b);
      if (std::max(a.x, b.x) < x0 || std::min(a.x, b.x) > x1 || std::max(a.y, b.y) < y0 || std::min(a.y, b.y) > y1)
        continue;
      out << "PLAN " << tag << " " << a.x << " " << a.y << " " << b.x << " " << b.y << "\n";
    }
  }
  for (const auto &s : reconSegs)
  {
    if (std::max(s.first.x, s.second.x) < x0 || std::min(s.first.x, s.second.x) > x1 ||
        std::max(s.first.y, s.second.y) < y0 || std::min(s.first.y, s.second.y) > y1)
      continue;
    out << "PLAN RECON " << s.first.x << " " << s.first.y << " " << s.second.x << " " << s.second.y << "\n";
  }
  for (const auto &snd : ho.chart.soundings)
  {
    const Vec2 w = toW(snd.pos);
    if (w.x >= x0 && w.x <= x1 && w.y >= y0 && w.y <= y1)
      out << "PLAN SND " << w.x << " " << w.y << " " << snd.depth << " 0\n";
  }
  std::printf("CT_C1 shoal_crests=%d recon_segs=%zu box_mean=%.2f box_p95=%.2f out=%s\n", shoalCrestCount,
              reconSegs.size(), meanD, p95D, plotOut.c_str());
  return 0;
}
