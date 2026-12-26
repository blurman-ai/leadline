#include "export/vtk_export.h"

#include <cstdio>
#include <exception>

#include "cli/display_mesh.h"
#include "export/viewer_data.h"
#include "geomorph/chart_forms.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4_mesh.h"

namespace leadline::cli
{

int cmdVtkExport(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "vtk-export: usage: vtk-export <outdir>\n");
    return 2;
  }
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  try
  {
    const Stage4Mesh mesh = buildDisplayMesh(truth);
    const leadline::ViewerData data =
        leadline::buildViewerData(mesh, leadline::classifyChart(mesh.tin, mesh.chart), truth, {4, 2});
    leadline::writeVtkBundle(data, argv[2]);
    std::printf("vtk-export: wrote tin_surface/tin_edges/truth/sparse .vtk to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "vtk-export: %s\n", e.what());
    return 3;
  }
  return 0;
}

} // namespace leadline::cli
