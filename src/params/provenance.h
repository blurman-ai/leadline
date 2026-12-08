#pragma once

#include <string>

namespace leadline
{

// Provenance stamped into depth-bearing outputs. `paramsHash` is the stable hash of the canonical
// JSON parameter object; `gitDescribe` identifies the code that produced the output.
struct OutputProvenance
{
  std::string method;
  std::string paramsHash;
  std::string gitDescribe;
};

} // namespace leadline
