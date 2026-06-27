#pragma once

#include <cstddef>
#include <fstream>
#include <vector>

namespace leadline
{

// Emit a JSON array of values: [v0,v1,...]. Element type must support operator<<.
template <typename T> void emitJsonArray(std::ofstream &out, const std::vector<T> &v)
{
  out << '[';
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    out << (i ? "," : "") << v[i];
  }
  out << ']';
}

} // namespace leadline
