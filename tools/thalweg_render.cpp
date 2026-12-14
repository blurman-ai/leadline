// Gate of thalwegs/ridges: network of lines traceNetworkPruned over background relief. Without arguments —
// analytic seabed (channel+bank+slope+wall). With argument <sparse.chart> — real NOAA ENC chart.
// Writes to stdout background grid and polylines (world coordinates, channel/ridge flag). Logic — C++;
// renders plot_thalweg.py.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart_reader.h"
#include "geomorph/merge_tree.h"
#include "geomorph/thalweg.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"
#include "stage4_sampler.h"
#include "tin_build.h"
#include "tin_face.h"

using namespace leadline;

namespace
{

// Smooth (non-dispersive) traces: face-march of slowpath over vertex-network (Orlandini-Moretti). Prints
// world polylines C/R — same as plot_thalweg.py renders.
void printPaths(const std::vector<SmoothPath> &net, const Quantizer &quant)
{
  for (const SmoothPath &p : net)
  {
    std::printf("%c", p.isChannel ? 'C' : 'R');
    for (const Point &pt : p.pts)
    {
      std::printf(" %.2f %.2f", quant.toWorldX(pt.x), quant.toWorldY(pt.y));
    }
    std::printf("\n");
  }
}

// Depth dynamic range of the TIN — the scale persistence thresholds are expressed as a fraction of.
double depthRange(const TinField &tin)
{
  const auto mm = std::minmax_element(tin.depth.begin(), tin.depth.end());
  return tin.depth.empty() ? 0.0 : (*mm.second - *mm.first);
}

// Per-face mean depth for the DIAG significant-branch count (mirrors thalweg.cpp's internal faceMeanDepth).
std::vector<double> faceMeanDepthDiag(const TinField &tin)
{
  std::vector<double> fv(tin.ct.mesh.triangles.size(), 0.0);
  for (std::size_t f = 0; f < fv.size(); ++f)
  {
    const std::array<double, 3> z = faceDepths(tin, static_cast<int>(f));
    fv[f] = (z[0] + z[1] + z[2]) / 3.0;
  }
  return fv;
}

// Persistence-cancelled separatrix network (#108): significant arcs only (terminal pit/peak persistence >=
// frac x depth range), keeping connectivity. frac<=0 falls back to the type-gate trim (traceNetworkPruned).
std::vector<SurfacePath> significantNetwork(const Stage4Mesh &mesh, double frac)
{
  if (frac <= 0.0)
  {
    return traceNetworkPruned(mesh.tin, mesh.dcel, mesh.af);
  }
  const double thr = frac * depthRange(mesh.tin);
  const std::vector<SurfacePath> net = persistentNetwork(mesh.tin, mesh.dcel, thr);
  // DIAG (#108 tuning): how many merge-tree branches are themselves significant — the target thalweg count.
  const std::vector<double> fv = faceMeanDepthDiag(mesh.tin);
  auto sig = [&](FloodPolarity pol)
  {
    int n = 0;
    for (const FloodFeature &b : floodMergeTree(fv, mesh.dcel, pol))
    {
      n += (b.persistence >= thr && !b.root) ? 1 : 0;
    }
    return n;
  };
  std::fprintf(stderr, "  persistence frac=%.3f thr=%.2fm: raw=%zu -> arcs=%zu | sig basins=%d crests=%d\n", frac, thr,
               traceNetwork(mesh.tin, mesh.dcel).size(), net.size(), sig(FloodPolarity::Deep),
               sig(FloodPolarity::Shallow));
  return net;
}

int renderAnalytic(double frac)
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);
  const std::vector<SurfacePath> net = significantNetwork(mesh, frac);
  const std::vector<SmoothPath> smooth = smoothNetwork(mesh.tin, mesh.dcel, net);
  std::fprintf(stderr, "  analytics: raw=%zu final=%zu\n", traceNetwork(mesh.tin, mesh.dcel).size(), net.size());

  std::printf("GRID %d %d\n", truth.nx(), truth.ny());
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      std::printf("%.2f %.2f %.4f\n", truth.worldX(i), truth.worldY(j), truth.at(i, j));
    }
  }
  printPaths(smooth, mesh.quant);
  return 0;
}

// Stage4Mesh from real chart — same manual pipeline as in chart_audit (no public constructor).
Stage4Mesh meshFromChart(const SparseChart &chart)
{
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoParams ap;
  ap.method = SurfaceMethod::CloughTocher;
  AnisoField af = buildAnisoField(tin, dcel, ap);
  return Stage4Mesh{std::move(tin), std::move(dcel), std::move(af),
                    Quantizer(chart.scaleX, chart.scaleY, chart.originX, chart.originY), chart};
}

// World bbox from TIN vertices.
void worldBbox(const Stage4Mesh &mesh, double &x0, double &y0, double &x1, double &y1)
{
  const std::vector<Point> &V = mesh.tin.ct.mesh.vertices;
  x0 = y0 = 1e300;
  x1 = y1 = -1e300;
  for (const Point &p : V)
  {
    const double wx = mesh.quant.toWorldX(p.x), wy = mesh.quant.toWorldY(p.y);
    x0 = wx < x0 ? wx : x0;
    y0 = wy < y0 ? wy : y0;
    x1 = wx > x1 ? wx : x1;
    y1 = wy > y1 ? wy : y1;
  }
}

// Background grid NX×NY: Stage-4 depth at each point (geomorphDepthAt; outside TIN — NaN stub for plotter).
void printChartGrid(const Stage4Mesh &mesh, const WallField &wf, int nx, int ny)
{
  double x0, y0, x1, y1;
  worldBbox(mesh, x0, y0, x1, y1);
  std::printf("GRID %d %d\n", nx, ny);
  for (int j = 0; j < ny; ++j)
  {
    const double wy = y0 + (y1 - y0) * j / (ny - 1);
    for (int i = 0; i < nx; ++i)
    {
      const double wx = x0 + (x1 - x0) * i / (nx - 1);
      const Point q = mesh.quant.toGrid(wx, wy);
      const int f = locateFace(mesh.dcel, q, 0);
      const double z = f < 0 ? 0.0 : geomorphDepthAt(mesh, wf, f, q);
      std::printf("%.2f %.2f %.4f\n", wx, wy, z);
    }
  }
}

int renderChart(const char *path, double frac)
{
  const Stage4Mesh mesh = meshFromChart(readChart(path));
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const std::vector<SurfacePath> net = significantNetwork(mesh, frac);
  const std::vector<SmoothPath> smooth = smoothNetwork(mesh.tin, mesh.dcel, net);
  std::fprintf(stderr, "  chart %s: vertices=%zu final=%zu\n", path, mesh.tin.ct.mesh.vertices.size(), net.size());
  printChartGrid(mesh, wf, 300, 300);
  printPaths(smooth, mesh.quant);
  return 0;
}

} // namespace

// Usage: thalweg_render [<chart>|-] [<persistenceFrac>].  frac>0 = persistence cancellation at frac x depth
// range (#108); frac<=0 = legacy type-gate trim. "-" or no chart = analytic seabed. Default frac 0.05.
int main(int argc, char **argv)
{
  const double frac = argc > 2 ? std::atof(argv[2]) : 0.05;
  const bool analytic = argc <= 1 || std::string(argv[1]).empty() || std::string(argv[1]) == "-";
  return analytic ? renderAnalytic(frac) : renderChart(argv[1], frac);
}
