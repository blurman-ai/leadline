#include "cli/commands.h"

namespace leadline::cli
{
namespace
{

constexpr Command kLabCommands[] = {
    {"upscale-audit", "upscale-audit <outdir> [--chart <file>]", cmdUpscaleAudit},
    {"insert-demo", "insert-demo <chart> <outdir> [passes=12]", cmdInsertDemo},
    {"steps-demo", "steps-demo <chart> <outdir>", cmdStepsDemo},
    {"viewer-export-insert", "viewer-export-insert <outdir> [v1|v2] [WX WY] [--z p1|geo|hss|case1]",
     cmdViewerExportInsert},
    {"viewer-export-verif", "viewer-export-verif <outdir> [v1|v2]", cmdViewerExportVerif},
};

} // namespace

CommandList labCommands() { return {kLabCommands, sizeof(kLabCommands) / sizeof(kLabCommands[0])}; }

} // namespace leadline::cli
