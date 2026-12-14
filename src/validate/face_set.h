#pragma once

#include <array>
#include <vector>

#include "point.h"
#include "stage4_mesh.h"

namespace leadline
{

// The "face set of a polyline/curve" промер primitive (#140 dredged_axis_gate, #142
// channel_profile_lab): map each already-sampled world point to a face (quantize-then-locate,
// point_probe.h's pickAtWorld pattern) and collect distinct faces in first-seen order. ONE
// function for every Set-A/Set-B caller so the intersection code cannot diverge between them.
[[nodiscard]] std::vector<int> faceSetOfWorldSamples(const Stage4Mesh &mesh,
                                                     const std::vector<std::array<double, 2>> &pts);

// Walk a polyline set's segments in ~1 m world steps (the density every caller feeds
// faceSetOfWorldSamples) and return the sampled world points.
[[nodiscard]] std::vector<std::array<double, 2>> samplePolylinesAt1m(const Stage4Mesh &mesh,
                                                                     const std::vector<std::vector<Point>> &polys);

} // namespace leadline
