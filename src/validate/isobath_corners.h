#pragma once

#include <vector>

#include "contour_tin.h"
#include "validate/iso_quality.h"

namespace leadline
{

class Quantizer;

// #288: a corner of a drawn isobath is a turn of at least `leastTurnDeg` between the chord before and the chord after a
// point. The chord is long against the vertices of a line and short against its bends; one corner is reported once.
struct IsobathCornerParams
{
  double leastTurnDeg = 30.0;
  double stepM = 10.0; // of the samples along the line, as in kIsoBreakStepM
  int chordSteps = 3;  // length of a chord in steps
};

// Why the chart itself has or allows the corner.
enum class CornerGround : char
{
  None,        // nothing charted: a defect
  SourceBreak, // within the derived near radius of a break of a source isobath that bounds the strip (#199)
  SourceLine   // the line is a source isobath here
};

struct IsobathCorner
{
  WorldPoint2 at;
  double level = 0.0;
  double turnDeg = 0.0;
  CornerGround ground = CornerGround::None;
};

struct IsobathCornerReport
{
  std::vector<IsobathCorner> corners; // by level, then along the lines
  double lengthM = 0.0;
};

// `field` is built from the isobaths of the chart. Lines shorter than two chords have no corners: they are counted in
// the length only.
[[nodiscard]] IsobathCornerReport findIsobathCorners(const std::vector<IsoLevel> &isobaths, const Quantizer &q,
                                                     const IsoBreakField &field, const IsobathCornerParams &p = {});

} // namespace leadline
