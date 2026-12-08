#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <vector>

#include "dcel.h"
#include "densify.h"
#include "interpolate/closed_contour_guide.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "seabed_verif.h"
using namespace leadline;
int main()
{
  VerifSeabedParams p;
  GridSpec spec{201, 201, 0, 0, 5, 5};
  TruthField truth = sampleVerifSeabed(p, spec);
  Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.levels = {2, 5, 10};
  opts.soundingStep = 10;
  opts.depareZmin = 2;
  opts.depareZmax = 10;
  SparseChart chart = buildBlindPitVerifChart(truth, p, quant, opts);
  SurfaceParams sp;
  sp.densify.maxDepth = 0.0;
  sp.tension.minSpacingM = 10.0;
  sp.tension.maxSpacingM = 40.0;
  sp.tension.odtIters = 1;
  sp.tension.pcgIters = 250;
  sp.tension.harmonicWarmIters = 100;
  sp.tension.maxFreeNodes = 12000;
  CdtInput baseInput = cdtInputFromChart(chart);
  ConstrainedTriangulation baseCt = delaunayConstrained(baseInput.nodes, baseInput.constraints);
  resolveWallNodeDepth(buildDcel(baseCt), baseInput);
  TinField baseTin = buildTinField(std::move(baseCt), baseInput.depth);
  for (surface::SurfaceMethod m : {surface::SurfaceMethod::Naive, surface::SurfaceMethod::Canonical,
                                   surface::SurfaceMethod::Strip, surface::SurfaceMethod::Tension})
  {
    SurfaceBuild b = buildSurface(chart, m, sp);
    Dcel d = buildDcel(b.tin.ct);
    std::printf("METHOD %s nodes=%zu orig=%d detail=%s\n", surfaceMethodInfo(m).name, b.input.nodes.size(),
                b.originalNodeCount, b.detail.c_str());
    if (m == surface::SurfaceMethod::Canonical || m == surface::SurfaceMethod::Tension)
    {
      ClosedContourDiagnostics dg = diagnoseClosedContourGuidance(baseTin, chart, quant, b.input, b.originalNodeCount);
      for (const ClosedContourRingDiagnostic &r : dg.rings)
        std::printf("RINGDIAG %s level=%.1f centroid_world_m=%.1f,%.1f interior=%d/%d free=%d guided=%d reject=%s\n",
                    surfaceMethodInfo(m).name, r.level, r.centroidWorldX, r.centroidWorldY, r.interiorSoundings,
                    r.interiorContourVertices, r.freeNodesInside, r.guidedNodes, closedContourRejectName(r.reject));
    }
    double center = 0;
    int inside = 0, shelf = 0;
    double maxz = -1;
    for (double x = 700; x <= 860; x += 2.5)
    {
      Point pt = quant.toGrid(x, p.pitY);
      std::optional<double> z = sampleDepth(b.tin, d, pt);
      double zt = verifSeabedDepth(p, x, p.pitY);
      if (z)
      {
        std::printf("ROW %s %.1f %.6f %.6f\n", surfaceMethodInfo(m).name, x, *z, zt);
        if (x > 742 && x < 818)
        {
          ++inside;
          if (*z < 10.03)
            ++shelf;
          maxz = std::max(maxz, *z);
          if (x == 780)
            center = *z;
        }
      }
    }
    std::printf("METRIC %s inside=%d shelf=%d maxz=%.4f truthcenter=%.4f frac=%.3f\n", surfaceMethodInfo(m).name,
                inside, shelf, maxz, verifSeabedDepth(p, p.pitX, p.pitY),
                (maxz - 10) / (verifSeabedDepth(p, p.pitX, p.pitY) - 10));
  }
}
