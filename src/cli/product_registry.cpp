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
    {"route",
     "route <chart> <outdir> --from <x0> <y0> --to <x1> <y1> [--draft 12.5] [--ukc 1.0] [--low-conf 0.55] "
     "[--water-level 0.0] [--tide <curve> --chart-datum <name>]",
     cmdRoute},
    {"export",
     "export <chart> <out_prefix> [interval] [maxDepth] [--format all|geojson|fgb|glb|s101|s57] [--surface <name>]",
     cmdExport},
    {"report", "report <outdir> <chart> [chart...] [--truth <chart.grid>] [interval] [maxDepth] [--timings]",
     cmdReport},
};

} // namespace

CommandList productCommands() { return {kProductCommands, sizeof(kProductCommands) / sizeof(kProductCommands[0])}; }

} // namespace leadline::cli
