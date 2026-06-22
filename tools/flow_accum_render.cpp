// Гейт накопления стока + порога русла (027): грани, окрашенные по log(A), с выделенными channel-гранями
// (slope-area Montgomery-Dietrich) и sink-гранями, поверх аналитического дна. Логика — C++, рисует
// plot_flow_accum.py. Видно: накопление концентрируется в тальвегах, русла — в депрессиях, не на банках.
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <vector>

#include "geomorph/channel_init.h"
#include "geomorph/flow_accum.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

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
  const FlowAccum fa = flowAccumulate(mesh.tin, mesh.dcel);
  const std::vector<char> channel = classifyChannels(fa);

  std::printf("GRID %d %d\n", truth.nx(), truth.ny());
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      std::printf("%.2f %.2f %.4f\n", truth.worldX(i), truth.worldY(j), truth.at(i, j));
    }
  }

  int nchan = 0;
  int nsink = 0;
  for (int f = 0; f < static_cast<int>(fa.area.size()); ++f)
  {
    double cx = 0.0;
    double cy = 0.0;
    faceCentroid(mesh, f, cx, cy);
    nchan += channel[static_cast<std::size_t>(f)];
    nsink += fa.sink[static_cast<std::size_t>(f)];
    std::printf("F %.2f %.2f %.4f %d %d\n", cx, cy, std::log10(std::max(fa.area[static_cast<std::size_t>(f)], 1.0)),
                static_cast<int>(channel[static_cast<std::size_t>(f)]),
                static_cast<int>(fa.sink[static_cast<std::size_t>(f)]));
  }
  std::fprintf(stderr, "  flow_accum: граней=%zu русел=%d sink=%d\n", fa.area.size(), nchan, nsink);
  return 0;
}
