#include "geomorph/feature_coherence.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <queue>

#include "dcel_ops.h"

namespace leadline
{

namespace
{

bool isLinearFeature(BathyFeature f) { return f == BathyFeature::Channel || f == BathyFeature::Ridge; }

// Connected component of same-label faces: list of faces + centroid moments for PCA elongation.
// Adjacency via neighborFace (like label_components): returns -1 across walls and hull boundary,
// component stops there.
struct Component
{
  std::vector<int> faces;
  double sx = 0.0, sy = 0.0, sxx = 0.0, syy = 0.0, sxy = 0.0; // sums of face centroids (grid) for covariance
};

// Accumulate centroid moments of face f into component (for PCA elongation).
void addCentroidMoment(Component &c, const TinField &tin, int f)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const Point &pa = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &pb = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &pc = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  const double cx = static_cast<double>(pa.x + pb.x + pc.x) / 3.0;
  const double cy = static_cast<double>(pa.y + pb.y + pc.y) / 3.0;
  c.sx += cx;
  c.sy += cy;
  c.sxx += cx * cx;
  c.syy += cy * cy;
  c.sxy += cx * cy;
}

Component bfsComponent(int start, const TinField &tin, const Dcel &dcel, const std::vector<BathyFeature> &labels,
                       std::vector<bool> &seen)
{
  Component c;
  const BathyFeature target = labels[static_cast<std::size_t>(start)];
  std::queue<int> q;
  q.push(start);
  seen[static_cast<std::size_t>(start)] = true;
  while (!q.empty())
  {
    const int f = q.front();
    q.pop();
    c.faces.push_back(f);
    addCentroidMoment(c, tin, f);
    for (int i = 0; i < 3; ++i)
    {
      const int nb = neighborFace(dcel, 3 * f + i);
      if (nb >= 0 && !seen[static_cast<std::size_t>(nb)] && labels[static_cast<std::size_t>(nb)] == target)
      {
        seen[static_cast<std::size_t>(nb)] = true;
        q.push(nb);
      }
    }
  }
  return c;
}

// Elongation by PCA of face centroids (rotation-invariant, unlike bbox: diagonal channel not penalized):
// √(λ1/λ2) of covariance eigenvalues. Line → large; blob → ~1.
double elongation(const Component &c)
{
  const double n = static_cast<double>(c.faces.size());
  if (n < 2.0)
  {
    return 1.0;
  }
  const double mx = c.sx / n, my = c.sy / n;
  const double cxx = c.sxx / n - mx * mx, cyy = c.syy / n - my * my, cxy = c.sxy / n - mx * my;
  const double tr = cxx + cyy, det = cxx * cyy - cxy * cxy;
  const double disc = std::sqrt(std::max(0.0, tr * tr / 4.0 - det));
  const double l1 = tr / 2.0 + disc, l2 = tr / 2.0 - disc;
  return l2 > 1e-9 ? std::sqrt(l1 / l2) : 999.0;
}

} // namespace

std::vector<BathyFeature> coherentFeatureLabels(const TinField &tin, const Dcel &dcel,
                                                const std::vector<BathyFeature> &labels, const CoherenceParams &params)
{
  std::vector<BathyFeature> out = labels;
  const int n = static_cast<int>(tin.ct.mesh.triangles.size());
  if (static_cast<int>(labels.size()) != n)
  {
    return out;
  }
  std::vector<bool> seen(static_cast<std::size_t>(n), false);
  for (int f = 0; f < n; ++f)
  {
    if (seen[static_cast<std::size_t>(f)] || !isLinearFeature(labels[static_cast<std::size_t>(f)]))
    {
      continue;
    }
    const Component c = bfsComponent(f, tin, dcel, labels, seen);
    if (static_cast<int>(c.faces.size()) < params.minFaces || elongation(c) < params.minElongation)
    {
      for (const int g : c.faces) // small/round component → not linear feature → background
      {
        out[static_cast<std::size_t>(g)] = BathyFeature::Slope;
      }
    }
  }
  return out;
}

} // namespace leadline
