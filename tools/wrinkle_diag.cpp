// Diagnostics of wrinkles on CT surface on REAL chart (063): distinguish TWO ripple mechanisms —
//   (A) overshoot: CT control points stick out beyond corner z-bracket of face (amplitude ringing);
//   (B) oscillation: per-vertex gradients of neighboring vertices alternate sign (field "shakes" — what
//       limiter/tension CANNOT remove, cured only by field smoothing).
// Measure both counters with tension ON and OFF + cost of tension by fidelity (how much gradients squeezed).
// This decides which method from surface_wrinkle_fixes to apply, not "fixing the wrong layer".
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/clough_tocher.h"
#include "tin_field.h"

using namespace leadline;

namespace
{

struct Stats
{
  double overshootFrac = 0.0; // fraction of faces where CT-span escapes corner bracket
  double oscFrac = 0.0;       // fraction of non-wall edges with alternating gradient sign at endpoints
  double meanGradMag = 0.0;   // mean |g| over vertices (fidelity proxy: tension throttles it)
};

// Fraction of faces where convex hull of CT control points escapes [min,max] corner depths.
double overshootFraction(const TinField &tin, const std::vector<std::array<double, 2>> &vg)
{
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  int ring = 0;
  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    const Triangle &t = tris[f];
    const double lo = std::min({tin.depth[static_cast<std::size_t>(t.a)], tin.depth[static_cast<std::size_t>(t.b)],
                                tin.depth[static_cast<std::size_t>(t.c)]});
    const double hi = std::max({tin.depth[static_cast<std::size_t>(t.a)], tin.depth[static_cast<std::size_t>(t.b)],
                                tin.depth[static_cast<std::size_t>(t.c)]});
    const std::array<double, 2> span = cloughTocherControlSpan(tin, vg, static_cast<int>(f));
    ring += (span[0] < lo - 0.01 || span[1] > hi + 0.01) ? 1 : 0;
  }
  return tris.empty() ? 0.0 : static_cast<double>(ring) / static_cast<double>(tris.size());
}

// Fraction of non-wall edges (origin<dest, no duplicates), where dot(g_u,g_w)<0 with nonzero gradients.
double oscillationFraction(const Dcel &dcel, const std::vector<std::array<double, 2>> &vg)
{
  int flips = 0;
  int edges = 0;
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const int u = dcel.halfEdges[static_cast<std::size_t>(he)].origin;
    const int w = halfEdgeDest(dcel, he);
    if (dcel.halfEdges[static_cast<std::size_t>(he)].wall || u >= w)
    {
      continue;
    }
    const std::array<double, 2> &gu = vg[static_cast<std::size_t>(u)];
    const std::array<double, 2> &gw = vg[static_cast<std::size_t>(w)];
    const double mu = std::hypot(gu[0], gu[1]);
    const double mw = std::hypot(gw[0], gw[1]);
    if (mu < 1e-9 || mw < 1e-9)
    {
      continue;
    }
    ++edges;
    flips += (gu[0] * gw[0] + gu[1] * gw[1]) < 0.0 ? 1 : 0;
  }
  return edges == 0 ? 0.0 : static_cast<double>(flips) / static_cast<double>(edges);
}

double meanGradMag(const std::vector<std::array<double, 2>> &vg)
{
  double sum = 0.0;
  for (const std::array<double, 2> &g : vg)
  {
    sum += std::hypot(g[0], g[1]);
  }
  return vg.empty() ? 0.0 : sum / static_cast<double>(vg.size());
}

Stats statsFor(const TinField &tin, const Dcel &dcel, bool tension)
{
  AnisoParams ap;
  ap.method = SurfaceMethod::CloughTocher;
  ap.tension = tension;
  const AnisoField af = buildAnisoField(tin, dcel, ap);
  return Stats{overshootFraction(tin, af.vgrad), oscillationFraction(dcel, af.vgrad), meanGradMag(af.vgrad)};
}

} // namespace

int main(int argc, char **argv)
{
  if (argc < 2)
  {
    std::fprintf(stderr, "usage: wrinkle_diag <sparse.chart>\n");
    return 2;
  }
  const SparseChart chart = readChart(argv[1]);
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  const TinField tin = buildTinField(ct, in.depth);
  const Dcel dcel = buildDcel(tin.ct);

  const Stats on = statsFor(tin, dcel, true);
  const Stats off = statsFor(tin, dcel, false);
  std::printf("faces=%zu edges(non-wall)=~\n", tin.ct.mesh.triangles.size());
  std::printf("                 tension ON    tension OFF\n");
  std::printf("overshoot faces  %8.3f%%     %8.3f%%   (A: amplitude ringing)\n", on.overshootFrac * 100.0,
              off.overshootFrac * 100.0);
  std::printf("osc edges        %8.3f%%     %8.3f%%   (B: gradient sign-flip = wrinkles)\n", on.oscFrac * 100.0,
              off.oscFrac * 100.0);
  std::printf("mean |grad|      %8.4f      %8.4f    (tension fidelity cost: ON/OFF=%.2f)\n", on.meanGradMag,
              off.meanGradMag, off.meanGradMag > 0 ? on.meanGradMag / off.meanGradMag : 1.0);
  return 0;
}
