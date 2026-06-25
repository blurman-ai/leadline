// archcheck PR-diff timing smoke test (#99) — harmless comment, do not merge.
#include "geomorph/channel_init.h"

#include <cstddef>

namespace leadline
{

std::vector<char> classifyChannels(const FlowAccum &fa, double threshold)
{
  std::vector<char> channel(fa.area.size(), 0);
  for (std::size_t i = 0; i < fa.area.size(); ++i)
  {
    if (fa.sink[i]) // депрессия: накопление неполно ⇒ не помечаем руслом
    {
      continue;
    }
    const double s = fa.slope[i];
    channel[i] = (fa.sca[i] * s * s >= threshold) ? 1 : 0; // (A/b)·S² ≥ C (Montgomery-Dietrich)
  }
  return channel;
}

} // namespace leadline
