#pragma once

#include <array>
#include <iosfwd>
#include <string>
#include <vector>

namespace leadline
{

// One transported isobath feature: a multi-part line in chart-local metres. `synthetic` distinguishes
// reconstructed isobaths from source chart contours; `confidence` is the product confidence in [0,1].
// If confidence varies along a long line, the caller splits the line into separate features.
struct FgbIsoline
{
  double level = 0.0;
  bool synthetic = true;
  double confidence = 0.0; // mean along the line
  double minConfidence = 0.0;
  std::string evidence; // class of the evidence behind the confidence (evidence_class.h)
  std::vector<std::vector<std::array<double, 2>>> parts;
};

// FlatGeobuf writer for isolines, without a FlatBuffers dependency. Writes a no-index FGB dataset:
// geometry_type=MultiLineString, columns level(Double), synthetic(Bool), confidence(Float), evidence(String),
// min_confidence(Float).
// Coordinates are chart-local metres; the chart GEOREF payload and the advisory caveat travel in header metadata.
void writeFlatGeobufIsolines(const std::vector<FgbIsoline> &lines, std::ostream &out, const std::string &georef);

} // namespace leadline
