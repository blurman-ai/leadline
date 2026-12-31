#include "export/iso8211.h"

#include <stdexcept>

namespace leadline::iso8211
{
namespace
{
std::string decimal(std::size_t value)
{
  const std::string digits = std::to_string(value);
  if (value > kMaxRecord)
    throw std::invalid_argument("ISO 8211 record exceeds 99,999 bytes");
  return std::string(5 - digits.size(), '0') + digits;
}
} // namespace

std::string record(const Fields &fields, bool descriptive)
{
  std::string directory;
  std::string data;
  for (const auto &[tag, value] : fields)
  {
    directory.append(tag);
    directory += decimal(value.size() + 1) + decimal(data.size());
    data += value;
    data += kField;
  }
  directory += kField;
  const std::size_t base = 24 + directory.size();
  return decimal(base + data.size()) + (descriptive ? "3LE1 09" : " D     ") + decimal(base) +
         (descriptive ? " ! " : "   ") + "5504" + directory + data;
}

void appendInteger(std::string &field, std::uint64_t value, unsigned bytes)
{
  for (unsigned i = 0; i < bytes; ++i)
    field += static_cast<char>((value >> (8 * i)) & 255);
}

void appendText(std::string &field, std::string_view value)
{
  field.append(value);
  field += kUnit;
}
} // namespace leadline::iso8211
