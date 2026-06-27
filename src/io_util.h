#pragma once

#include <sys/stat.h>

#include <cstddef>
#include <string>

namespace leadline
{

// Create each level of a "/"-separated path (mkdir -p style). Existing levels are fine.
inline void makeDirs(const std::string &path)
{
  std::string acc;
  for (std::size_t i = 0; i < path.size(); ++i)
  {
    acc.push_back(path[i]);
    if ((path[i] == '/' || i + 1 == path.size()) && acc != "/" && !acc.empty())
    {
      ::mkdir(acc.c_str(), 0755);
    }
  }
}

} // namespace leadline
