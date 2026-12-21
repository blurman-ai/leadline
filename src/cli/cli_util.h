#pragma once

#include <cstdlib>

namespace leadline::cli
{

// Strict decimal parse of a whole CLI token: true only when the token is entirely one number.
inline bool parseDouble(const char *text, double &value)
{
  char *end = nullptr;
  const double parsed = std::strtod(text, &end);
  if (end == text || *end != '\0')
    return false;
  value = parsed;
  return true;
}

} // namespace leadline::cli
