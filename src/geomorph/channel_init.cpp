#include "geomorph/channel_init.h"

#include <cstddef>

namespace leadline
{

std::vector<char> classifyChannels(const FlowAccum &fa, double threshold)
{
  std::vector<char> channel(fa.area.size(), 0);
  for (std::size_t i = 0; i < fa.area.size(); ++i)
  {
    if (fa.sink[i]) // depression: accumulation incomplete ⇒ not marked as channel
    {
      continue;
    }
    const double s = fa.slope[i];
    channel[i] = (fa.sca[i] * s * s >= threshold) ? 1 : 0; // (A/b)·S² ≥ C (Montgomery-Dietrich)
  }
  return channel;
}

} // namespace leadline
