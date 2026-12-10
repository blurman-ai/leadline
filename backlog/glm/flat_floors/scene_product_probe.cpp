// Flat-floors study (backlog/glm/flat_floors): build the registry product surfaces on the SAME
// analytic scene the static viewer exports (viewer-export: sampleSeabed defaults, GridSpec
// 201x201@5 m, chart thinning denom 3125), then measure the author's transects against truth.
// Rows print as SCENE ROW lines; Python plotting reads them (plotting only).
//
// Build (same pattern as run_blind_pit_probe.sh):
//   c++ -std=c++20 -O2 -I src scene_product_probe.cpp \
//     build/release/libleadline_lab.a build/release/libleadline_product.a -o build/release/scene_product_probe
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <vector>

#include "cli/display_mesh.h"
#include "dcel.h"
#include "densify.h"
#include "interpolate/sample.h"
#include "quantizer.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

struct Sample
{
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;
};

double truthAt(const TruthField &truth, double wx, double wy)
{
  const GridSpec &s = truth.spec();
  const double fx = (wx - s.x0) / s.dx;
  const double fy = (wy - s.y0) / s.dy;
  const int i = std::clamp(static_cast<int>(std::floor(fx)), 0, s.nx - 2);
  const int j = std::clamp(static_cast<int>(std::floor(fy)), 0, s.ny - 2);
  const double tx = fx - i;
  const double ty = fy - j;
  return (1 - tx) * (1 - ty) * truth.at(i, j) + tx * (1 - ty) * truth.at(i + 1, j) +
         (1 - tx) * ty * truth.at(i, j + 1) + tx * ty * truth.at(i + 1, j + 1);
}

// Bilinear P1 sample over a built surface; NaN outside the hull.
double surfaceAt(const SurfaceBuild &b, const Quantizer &quant, double wx, double wy)
{
  Dcel dcel = buildDcel(b.tin.ct);
  const Point q = quant.toGrid(wx, wy);
  const std::optional<double> z = sampleDepth(b.tin, dcel, q);
  return z ? *z : std::nan("");
}

const char *methodName(surface::SurfaceMethod m)
{
  switch (m)
  {
  case surface::SurfaceMethod::Naive:
    return "naive";
  case surface::SurfaceMethod::Canonical:
    return "canonical";
  case surface::SurfaceMethod::Strip:
    return "strip";
  case surface::SurfaceMethod::Tension:
    return "tension";
  }
  return "?";
}

} // namespace

