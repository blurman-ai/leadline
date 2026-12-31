#include "cli/enc_export.h"

#include <cstdio>
#include <memory>
#include <stdexcept>

#include "export/enc_contours.h"
#include "export/s101_writer.h"

namespace leadline::cli
{
namespace
{
std::string cellName(std::string stem)
{
  if (stem.compare(0, 7, "1010TST") == 0)
    stem.erase(0, 7);
  for (char &c : stem)
    if (c >= 'a' && c <= 'z')
      c = static_cast<char>(c - 'a' + 'A');
  if (stem.empty() || stem.size() > 10 ||
      stem.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") != std::string::npos)
    throw std::invalid_argument("S-101 export: use 1-10 letters, digits or underscores in the output stem");
  return "1010TST" + stem + ".000";
}

void writeCell(const std::string &path, const std::string &bytes)
{
  const auto close = [](std::FILE *file) { std::fclose(file); };
  std::unique_ptr<std::FILE, decltype(close)> out(std::fopen(path.c_str(), "wbx"), close);
  if (!out)
    throw std::runtime_error("S-101 export: cannot create new file " + path);
  const bool complete = std::fwrite(bytes.data(), 1, bytes.size(), out.get()) == bytes.size();
  const bool closed = std::fclose(out.release()) == 0;
  if (!complete || !closed)
  {
    std::remove(path.c_str());
    throw std::runtime_error("S-101 export: cannot write " + path);
  }
}
} // namespace

int exportS101(const SparseChart &chart, const std::vector<IsoLevel> &levels, const std::string &prefix)
{
  try
  {
    const std::size_t stem = prefix.find_last_of("/\\") + 1;
    const std::string name = cellName(prefix.substr(stem));
    const std::string path = prefix.substr(0, stem) + name;
    const auto contours = encContours(chart, levels);
    writeCell(path, s101::encode(contours.lines, name));
    std::printf("export: %s (%zu curves before record splitting, %zu stretches collapsed by rounding)\n", path.c_str(),
                contours.lines.size(), contours.collapsed);
    return 0;
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "%s\n", e.what());
    return 3;
  }
}
} // namespace leadline::cli
