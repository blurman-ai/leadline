#include "truth_field.h"

#include <fstream>
#include <iomanip>

namespace leadline
{

TruthField::TruthField(const GridSpec &spec)
    : spec_(spec), values_(static_cast<std::size_t>(spec.nx) * static_cast<std::size_t>(spec.ny), 0.0)
{
}

void TruthField::writeText(const std::string &path) const
{
  std::ofstream out(path);
  out << std::setprecision(10);
  out << spec_.nx << ' ' << spec_.ny << ' ' << spec_.x0 << ' ' << spec_.y0 << ' ' << spec_.dx << ' ' << spec_.dy
      << '\n';
  for (int j = 0; j < spec_.ny; ++j)
  {
    for (int i = 0; i < spec_.nx; ++i)
    {
      out << at(i, j);
      out << (i + 1 < spec_.nx ? ' ' : '\n');
    }
  }
}

TruthField sampleSeabed(const SeabedParams &p, const GridSpec &spec)
{
  TruthField field(spec);
  for (int j = 0; j < spec.ny; ++j)
  {
    for (int i = 0; i < spec.nx; ++i)
    {
      field.set(i, j, seabedDepth(p, field.worldX(i), field.worldY(j)));
    }
  }
  return field;
}

} // namespace leadline