int main(int argc, char **argv)
{
  // Optional argv: bbox x0 y0 x1 y1 for the evidence dump (default = the sunken-patch bbox).
  double bx0 = 300.0, by0 = 75.0, bx1 = 900.0, by1 = 200.0;
  if (argc == 5)
  {
    bx0 = std::atof(argv[1]);
    by0 = std::atof(argv[2]);
    bx1 = std::atof(argv[3]);
    by1 = std::atof(argv[4]);
  }
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  // Exactly the viewer-export chart: levels {5,10,15,20}, soundingStep 10, thinning 3125, quay wall.
  const Stage4Mesh mesh = buildStage4Mesh(truth, 3125.0);
  const SparseChart &chart = mesh.chart;
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);

  std::size_t contourSegs = 0;
  for (const Contour &c : chart.contours)
    contourSegs += c.segments.size();
  std::printf("SCENE chart contours=%zu contourSegs=%zu soundings=%zu depare=%zu walls=%zu land=%zu scale=(%.3f,%.3f)\n",
              chart.contours.size(), contourSegs, chart.soundings.size(), chart.depare.size(), chart.walls.size(),
              chart.land.size(), chart.scaleX, chart.scaleY);

  const std::vector<surface::SurfaceMethod> methods = {surface::SurfaceMethod::Naive,
                                                       surface::SurfaceMethod::Canonical,
                                                       surface::SurfaceMethod::Strip,
                                                       surface::SurfaceMethod::Tension};
  std::vector<SurfaceBuild> builds;
  for (const surface::SurfaceMethod m : methods)
  {
    SurfaceParams params;
    SurfaceBuild b = buildSurface(chart, m, params);
    std::printf("BUILD method=%s nodes=%zu isobath_levels=%zu detail=%s\n", methodName(m), b.tin.ct.mesh.vertices.size(),
                b.isobaths.size(), b.detail.c_str());
    builds.push_back(std::move(b));
  }

  // The author's transects (y = 347 channel cut, plus the two sunken-depth cuts).
  const struct
  {
    double y;
    const char *tag;
  } cuts[] = {{347.0, "y347"}, {150.0, "y150"}, {758.0, "y758"}};
  for (const auto &cut : cuts)
  {
    for (double x = 0.0; x <= 770.0; x += 5.0)
    {
      const double t = truthAt(truth, x, cut.y);
      std::printf("SCENE ROW cut=%s x=%.1f truth=%.4f", cut.tag, x, t);
      for (std::size_t k = 0; k < builds.size(); ++k)
        std::printf(" %s=%.4f", methodName(methods[k]), surfaceAt(builds[k], quant, x, cut.y));
      std::printf("\n");
    }
  }

  // Landmarks from the deployed scene + shelf census.
  const double landmarks[][3] = {{400.0, 900.0, 24.7888}, {299.618, 347.608, 11.1055}, {451.667, 147.019, 14.5792},
                                 {558.333, 758.147, 19.8296}, {360.167, 328.480, 11.1055}, {238.333, 361.020, 11.1055}};
  for (const auto &lm : landmarks)
  {
    std::printf("LANDMARK at=%.1f,%.1f truth=%.4f", lm[0], lm[1], truthAt(truth, lm[0], lm[1]));
    for (std::size_t k = 0; k < builds.size(); ++k)
      std::printf(" %s=%.4f", methodName(methods[k]), surfaceAt(builds[k], quant, lm[0], lm[1]));
    std::printf("\n");
  }

  // Shelf/pit census on a 5 m lattice over the whole scene: a SHELF sample sits within 0.15 m of a
  // charted rung level (5/10/15/20) while truth deviates from that level by > 0.5 m; a PIT sample is
  // deeper than truth by > 1.0 m (sunken depth). Evidence-declared flats (truth itself at the rung)
  // are excluded by the truth-deviation condition.
  const double rungs[] = {5.0, 10.0, 15.0, 20.0};
  struct Worst
  {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double truth = 0.0;
    double score = 0.0;
  };
  for (std::size_t k = 0; k < builds.size(); ++k)
  {
    int shelves = 0;
    int pits = 0;
    int lattice = 0;
    Worst worstShelf;
    Worst worstPit;
    for (double y = 5.0; y < 1000.0; y += 5.0)
    {
      for (double x = 5.0; x < 1000.0; x += 5.0)
      {
        const double t = truthAt(truth, x, y);
        if (t <= 0.0)
          continue; // analytic land side (datum 0): not advisory water, excluded like a masked face
        const double z = surfaceAt(builds[k], quant, x, y);
        if (std::isnan(z))
          continue;
        ++lattice;
        for (const double r : rungs)
        {
          if (std::fabs(z - r) <= 0.15 && std::fabs(t - r) > 0.5)
          {
            ++shelves;
            const double score = std::fabs(t - r);
            if (score > worstShelf.score)
              worstShelf = {x, y, z, t, score};
            break;
          }
        }
        if (z - t > 1.0)
        {
          ++pits;
          if (z - t > worstPit.score)
            worstPit = {x, y, z, t, z - t};
        }
      }
    }
    std::printf("CENSUS method=%s lattice=%d shelf_at_rung=%d pit_over_1m=%d worstShelf=x%.0f,y%.0f z=%.3f truth=%.3f "
                "dev=%.3f worstPit=x%.0f,y%.0f z=%.3f truth=%.3f dev=%.3f\n",
                methodName(methods[k]), lattice, shelves, pits, worstShelf.x, worstShelf.y, worstShelf.z, worstShelf.truth,
                worstShelf.score, worstPit.x, worstPit.y, worstPit.z, worstPit.truth, worstPit.score);
  }

  // D4 diagnosis: dump the chart evidence and the canonical insertions inside a bbox.
  {
        const auto inBox = [&](double wx, double wy) { return wx >= bx0 && wx <= bx1 && wy >= by0 && wy <= by1; };
    std::printf("EVIDENCE bbox=%.0f,%.0f..%.0f,%.0f\n", bx0, by0, bx1, by1);
    std::printf("EVIDENCE soundings:");
    for (const Sounding &s : chart.soundings)
    {
      const double wx = quant.toWorldX(s.pos.x);
      const double wy = quant.toWorldY(s.pos.y);
      if (inBox(wx, wy))
        std::printf(" (%.0f,%.0f,%.2f)", wx, wy, s.depth);
    }
    std::printf("\n");
    for (const Contour &c : chart.contours)
    {
      int inside = 0;
      for (const Segment &seg : c.segments)
        if (inBox(quant.toWorldX(seg.a.x), quant.toWorldY(seg.a.y)))
          ++inside;
      if (inside)
        std::printf("EVIDENCE contour level=%.0f segsInBox=%d\n", c.level, inside);
    }
    std::printf("EVIDENCE depare areas=%zu:", chart.depare.size());
    for (const DeparePolygon &d : chart.depare)
      std::printf(" [%.1f,%.1f] segs=%zu", d.zmin, d.zmax, d.boundary.size());
    std::printf("\n");
    // canonical inserted nodes inside the bbox with heights + evidence bits
    const SurfaceBuild &cb = builds[1];
    int nIns = 0;
    for (std::size_t i = 0; i < cb.tin.ct.mesh.vertices.size(); ++i)
    {
      const Point &v = cb.tin.ct.mesh.vertices[i];
      const double wx = quant.toWorldX(v.x);
      const double wy = quant.toWorldY(v.y);
      if (!inBox(wx, wy) || i < static_cast<std::size_t>(cb.originalNodeCount))
        continue;
      const double z = cb.tin.depth[std::size_t(i)] >= 0 ? cb.tin.depth[std::size_t(i)] : 0.0;
      std::printf("INS x=%.0f y=%.0f z=%.3f ev=%u\n", wx, wy, z,
                  i < cb.heightEvidence.size() ? unsigned(cb.heightEvidence[i]) : 255u);
      if (++nIns >= 25)
        break;
    }
    std::printf("EVIDENCE canonical inserted-in-bbox(first25)=%d totalInserted=%d\n", nIns,
                static_cast<int>(cb.tin.ct.mesh.vertices.size()) - cb.originalNodeCount);
  }
  return 0;
}
