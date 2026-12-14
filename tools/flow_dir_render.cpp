// Flow direction gate (026): per-face anti-gradient (arrows) over analytic seabed. Logic — C++,
// renders with plot_flow_dir.py. Without arguments — analytic seabed (channel+bank+slope+wall). Arrows on slope
// "point downward" (toward greater depth); pit/flat faces marked separately.
#include <cstddef>
#include <cstdio>
#include <vector>

#include "geomorph/flow_direction.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "tin_face.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

// World centroid of face f (average of three vertices).
void faceCentroid(const Stage4Mesh &mesh, int f, double &cx, double &cy)
{
  const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  cx = cy = 0.0;
  for (const int vid : {t.a, t.b, t.c})
  {
    cx += mesh.quant.toWorldX(v[static_cast<std::size_t>(vid)].x);
    cy += mesh.quant.toWorldY(v[static_cast<std::size_t>(vid)].y);
  }
  cx /= 3.0;
  cy /= 3.0;
}

} // namespace

int main()
{
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Stage4Mesh mesh = buildStage4Mesh(truth);

  std::printf("GRID %d %d\n", truth.nx(), truth.ny());
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      std::printf("%.2f %.2f %.4f\n", truth.worldX(i), truth.worldY(j), truth.at(i, j));
    }
  }

  const std::vector<FaceFlow> ff = faceFlowDirections(mesh.tin);
  int flat = 0;
  for (int f = 0; f < static_cast<int>(ff.size()); ++f)
  {
    double cx = 0.0;
    double cy = 0.0;
    faceCentroid(mesh, f, cx, cy);
    flat += ff[static_cast<std::size_t>(f)].isFlat ? 1 : 0;
    std::printf("F %.2f %.2f %.4f %.4f %d\n", cx, cy, ff[static_cast<std::size_t>(f)].dirX,
                ff[static_cast<std::size_t>(f)].dirY, ff[static_cast<std::size_t>(f)].isFlat ? 1 : 0);
  }
  std::fprintf(stderr, "  flow_dir: faces=%zu flat=%d\n", ff.size(), flat);
  return 0;
}
