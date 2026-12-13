#include "interpolate/contour_hinge.h"

#include <cstddef>

#include "cdt.h"

namespace leadline
{

std::vector<bool> constrainedVertexMask(const CdtInput &in, int origN)
{
  std::vector<bool> mask(in.nodes.size(), false);
  for (const ConstraintSegment &seg : in.constraints)
  {
    if (seg.u >= 0 && seg.u < origN)
      mask[static_cast<std::size_t>(seg.u)] = true;
    if (seg.v >= 0 && seg.v < origN)
      mask[static_cast<std::size_t>(seg.v)] = true;
  }
  return mask;
}

} // namespace leadline
