#pragma once

#include <cstddef>

namespace leadline::cli
{

struct Command
{
  const char *name;
  const char *usage;
  int (*fn)(int, char **);
};

struct CommandList
{
  const Command *entries;
  std::size_t size;
};

[[nodiscard]] CommandList productCommands();
[[nodiscard]] CommandList labCommands();
int dispatch(int argc, char **argv, const char *program, CommandList commands);

int cmdGenSeabed(int argc, char **argv);
int cmdStage1(int argc, char **argv);
int cmdStage1Grid(int argc, char **argv);
int cmdTriangulate(int argc, char **argv);
int cmdCdt(int argc, char **argv);
int cmdDensify(int argc, char **argv);
int cmdParams(int argc, char **argv);
int cmdStage4(int argc, char **argv);
int cmdVtkExport(int argc, char **argv);
int cmdViewerExport(int argc, char **argv);
int cmdViewerExportChart(int argc, char **argv);
int cmdGalleryExport(int argc, char **argv);
int cmdRoute(int argc, char **argv);
int cmdExport(int argc, char **argv);
int cmdReport(int argc, char **argv);

int cmdUpscaleAudit(int argc, char **argv);
int cmdInsertDemo(int argc, char **argv);
int cmdStepsDemo(int argc, char **argv);
int cmdViewerExportInsert(int argc, char **argv);
int cmdViewerExportVerif(int argc, char **argv);

} // namespace leadline::cli
