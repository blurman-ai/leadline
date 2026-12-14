#pragma once

#include "seabed.h"
#include "truth_field.h"

namespace leadline
{

// Sample analytical seabed to grid spec (truth).
TruthField sampleSeabed(const SeabedParams &p, const GridSpec &spec);

} // namespace leadline
