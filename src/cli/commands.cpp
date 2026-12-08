#include "cli/commands.h"

#include <cstdio>
#include <cstring>

namespace leadline::cli
{
namespace
{

void printHelp(const char *program, CommandList commands)
{
  std::printf("%s %s\n", program, LEADLINE_GIT_DESCRIBE);
  std::printf("usage:\n");
  std::printf("  %s --version\n", program);
  for (std::size_t i = 0; i < commands.size; ++i)
  {
    std::printf("  %s %s\n", program, commands.entries[i].usage);
  }
}

} // namespace

int dispatch(int argc, char **argv, const char *program, CommandList commands)
{
  const char *cmd = argc > 1 ? argv[1] : "";
  if (std::strcmp(cmd, "--version") == 0)
  {
    std::printf("%s %s\n", program, LEADLINE_GIT_DESCRIBE);
    return 0;
  }
  if (cmd[0] == '\0' || std::strcmp(cmd, "--help") == 0)
  {
    printHelp(program, commands);
    return 0;
  }
  for (std::size_t i = 0; i < commands.size; ++i)
  {
    if (std::strcmp(cmd, commands.entries[i].name) == 0)
    {
      return commands.entries[i].fn(argc, argv);
    }
  }
  std::fprintf(stderr, "unknown argument: %s\n", cmd);
  return 2;
}

} // namespace leadline::cli
