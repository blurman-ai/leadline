#include "sounding_sample.h"

#include <cassert>

#include "quantizer.h"

namespace leadline
{

std::vector<Sounding> sampleSoundings(const TruthField &field, int step, const Quantizer &quant)
{
  assert(step >= 1);
  std::vector<Sounding> soundings;
  for (int j = 0; j < field.ny(); j += step)
  {
    for (int i = 0; i < field.nx(); i += step)
    {
      soundings.push_back(Sounding{quant.toGrid(field.worldX(i), field.worldY(j)), field.at(i, j)});
    }
  }
  return soundings;
}

} // namespace leadline
