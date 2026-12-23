#include "geomorph/embayment.h"

namespace leadline
{

WaterCompartmentSet detectWaterCompartments(const SparseChart &, const WaterCompartmentParams &) { return {}; }

void writeWaterCompartments(std::ostream &, const WaterCompartmentSet &) {}

} // namespace leadline
