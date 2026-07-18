// NORMAL GAP (#127b feasibility gate): how wrong are the spline's NORMALS on a thinned chart?
//
// The surface between contours is a Clough-Tocher spline, and a CT spline is pinned by two things:
// the vertex depths and the PER-VERTEX GRADIENTS (af.vgrad — the "normals"). The depths are chart
// originals and exact by construction; the gradients are GUESSED wherever no sounding anchors them,
// and that guess is what invents curvature (the #123 escarpment overshoot). Before any scheme to
// supply better gradients (harvest them from detailed charts and transfer), this asks the prior
// question, on real data and with no method in it: HOW wrong are they, and WHERE?
//
// The eye is #124's variant-2 harness: a detailed real chart's own dense TIN is the truth. Thinning
// only REMOVES chart features, and chart originals are exact, so every surviving vertex exists in BOTH
// meshes at the identical integer grid point — they are matched exactly, by key, no tolerance. At each
// such vertex the two surfaces' normals are compared APPLES-TO-APPLES: af.vgrad both sides, i.e. the
// same construction (vertexGrads + tensionGradients) and the same quantity the CT spline actually
// reads. Bucketed by distance (in METRES) to the nearest sounding the THINNED chart still has, since
// the premise is that normals are anchored near data and invented far from it. If the gap does not
// grow with distance from an anchor, there is nothing here to fix and no transfer worth building.
//
// Truth = the SAME chart's dense TIN, so this measures recovery of REAL removed detail, not of a
// fixture we designed to be recoverable. Deterministic; no plotting.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <utility>
#include <string>
#include <vector>

#include "chart.h"
#include "geomorph/slope.h"
#include "interpolate/sample.h"
#include "stage4.h"

using namespace leadline;

