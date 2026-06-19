#include <cstdio>
#include <string>

namespace
{

constexpr const char *kVersion = "leadline 0.0.0 (scaffold)";

} // namespace

int main(int argc, char **argv)
{
  const std::string arg = (argc > 1) ? argv[1] : "";

  if (arg == "--version")
  {
    std::printf("%s\n", kVersion);
    return 0;
  }

  if (arg == "--help" || arg.empty())
  {
    std::printf("%s\n", kVersion);
    std::printf("usage: leadline [--version] [--help]\n");
    std::printf("pipeline stages are not implemented yet (foundation only).\n");
    return 0;
  }

  std::fprintf(stderr, "unknown argument: %s\n", arg.c_str());
  return 2;
}
