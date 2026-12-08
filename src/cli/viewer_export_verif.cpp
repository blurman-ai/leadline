#include <cstdio>
#include <exception>
#include <string>

#include "cli/probe_scene_utils.h"
#include "debug/probe.h"
#include "export/classifier_scene.h"
#include "export/probe_json.h"
#include "validate/lab_scene.h"

namespace leadline::cli
{
namespace
{

// --- viewer-export-verif: the LabScene (v2 by default) with the PRODUCTION per-face classifier on
// top (#139 L2 opener, author request 2026-07-18: "покажи мне view с классификатором" — eyeball
// WHERE classifyAll sees the channel on the synthetic verification chart). Same probe_scene.js the
// /view server renders; no inserted point, no lab surfaces — chart map + naive TIN + truth DEM +
// classifier faces only.
void emitVerifScene(leadline::SceneProbe &probe, const leadline::LabScene &sc)
{
  using namespace leadline;
  emitChartMap(probe, sc.mesh);
  Surface naive = meshNaiveSurface(sc.mesh, "surface/naive");
  naive.color = "#9aa7b0";
  probe.addSurface(std::move(naive));
  emitMeshEdges(probe, sc.mesh, "TIN/edges", "#5b8aa0");
  probe.addGrid(buildTruthDemGrid(sc.truth, 3));
  emitClassifierScene(probe, sc.mesh);
}

} // namespace

int cmdViewerExportVerif(int argc, char **argv)
{
  using namespace leadline;
  if (argc < 3)
  {
    std::fprintf(stderr, "viewer-export-verif: usage: viewer-export-verif <outdir> [v1|v2]\n");
    return 2;
  }
  try
  {
    const std::string scene = argc > 3 ? argv[3] : "v2";
    LabScene sc = buildLabScene(scene);
    SceneProbe probe;
    const StageScope s = probe.stage("geomorph");
    emitVerifScene(probe, sc);
    writeProbeJs(probe.scene(), std::string(argv[2]) + "/probe_scene.js");
    std::printf("viewer-export-verif: scene=%s nodes=%zu faces=%zu -> %s\n", scene.c_str(),
                sc.mesh.tin.ct.mesh.vertices.size(), sc.mesh.tin.ct.mesh.triangles.size(), argv[2]);
    return 0;
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export-verif: %s\n", e.what());
    return 3;
  }
}

} // namespace leadline::cli
