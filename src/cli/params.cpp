#include <cstdio>
#include <iostream>
#include <string>

#include "params/param_schema.h"

namespace leadline::cli
{

int cmdParams(int argc, char **argv)
{
  if (argc != 3 || std::string(argv[2]) != "--json")
  {
    std::fprintf(stderr, "params: usage: params --json\n");
    return 2;
  }
  leadline::params::writeSchemaJson(std::cout);
  std::cout << '\n';
  return 0;
}

} // namespace leadline::cli
