#pragma once

#include <cstddef>
#include <ostream>
#include <string>
#include <vector>

namespace leadline
{

// Escape a string for a JSON string literal (quotes and backslashes).
inline std::string jsonEscape(const std::string &s)
{
  std::string out;
  for (const char c : s)
  {
    if (c == '"' || c == '\\')
      out.push_back('\\');
    out.push_back(c);
  }
  return out;
}

// Emit a JSON array of values: [v0,v1,...]. Element type must support operator<<.
template <typename T> void emitJsonArray(std::ostream &out, const std::vector<T> &v)
{
  out << '[';
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    out << (i ? "," : "") << v[i];
  }
  out << ']';
}

} // namespace leadline
