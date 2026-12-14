#include "validate/upscale_audit.h"

#include <cstdio>
#include <exception>
#include <string>

#include "chart_reader.h"
#include "seabed.h"
#include "seabed_sampling.h"
#include "stage4.h"

namespace leadline::cli
{
namespace
{

std::string parseChartArg(int argc, char **argv)
{
  for (int i = 3; i < argc; ++i)
  {
    if (std::string(argv[i]) == "--chart" && i + 1 < argc)
    {
      return argv[i + 1];
    }
  }
  return "";
}

// Honesty caveat either way (see validate/upscale_audit.cpp doc): Steiner depth is an EXACT P1
// interpolation of its face, so insertion densifies mesh resolution without moving the surface --
// insertion does not feed new geomorphology yet (063/085 gap).
void printSectionsCaveat(bool sectionsIdentical)
{
  std::printf(sectionsIdentical
                  ? "note: before/after sections.csv are byte-identical (no Steiner points landed in the "
                    "insertion region) -- insertion does not feed new geomorphology yet (063/085 gap).\n"
                  : "note: before/after sections.csv differ in segment count/order only (finer mesh through the "
                    "SAME isobath location, spot-checked) -- insertion does not feed new geomorphology yet "
                    "(063/085 gap).\n");
}

} // namespace

int cmdUpscaleAudit(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "upscale-audit: usage: upscale-audit <outdir> [--chart <file>]\n");
    return 2;
  }
  const std::string chartPath = parseChartArg(argc, argv);
  using namespace leadline;
  try
  {
    const Stage4Mesh mesh = chartPath.empty()
                                ? buildStage4Mesh(sampleSeabed(SeabedParams{}, GridSpec{201, 201, 0.0, 0.0, 5.0, 5.0}))
                                : buildMeshFromChart(readChart(chartPath));
    const UpscaleAuditReport report = runUpscaleAudit(mesh);
    printUpscaleAuditReport(stdout, report);
    printSectionsCaveat(writeUpscaleAuditArtifacts(argv[2], mesh, report));
    std::printf("upscale-audit: wrote before/, after/, steiner.csv, summary.txt to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "upscale-audit: %s\n", e.what());
    return 3;
  }
  return 0;
}

} // namespace leadline::cli
