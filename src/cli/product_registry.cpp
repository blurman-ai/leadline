#include "cli/commands.h"

namespace leadline::cli
{
namespace
{

constexpr Command kProductCommands[] = {
    {"gen-seabed", "gen-seabed <out.grid>", cmdGenSeabed},
    {"stage1", "stage1 <outdir>", cmdStage1},
    {"stage1-grid", "stage1-grid <in.grid> <out.chart>", cmdStage1Grid},
    {"triangulate", "triangulate <chart> <out.tin>", cmdTriangulate},
    {"cdt", "cdt <chart> <out.tin>", cmdCdt},
    {"densify", "densify <chart> <out.iso> [interval] [maxDepth] [--surface naive|canonical|strip|tension] [--uniform]",
     cmdDensify},
    {"params", "params --json", cmdParams},
    {"stage4", "stage4 <outdir>", cmdStage4},
    {"vtk-export", "vtk-export <outdir>", cmdVtkExport},
    {"viewer-export", "viewer-export <outdir> [--surface naive|canonical|strip|tension]", cmdViewerExport},
    {"viewer-export-chart", "viewer-export-chart <chart> <outdir>", cmdViewerExportChart},
    {"gallery-export", "gallery-export <outdir> <chart> [chart...]", cmdGalleryExport},
};

} // namespace

CommandList productCommands() { return {kProductCommands, sizeof(kProductCommands) / sizeof(kProductCommands[0])}; }

} // namespace leadline::cli
