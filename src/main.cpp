#include <cstdio>
#include <string>

#include "truth_field.h"

namespace
{

constexpr const char *kVersion = "leadline 0.0.0 (scaffold)";

void printHelp()
{
  std::printf("%s\n", kVersion);
  std::printf("usage:\n");
  std::printf("  leadline --version\n");
  std::printf("  leadline gen-seabed <out.grid>   generate the analytic truth seabed\n");
}

int cmdGenSeabed(const std::string &out)
{
  const leadline::SeabedParams params;
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(params, spec);
  truth.writeText(out);
  std::printf("wrote truth field %dx%d to %s\n", truth.nx(), truth.ny(), out.c_str());
  return 0;
}

} // namespace

int main(int argc, char **argv)
{
  const std::string cmd = (argc > 1) ? argv[1] : "";

  if (cmd == "--version")
  {
    std::printf("%s\n", kVersion);
    return 0;
  }
  if (cmd == "--help" || cmd.empty())
  {
    printHelp();
    return 0;
  }
  if (cmd == "gen-seabed")
  {
    if (argc < 3)
    {
      std::fprintf(stderr, "gen-seabed: missing <out.grid>\n");
      return 2;
    }
    return cmdGenSeabed(argv[2]);
  }

  std::fprintf(stderr, "unknown argument: %s\n", cmd.c_str());
  return 2;
}