namespace
{

// Thin the chart the way #124 §2 prescribes: drop whole isobath LEVELS (keep every keepLevel-th rung)
// and drop soundings (keep every keepSounding-th). Deterministic, index-order — no RNG.
SparseChart decimate(const SparseChart &full, int keepLevel, int keepSounding)
{
  SparseChart out = full;
  std::vector<double> levels;
  for (const Contour &c : full.contours)
  {
    if (std::find(levels.begin(), levels.end(), c.level) == levels.end())
    {
      levels.push_back(c.level);
    }
  }
  std::sort(levels.begin(), levels.end());
  out.contours.clear();
  for (const Contour &c : full.contours)
  {
    const std::size_t rung =
        static_cast<std::size_t>(std::find(levels.begin(), levels.end(), c.level) - levels.begin());
    if (static_cast<int>(rung) % keepLevel == 0)
    {
      out.contours.push_back(c);
    }
  }
  out.soundings.clear();
  int i = -1;
  for (const Sounding &s : full.soundings)
  {
    ++i;
    if (i % keepSounding == 0)
    {
      out.soundings.push_back(s);
    }
  }
  return out;
}

// MEDIANS, not means: the ratio |g_thin|/|g_truth| has a near-zero denominator whenever truth is
// nearly flat, so a mean of ratios is decided by that tail and says nothing about the typical vertex.
struct Bucket
{
  std::vector<double> angle;
  std::vector<double> ratio;
  int collapsed = 0; // truth slopes here but the thinned surface went FLAT — the worst failure mode
};

void addTo(Bucket &b, double angleDeg, double r)
{
  b.angle.push_back(angleDeg);
  b.ratio.push_back(r);
}

double median(std::vector<double> &v)
{
  if (v.empty())
  {
    return 0.0;
  }
  const std::size_t mid = v.size() / 2;
  std::nth_element(v.begin(), v.begin() + static_cast<long>(mid), v.end());
  return v[mid];
}

double quantile(std::vector<double> &v, double q)
{
  if (v.empty())
  {
    return 0.0;
  }
  const std::size_t k = std::min(v.size() - 1, static_cast<std::size_t>(q * v.size()));
  std::nth_element(v.begin(), v.begin() + static_cast<long>(k), v.end());
  return v[k];
}

// Distance from p to the nearest chart sounding, in WORLD units. 135: convert both points to world
// per-axis FIRST, then take the Euclidean distance — a grid distance is not convertible by one scale
// when the grid is anisotropic. O(n) per query: fine for a probe, and honest (no spatial index).
double distToNearestSounding(const SparseChart &chart, const Point &p, const Quantizer &quant)
{
  const double pwx = quant.toWorldX(p.x);
  const double pwy = quant.toWorldY(p.y);
  double best = -1.0;
  for (const Sounding &s : chart.soundings)
  {
    const double dx = quant.toWorldX(s.pos.x) - pwx;
    const double dy = quant.toWorldY(s.pos.y) - pwy;
    const double d = std::sqrt(dx * dx + dy * dy);
    best = best < 0.0 || d < best ? d : best;
  }
  return best;
}

double angleBetweenDeg(const std::array<double, 2> &a, const std::array<double, 2> &b)
{
  const double cross = a[0] * b[1] - a[1] * b[0];
  const double dot = a[0] * b[0] + a[1] * b[1];
  return std::atan2(std::fabs(cross), dot) * 180.0 / 3.14159265358979323846;
}

void printRow(const char *label, Bucket &b)
{
  const std::size_t n = b.angle.size();
  if (n == 0)
  {
    std::printf("%-12s n=    0 | (none; %d collapsed to flat)\n", label, b.collapsed);
    return;
  }
  const double flatPct = 100.0 * b.collapsed / static_cast<double>(n + static_cast<std::size_t>(b.collapsed));
  std::printf("%-12s n=%5zu | angle med %5.1f p90 %5.1f deg | |g_thin|/|g_truth| med %5.2f p10 %5.2f p90 %6.2f | "
              "collapsed %d (%.0f%%)\n",
              label, n, median(b.angle), quantile(b.angle, 0.9), median(b.ratio), quantile(b.ratio, 0.1),
              quantile(b.ratio, 0.9), b.collapsed, flatPct);
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr,
                 "usage: %s <chart> [keepLevel=1] [keepSounding=4]\n"
                 "  keepLevel=1: keep EVERY isobath (production-realistic — contours are immutable\n"
                 "               originals the pipeline never drops; only soundings are sparse); this\n"
                 "               isolates the sounding-sparsity effect on the normals.\n"
                 "  keepLevel=2: ALSO drop every 2nd isobath rung — a harder semi-synthetic test that\n"
                 "               CONFLATES contour-sparsity in (measured 2026-07-18: it roughly doubles\n"
                 "               collapse-to-flat vs keepLevel=1, because it removes the contours that\n"
                 "               carry the slope — not an estimator weakness). Use 1 to judge the normals.\n"
                 "  keepSounding=4: keep every 4th sounding.\n",
                 argv[0]);
    return 2;
  }
  const int keepLevel = argc > 2 ? std::atoi(argv[2]) : 1;
  const int keepSounding = argc > 3 ? std::atoi(argv[3]) : 4;

  const SparseChart full = readChart(argv[1]);
  const SparseChart thin = decimate(full, keepLevel, keepSounding);
  std::printf("=== normal gap: %s | full %zu contours/%zu soundings -> thin %zu/%zu ===\n", argv[1],
              full.contours.size(), full.soundings.size(), thin.contours.size(), thin.soundings.size());

  const Stage4Mesh truthMesh = buildMeshFromChart(full);
  const Stage4Mesh thinMesh = buildMeshFromChart(thin);

  // Thinning only REMOVES, and chart originals are exact, so a surviving vertex sits at the identical
  // integer point in both meshes: match by key, no tolerance, no nearest-lookup to get wrong.
  std::map<std::pair<std::int64_t, std::int64_t>, std::size_t> truthAt;
  for (std::size_t v = 0; v < truthMesh.tin.ct.mesh.vertices.size(); ++v)
  {
    const Point &p = truthMesh.tin.ct.mesh.vertices[v];
    truthAt[{p.x, p.y}] = v;
  }

  // "Flat" in WORLD terms, not grid units: vgrad is depth-per-grid-unit, so g*scale is the real
  // slope (m per m). 1e-4 = a 1:10000 slope — below that there is no direction worth comparing.
  constexpr double kFlatSlope = 1e-4;
  std::array<Bucket, 4> byDist;
  const std::array<double, 3> edges{100.0, 500.0, 2000.0}; // METRES from the nearest surviving sounding
  int unmatched = 0;
  int truthFlat = 0;
  for (std::size_t v = 0; v < thinMesh.tin.ct.mesh.vertices.size(); ++v)
  {
    const Point &p = thinMesh.tin.ct.mesh.vertices[v];
    const auto it = truthAt.find({p.x, p.y});
    if (it == truthAt.end())
    {
      ++unmatched; // a vertex the thin build invented (support/densify) — no counterpart to compare
      continue;
    }
    const std::array<double, 2> gTruth = truthMesh.af.vgrad[it->second];
    const std::array<double, 2> gThin = thinMesh.af.vgrad[v];
    // 135: world gradient magnitude is per-axis — dz/dx by scaleX, dz/dy by scaleY.
    const double mTruth = std::hypot(gTruth[0] * truthMesh.quant.scaleX(), gTruth[1] * truthMesh.quant.scaleY());
    const double mThin = std::hypot(gThin[0] * thinMesh.quant.scaleX(), gThin[1] * thinMesh.quant.scaleY());
    if (mTruth <= kFlatSlope)
    {
      ++truthFlat; // truth is flat here: nothing for the thinned surface to get wrong
      continue;
    }
    const double d = distToNearestSounding(thin, p, thinMesh.quant);
    std::size_t b = 0;
    while (b < edges.size() && d > edges[b])
    {
      ++b;
    }
    if (mThin <= kFlatSlope)
    {
      ++byDist[b].collapsed; // truth slopes, the thinned surface went flat — count it, don't skip it
      continue;
    }
    addTo(byDist[b], angleBetweenDeg(gThin, gTruth), mThin / mTruth);
  }

  std::printf("-- spline normal af.vgrad: THINNED chart vs the SAME vertex on the DENSE chart\n");
  std::printf("   bucketed by distance to the nearest sounding the thinned chart still has\n");
  printRow("d<=100m", byDist[0]);
  printRow("100-500m", byDist[1]);
  printRow("500-2000m", byDist[2]);
  printRow("d>2000m", byDist[3]);
  std::printf("(%d thin vertices had no dense counterpart; %d where truth itself is flat)\n", unmatched, truthFlat);
  return 0;
}
