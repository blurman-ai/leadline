#pragma once

#include "tin_field.h"

namespace leadline
{

// Prepare display geometry after the water TIN has been tessellated.
// Unknown foot vertices and their incident triangles are removed.
void addQuaySkin(TinField &tin);

} // namespace leadline
