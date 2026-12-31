#include "cli/enc_export.h"

#include <cstdio>
#include <memory>
#include <stdexcept>

#include "export/enc_contours.h"
#include "export/s101_writer.h"
#include "export/s57_writer.h"

namespace leadline::cli
{
namespace
{
std::string cellName(std::string stem, bool s57)
{
  for (char &c : stem)
    if (c >= 'a' && c <= 'z')
      c = static_cast<char>(c - 'a' + 'A');
  const std::string code = s57 ? leadline::s57::kOverlayPrefix : "1010TST";
  const std::size_t maxStem = s57 ? 5 : 10;
  if (stem.compare(0, code.size(), code) == 0 && (stem.size() > maxStem || !s57))
    stem.erase(0, code.size());
  const char *alphabet = s57 ? "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789" : "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_";
  const bool validLength = s57 ? stem.size() == maxStem : !stem.empty() && stem.size() <= maxStem;
  if (!validLength || stem.find_first_not_of(alphabet) != std::string::npos)
    throw std::invalid_argument(s57 ? "S-57 export: use exactly five letters or digits in the output stem"
                                    : "S-101 export: use 1-10 letters, digits or underscores in the output stem");
  return code + stem + ".000";
}

void writeCell(const std::string &path, const std::string &bytes)
{
  const auto close = [](std::FILE *file) { std::fclose(file); };
  std::unique_ptr<std::FILE, decltype(close)> out(std::fopen(path.c_str(), "wbx"), close);
  if (!out)
    throw std::runtime_error("ENC export: cannot create new file " + path);
  const bool complete = std::fwrite(bytes.data(), 1, bytes.size(), out.get()) == bytes.size();
  const bool closed = std::fclose(out.release()) == 0;
  if (!complete || !closed)
  {
    std::remove(path.c_str());
    throw std::runtime_error("ENC export: cannot write " + path);
  }
}
} // namespace

int exportEnc(const SparseChart &chart, const std::vector<IsoLevel> &levels, const std::string &prefix,
              ExportFormat format)
{
  try
  {
    const bool legacy = format == ExportFormat::S57;
    const std::size_t stem = prefix.find_last_of("/\\") + 1;
    const std::string name = cellName(prefix.substr(stem), legacy);
    const std::string path = prefix.substr(0, stem) + name;
    const auto contours = encContours(chart, levels);
    writeCell(path, legacy ? s57::encode(contours.lines, name) : s101::encode(contours.lines, name));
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
