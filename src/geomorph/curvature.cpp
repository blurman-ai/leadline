#include "geomorph/curvature.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

#include "interpolate/local_quad.h"

namespace leadline
{

namespace
{

double dist(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return std::sqrt(dx * dx + dy * dy);
}

// Isotropic Gaussian weights (we do not impose direction for curvature).
std::vector<double> isoWeights(const TinField &tin, const std::vector<int> &nodes, Point q, double h)
{
  std::vector<double> w;
  w.reserve(nodes.size());
  for (const int v : nodes)
  {
    const double d = dist(tin.ct.mesh.vertices[static_cast<std::size_t>(v)], q) / h;
    w.push_back(std::exp(-0.5 * d * d));
  }
  return w;
}

// Signed plan-curvature from fit coefficients [a,b,c,d,e,f]; scale (2/h)/g2^1.5>0 doesn't change sign.
double planCurvFromQuad(const std::array<double, 6> &c)
{
  const double b = c[1];
  const double cy = c[2];
  const double g2 = b * b + cy * cy;
  if (g2 <= 0.0) // no gradient → slope/flat, curvature not asserted
  {
    return 0.0;
  }
  return (c[3] * cy * cy - c[4] * b * cy + c[5] * b * b) / std::pow(g2, 1.5);
}

// Signed plan-curvature of face at ONE scale: fit over k-ring neighborhood with Gaussian weights
// of scale h. nullopt when fit is degenerate (few nodes / collinearity) — scale does not vote.
// Context (tin/dcel/af/face/q) comes via caller capture (one geometry frame per point).
using ScaleCurv = std::function<std::optional<double>(int k, double h)>;

ScaleCurv makeScaleCurv(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> seeds{t.a, t.b, t.c};
  return [&tin, &dcel, &af, seeds, q](int k, double h) -> std::optional<double>
  {
    const std::vector<int> nodes = kRingNodes(af, dcel, seeds, k);
    const std::optional<std::array<double, 6>> c = fitLocalQuad(tin, nodes, isoWeights(tin, nodes, q, h), q, h);
    return c ? std::optional<double>(planCurvFromQuad(*c)) : std::nullopt;
  };
}

} // namespace

double planCurvatureAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  const ScaleCurv curv = makeScaleCurv(tin, dcel, af, face, q);
  return curv(af.params.kRing, faceMeanEdge(tin, face)).value_or(0.0);
}

double bankMembershipAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  // Characteristic scale of bank convexity: kc is dimensionless (fit in s=(p−q)/h coordinates),
  // bank has |kc|~1, channel shoulder/slope ~0.1. Scale vote is fuzzy membership to convexity
  // clamp(kc/kKappa0, 0, 1), NOT boolean sign: weak "convexity" of noise sign is not a bank
  // (Fisher-Wood-Cheng 2004 — feature magnitude, not just sign). Calibrated by analytics (test).
  constexpr double kKappa0 = 0.7;
  constexpr int kMaxScale = 3; // k-ring scales 1..3 (Fisher-Wood-Cheng: robustness over range)
  const ScaleCurv curv = makeScaleCurv(tin, dcel, af, face, q);
  const double h0 = faceMeanEdge(tin, face);
  double sum = 0.0; // Σ fuzzy convexity votes across scales
  int scales = 0;   // scales with valid fit
  for (int k = 1; k <= kMaxScale; ++k)
  {
    // larger radius → more smoothing: weight scale grows proportionally to window radius
    const std::optional<double> kc = curv(k, h0 * k);
    if (!kc)
    {
      continue;
    }
    ++scales;
    sum += std::clamp(*kc / kKappa0, 0.0, 1.0);
  }
  return (scales > 0) ? sum / scales : 0.0;
}

} // namespace leadline
