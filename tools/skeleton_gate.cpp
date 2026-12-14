// Contour skeleton gate (083-A/A.2): medial axis of corridors (Chordal Axis Transform), pruning orphans by
// connected components + Douglas-Peucker decimation. Prints background grid truth, contour links (K) and
// decimated axis polylines (P: vertices NOT at each crossing) in world coordinates.
// Logic — C++ (contourSkeleton); rendered by plot_skeleton.py. Skeleton built on BARE CDT (contour
// structure, before densification). soundingStep=60 — representative sparse chart (leadline real scenario:
// densify BETWEEN contours); dense soundings break sleeve faces (see density-sweep, JOURNEY).
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <vector>

#include "cdt.h"
#include "chart_ops.h"
#include "chart_reader.h"
#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/flat_correct.h"
#include "geomorph/skeleton.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "tin_field.h"

using namespace leadline;

int main(int argc, char **argv)
{
  // Pruning threshold: min. total length of connected component, WORLD METERS (converted via the
  // chart's own scale below — the 2026-07-10 ENC lesson: grid units are scale-blind, ENC scale 10
  // vs analytic 1000 silently turned "20 m" into "2 km" and zeroed every axis). Default 20 m cuts
  // "orphans", keeps channel axes.
  const double minLengthM = argc > 1 ? std::atof(argv[1]) : 20.0;
  // Douglas-Peucker tolerance for axis decimation, WORLD METERS: vertices not at each chord crossing,
  // but ~ contour-link scale. Default 2 m (below contour discretization -> axis follows channel curve
  // and stays INSIDE corridor; 20 m cut corners outside contour, gate showed).
  const double tolM = argc > 2 ? std::atof(argv[2]) : 2.0;
  // argv[3] = optional real ENC .chart (already-generalized isobaths + soundings + walls, via readChart):
  // run the SAME flat-thalweg pipeline on real cartographic data, not just the analytic seabed. Both modes
  // funnel through buildMeshFromChart, so the mesh is built identically — only the source chart differs.
  // (A raw DEM is NOT used for real mode: marching-squares on unsmoothed bathymetry follows survey noise;
  // real ENC isobaths are cartographer-generalized, which is the honest input.)
  const bool real = argc > 3;
  std::optional<TruthField> truth; // analytic DEM for the hillshade background; absent for a real .chart
  SparseChart chart;
  if (real)
  {
    chart = readChart(argv[3]);
  }
  else
  {
    const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
    truth = sampleSeabed(SeabedParams{}, spec);
    const Quantizer q(1000.0, 0.0, 0.0);
    ChartBuildOptions opts;
    opts.soundingStep = 60;
    chart = buildSparseChart(*truth, q, opts);
    chart.scaleX = 1000.0;
    chart.walls.push_back(buildWall(SeabedParams{}, q));
  }
  const Stage4Mesh mesh = buildMeshFromChart(chart);
  const TinField &tin = mesh.tin;
  const Dcel &dcel = mesh.dcel;
  const Quantizer &quant = mesh.quant;
  const double minLength = minLengthM * chart.scaleX; // world meters -> this chart's grid units
  const double tol = tolM * chart.scaleX;
  // Thalweg = skeleton BUILT on the flat channel bottom (author 2026-07-07), on the soundings-free
  // scaffold (#120): interior depth marks must not puncture the axis geometry.
  const std::vector<AxisSegment> thalweg = thalwegFromChart(chart);
  const std::vector<AxisSegment> pruned = pruneSkeletonComponents(thalweg, minLength);
  const std::vector<std::vector<Point>> polys = skeletonPolylines(pruned, tol);
  std::size_t verts = 0;
  for (const std::vector<Point> &p : polys)
  {
    verts += p.size();
  }
  std::fprintf(stderr, "  skeleton: segs=%zu polylines=%zu verts=%zu soundings=%zu (minLen=%.0fm tol=%.0fm)\n",
               pruned.size(), polys.size(), verts, chart.soundings.size(), minLengthM, tolM);
  int pitFaces = 0;
  int bankFaces = 0;
  for (const int c : floodFlatClass(tin, dcel))
  {
    pitFaces += c == 1 ? 1 : 0;
    bankFaces += c == 2 ? 1 : 0;
  }
  std::fprintf(stderr, "  diag: flatFaces=%d (pit=%d bank=%d) rawSkeleton=%zu thalwegPrePrune=%zu\n",
               flatFaceCount(tin), pitFaces, bankFaces, contourSkeleton(tin, dcel).size(), thalweg.size());

  if (truth) // analytic: real DEM hillshade
  {
    std::printf("GRID %d %d\n", truth->nx(), truth->ny());
    for (int j = 0; j < truth->ny(); ++j)
    {
      for (int i = 0; i < truth->nx(); ++i)
      {
        std::printf("%.2f %.2f %.4f\n", truth->worldX(i), truth->worldY(j), truth->at(i, j));
      }
    }
  }
  else // real .chart: no DEM — emit only the contour BOUNDS (plot uses a white background over that extent)
  {
    double xmn = 1e18;
    double xmx = -1e18;
    double ymn = 1e18;
    double ymx = -1e18;
    for (const Contour &c : chart.contours)
    {
      for (const Segment &s : c.segments)
      {
        for (const Point &q : {s.a, s.b})
        {
          const double wx = quant.toWorldX(q.x);
          const double wy = quant.toWorldY(q.y);
          xmn = wx < xmn ? wx : xmn;
          xmx = wx > xmx ? wx : xmx;
          ymn = wy < ymn ? wy : ymn;
          ymx = wy > ymx ? wy : ymx;
        }
      }
    }
    std::printf("BOUNDS %.2f %.2f %.2f %.2f\n", xmn, ymn, xmx, ymx);
  }
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      std::printf("K %.2f %.2f %.2f %.2f\n", quant.toWorldX(s.a.x), quant.toWorldY(s.a.y), quant.toWorldX(s.b.x),
                  quant.toWorldY(s.b.y));
    }
  }
  for (const std::vector<Point> &poly : polys)
  {
    std::printf("P");
    for (const Point &p : poly)
    {
      std::printf(" %.2f %.2f", quant.toWorldX(p.x), quant.toWorldY(p.y));
    }
    std::printf("\n");
  }
  // Truth overlay (T, validation ONLY — never pipeline input, CLAUDE.md held-out truth): the analytic
  // channel centerline x = channelX0 + channelAmp·sin(channelWave·y). Lets the eye judge whether the built
  // thalweg sits on the real channel axis (промер: red-on-green ⇒ medial line correct where the flat exists).
  // Analytic only — a real DEM has no closed-form centerline.
  if (!real)
  {
    const SeabedParams sp;
    std::printf("T");
    for (int j = 0; j < truth->ny(); j += 4)
    {
      const double wy = truth->worldY(j);
      std::printf(" %.2f %.2f", sp.channelX0 + sp.channelAmp * std::sin(sp.channelWave * wy), wy);
    }
    std::printf("\n");
    // Промер: offset of each thalweg vertex from the truth centerline (|wx − x(wy)|, world-units). On the
    // flat channel bottom this must be small (medial line on the real axis); a large outlier flags an
    // off-channel fragment (e.g. a flat pocket near the quay, not the channel).
    double onSum = 0.0;
    int nOn = 0;
    int nOut = 0; // vertices farther than one channel half-width (sigma) — off-channel fragments
    for (const std::vector<Point> &poly : polys)
    {
      for (const Point &p : poly)
      {
        const double wy = quant.toWorldY(p.y);
        const double off =
            std::fabs(quant.toWorldX(p.x) - (sp.channelX0 + sp.channelAmp * std::sin(sp.channelWave * wy)));
        if (off > sp.channelSigma)
        {
          ++nOut;
          std::fprintf(stderr, "    off-channel vertex at world (%.0f, %.0f), off=%.0f\n", quant.toWorldX(p.x), wy,
                       off);
        }
        else
        {
          onSum += off;
          ++nOn;
        }
      }
    }
    std::fprintf(stderr,
                 "  thalweg vs truth centerline: on-channel verts=%d mean-offset=%.1f | off-channel(>σ=%.0f)=%d\n", nOn,
                 nOn ? onSum / nOn : 0.0, sp.channelSigma, nOut);
  }
  // Deep anchors (A, mirror of 042): flat pocket whose deepest VISIBLE sounding deeper than level — channel
  // bottom where thalweg dives. Print pocket face centroid + target depth (A wx wy target). Analytic only:
  // a real harbor has thousands of soundings, so every pit pocket qualifies and the markers bury the axis.
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  const std::vector<Point> &vv = tin.ct.mesh.vertices;
  for (const BankLift &l : real ? std::vector<BankLift>{} : detectBankLifts(tin, dcel, chart))
  {
    if (l.isBank)
    {
      continue; // bank (shoal-bias, 042) — not thalweg
    }
    const Triangle &t = tris[static_cast<std::size_t>(l.face)];
    const double gx = (vv[static_cast<std::size_t>(t.a)].x + vv[static_cast<std::size_t>(t.b)].x +
                       vv[static_cast<std::size_t>(t.c)].x) /
                      3.0;
    const double gy = (vv[static_cast<std::size_t>(t.a)].y + vv[static_cast<std::size_t>(t.b)].y +
                       vv[static_cast<std::size_t>(t.c)].y) /
                      3.0;
    std::printf("A %.2f %.2f %.2f\n", quant.toWorldX(static_cast<std::int64_t>(gx)),
                quant.toWorldY(static_cast<std::int64_t>(gy)), l.target);
  }
  return 0;
}
