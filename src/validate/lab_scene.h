#pragma once

#include <string>

#include "stage4_mesh.h"
#include "truth_field.h"

namespace leadline
{

// A lab scene: a sparse-chart mesh plus the held-out truth it was fabricated from. Shared by the
// measuring tools (isobath_gate, point_lab) so every instrument judges the SAME surfaces (#122).
struct LabScene
{
  Stage4Mesh mesh;
  TruthField truth;
};

// "v1" = the headline analytic seabed (buildStage4Mesh defaults); "v2" = the verification scene
// (Dean nearshore + horizontal dredged channel, src/seabed_verif.h) with its standard chart options.
[[nodiscard]] LabScene buildLabScene(const std::string &name);

} // namespace leadline
