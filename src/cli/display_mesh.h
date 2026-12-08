#pragma once

#include "stage4.h"
#include "truth_field.h"

namespace leadline::cli
{

[[nodiscard]] leadline::Stage4Mesh buildDisplayMesh(const leadline::TruthField &truth, double targetScaleDenom = 0.0);

} // namespace leadline::cli
